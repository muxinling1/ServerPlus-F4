#include "clientux/loading/skeeto_fastload_game_pump.h"
#include "clientux/loading/skeeto_fast_load.h"
#include "clientux/loading/skeeto_chapter_read.h"
#include "settings/skeeto_fast_load_settings.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"
#include "bus/helpers/skeeto_memread.h"
#include "clientux/loading/skeeto_vpk_experiments.h"
#include "clientux/loading/skeeto_texture_warmup.h"
#include "platform/skeeto_game_files.h"
#include <Windows.h>
#include <Psapi.h>
#include <atomic>
#include <cstdio>
#include <cstdint>
#include <cstring>

bool SkeetoFeaturesOn();
void ConEcho(const char* s);
bool EngDrawingLoading();
extern void* g_engine;
extern void* g_engineVgui;
extern std::atomic_bool g_run;
extern std::atomic_bool g_paintLoading;
extern std::atomic_bool g_paintInGame;
// Producers publish from native lifecycle hooks, the event router and menus.
static std::atomic_bool g_fastLoadLocalLevel{false};
static std::atomic_bool g_fastLoadLocalLevelEdge{false};
static std::atomic_bool g_fastLoadLocalTransitionEnabled{false};
static std::atomic_bool g_fastLoadLocalTransitionPending{false};
struct FastLoadOption {
	const char* name;
	bool FastLoadSettings::*field;
	unsigned legacyBit;
};
static constexpr FastLoadOption kFastLoadOptions[] = {
	{"master", &FastLoadSettings::enabled, 1},
	{"repeat_path", &FastLoadSettings::pathReuse, 2},
	{"vpk_skip", &FastLoadSettings::vpkSkip, 4},
	{"async_mesh", &FastLoadSettings::asyncMesh, 8},
	{"async_collide", &FastLoadSettings::asyncCollide, 8},
	{"background_wait", &FastLoadSettings::wait, 16},
	{"local_start_wait", &FastLoadSettings::localReady, 32},
	{"early_view", &FastLoadSettings::earlyView, 64},
	{"local_transition_wait", &FastLoadSettings::localTransition, 128},
	{"async_anims", &FastLoadSettings::asyncAnims, 256},
	{"less_model_data", &FastLoadSettings::lessModelData, 512},
	{"less_touch", &FastLoadSettings::lessTouch, 1024},
	{"less_preload", &FastLoadSettings::lessPreload, 2048},
	{"map_packs", &FastLoadSettings::mapPacks, 4096},
	{"file_filter", &FastLoadSettings::fileFilter, 8192},
	{"less_texture_warmup", &FastLoadSettings::lessTextureWarmup, 16384},
	{"wide_directories", &FastLoadSettings::wideDirectories, 32768},
	{"miss_span", &FastLoadSettings::missSpan, 65536},
	{"reuse_graphics", &FastLoadSettings::reuseGraphics, 131072},
	{"keep_index", &FastLoadSettings::keepIndex, 262144},
	{"read_ahead", &FastLoadSettings::readAhead, 524288},
	{"measure", &FastLoadSettings::diag, 0},
	{"chat_time", &FastLoadSettings::chatTime, 0},
};
static constexpr unsigned kFastLoadOptionCount = _countof(kFastLoadOptions);
static_assert(kFastLoadOptionCount < 31);
static constexpr uint64_t kFastLoadRetry = uint64_t{1} << 63;

// Low word selects fields, high word carries their values. Coalesce deferred
// requests by field so a named edit never overwrites other pending changes.
static std::atomic<uint64_t> g_fastLoadEdits{0};
static std::atomic<unsigned> g_fastLoadOptionReport{0};

static void QueueFastLoadEdits(unsigned fields, unsigned values, bool retry) {
	const uint64_t replaced = uint64_t{fields} << 32;
	const uint64_t edits = (uint64_t{values} << 32) | fields | (retry ? kFastLoadRetry : 0);
	auto pending = g_fastLoadEdits.load(std::memory_order_relaxed);
	while (!g_fastLoadEdits.compare_exchange_weak(pending, (pending & ~replaced) | edits,
		std::memory_order_release, std::memory_order_relaxed)) {}
}

static void ApplyFastLoadEdits() {
	const uint64_t edits = g_fastLoadEdits.exchange(0, std::memory_order_acquire);
	if (!edits) return;
	for (unsigned i = 0; i < kFastLoadOptionCount; ++i) {
		const unsigned bit = 1u << i;
		if (unsigned(edits) & bit)
			g_fastLoadSettings.*kFastLoadOptions[i].field = (unsigned(edits >> 32) & bit) != 0;
	}
	if (edits & kFastLoadRetry) skload::g_requestedMode = ~0u;
}

static void PrintFastLoadOptions(unsigned fields) {
	for (unsigned i = 0; i < kFastLoadOptionCount; ++i) {
		if (!(fields & (1u << i))) continue;
		const auto& option = kFastLoadOptions[i];
		const char* state = g_fastLoadSettings.*option.field ? "on" : "off";
		char line[96];
		if (option.legacyBit)
			snprintf(line, sizeof(line), "%s = %s (mask bit %u)", option.name, state, option.legacyBit);
		else
			snprintf(line, sizeof(line), "%s = %s", option.name, state);
		ConEcho(line);
	}
}
static std::atomic_bool g_fastLoadReport{false}, g_fastLoadReset{false};

bool FastLoadAsyncRead(const char* name,int* n,float* f) {
	void* var=CvarFind(name);
	return var && CvarReadPair(var,n,f);
}
bool FastLoadAsyncWrite(const char* name,int n,float f) {
	// The retail loaders poll numeric fields directly. One write per switch that
	// was off, at each load edge. No callback/string edits and no writes during play.
	void* var=CvarFind(name);
	if(!var || !CvarPokePair(var,n,f))return false;
	int actualInt=0;float actualFloat=0;
	return CvarReadPair(var,&actualInt,&actualFloat) && actualInt==n && actualFloat==f;
}
// Both helpers run only at loading metadata edges on the admitted owner thread.
void FastLoadVpkTarget() {
	using Fn=const char*(__thiscall*)(void*);
	auto* module=(uint8_t*)GetModuleHandleA("engine.dll");
	void* fn=g_engine?VGet(g_engine,52):nullptr;
	// Retail VEngineClient013 slot52 returns clientstate+0xe0 once state>=2.
	uint8_t expected[]={0x80,0x3d,0,0,0,0,0,0x74,0x06,0xb8,0,0,0,0,0xc3,0xe8,0xcc,0x3a,0x02,0,0x83,0x78,0x68,0x02,0x7d,0x06,0xb8,0,0,0,0,0xc3,0xe8,0xbb,0x3a,0x02,0,0x05,0xe0,0,0,0,0xc3};
	if(!module||fn!=module+0x5f1c0){++skvpkexp::g_controller.stats.failures;return;}
	uintptr_t p=uintptr_t(module+0x645680);memcpy(expected+2,&p,4);
	p=uintptr_t(module+0x35a658);memcpy(expected+10,&p,4);
	p=uintptr_t(module+0x3504a0);memcpy(expected+27,&p,4);uint8_t actual[sizeof(expected)]{};
	if(!skmem::Copy(actual,fn,sizeof(actual))||memcmp(actual,expected,sizeof(actual))){++skvpkexp::g_controller.stats.failures;return;}
	skvpkexp::g_controller.SetMap(((Fn)fn)(g_engine));
}
int FastLoadVpkMission(const char* name,const char* map,skvpkexp::MapSet& campaign) {
	if(strchr(name,'/')||strchr(name,'\\')||strstr(name,".."))return -1;
	char path[100]{};snprintf(path,sizeof(path),"missions/%s.txt",name);void* data=nullptr;int size=0;
	// GAME reads recurse into the existing splitter. Preserve its outer one-key
	// cache only for these <=128 cold metadata reads, never on ordinary queries.
	const auto saved=skload::g_pathCache;
	const unsigned request=skload::g_pathRequest;
	const bool read=DlcReadGameBinaryLimited(nullptr,path,&data,&size,65536);
	skload::g_pathCache=saved;
	skload::g_pathRequest=request;
	if(!read)return -1;
	const int result=skvpkexp::MissionContains((const char*)data,size,map,campaign);free(data);return result;
}
void FastLoadAsyncEdge(bool loading) {
	if(loading) {
		// Drop the previous map here. Do not SetMap from VEngineClient slot 52:
		// that path can still return the last chapter while the loading image is
		// already up, and "skip other map packs" would classify this load against
		// the old campaign. The current map is set by LevelInitPreEntity or
		// ObserveBsp once the new chapter is actually known.
		if(skvpkexp::g_controller.enabled) skvpkexp::g_controller.BeginLoad();
		if(EngDrawingLoading()) {
			skload::g_nativePreload.Begin();
			const unsigned experiments=(skload::g_mode.load(std::memory_order_relaxed)>>8)&7u;
			if(experiments) {
				auto& lease=skload::g_loadingExperiments;
				lease.read=FastLoadAsyncRead;lease.write=FastLoadAsyncWrite;lease.Begin(experiments);
			}
		}
	} else {
		const bool asyncDone=skload::g_nativePreload.Complete();
		const bool experimentsDone=skload::g_loadingExperiments.Complete();
		if(!asyncDone || !experimentsDone)skload::g_status=skload::Status::PatchFailed;
	}
}
void FastLoadBindNativeAsync() {
	static bool checked=false;
	if(checked)return;
	checked=true;
	auto* module=reinterpret_cast<uint8_t*>(GetModuleHandleW(L"datacache.dll"));
	void* object=GetIface("datacache.dll","MDLCache004");
	uintptr_t table=0;
	if(!module || !object || !skmem::Copy(&table,object,4) || table!=uintptr_t(module+0x2ad14))return;
	// Retail x86 SHA256 520aa669...25a4b9: MDLCache004 slot 29,
	// void __thiscall FinishPendingLoads(void*), RVA f3a0; REA ev_1b86b4f3.
	uint8_t wanted[]{0x55,0x8b,0xec,0x51,0x53,0x8b,0xd9,0xff,0x15,0x0c,0xa1,0x02,0x10,0x84,0xc0,0x74};
	const uintptr_t relocated=uintptr_t(module+0x2a10c);
	memcpy(wanted+9,&relocated,4);
	uint8_t actual[sizeof(wanted)]{};uintptr_t target=0;
	if(!skmem::Copy(&target,reinterpret_cast<void*>(table+29*4),4) || target!=uintptr_t(module+0xf3a0)
		|| !skmem::Copy(actual,module+0xf3a0,sizeof(actual)) || memcmp(actual,wanted,sizeof(actual)))return;
	HMODULE engine=GetModuleHandleA("engine.dll"),client=GetModuleHandleA("client.dll");MODULEINFO engineInfo{},clientInfo{};
	if(!engine || !client || !GetModuleInformation(GetCurrentProcess(),engine,&engineInfo,sizeof(engineInfo))
		|| !GetModuleInformation(GetCurrentProcess(),client,&clientInfo,sizeof(clientInfo))
		|| !skload::g_staticPropGroups.Bind(static_cast<uint8_t*>(engineInfo.lpBaseOfDll),engineInfo.SizeOfImage,
			static_cast<uint8_t*>(clientInfo.lpBaseOfDll),clientInfo.SizeOfImage))return;
	auto& native=skload::g_nativePreload;
	native.object=object;native.read=FastLoadAsyncRead;native.write=FastLoadAsyncWrite;
	native.finish=reinterpret_cast<decltype(native.finish)>(module+0xf3a0);
}
static void FastLoadBeginLocalReady(bool background) {
	if (!g_run.load(std::memory_order_relaxed)) return;
	if (GetCurrentThreadId()!=skload::g_ownerThread.load(std::memory_order_relaxed)) {
		if (!background && (skload::g_mode.load(std::memory_order_relaxed)&64u))
			skload::g_localReadyForeignThread.fetch_add(1,std::memory_order_relaxed);
		return;
	}
	if (skload::g_localReadyEndPending.exchange(false,std::memory_order_acq_rel)) skload::EndLocalReadyDelay();
	if (background || !(skload::g_mode.load(std::memory_order_relaxed)&64u)) return;
	MODULEINFO info{};
	HMODULE module=GetModuleHandleA("server.dll");
	if (!module || !GetModuleInformation(GetCurrentProcess(),module,&info,sizeof(info))) {
		++skload::g_localReadyDelay.failures;skload::g_localReadyDelay.status=skload::Status::Unsupported;return;
	}
	skload::g_localReadyDelay.Begin(static_cast<uint8_t*>(info.lpBaseOfDll),info.SizeOfImage);
}
void FastLoadGamePump() {
	static bool transitionWanted = false;
	if (!g_fastLoadSettings.enabled
		&& !transitionWanted && !skload::g_localTransitionWait.owned
		&& !g_fastLoadLocalLevelEdge.load(std::memory_order_acquire)
		&& !g_fastLoadLocalTransitionPending.load(std::memory_order_acquire)
		&& !skload::g_graphicsInstalled && !skload::g_installed && !skload::g_pathInstalled && !skload::g_waitSuppressed && !skload::g_finishedInstalled && !skload::g_readInstalled
		&& !g_fastLoadEdits.load(std::memory_order_relaxed)
		&& !g_fastLoadOptionReport.load(std::memory_order_relaxed)
		&& !g_fastLoadReport.load(std::memory_order_acquire) && !g_fastLoadReset.load(std::memory_order_acquire)) return;
	// Native redraw synchronously invokes Paint. Leave all requests queued until
	// outside that call, before changing options or the cached configure edge.
	if(skload::g_inside)return;
	// A foreign shutdown requests one owner-thread close. Connection/host flags
	// can be false during early loading and are not shutdown evidence.
	if(skload::g_localReadyEndPending.load(std::memory_order_relaxed)
		&& skload::g_localReadyEndPending.exchange(false,std::memory_order_acq_rel)) skload::EndLocalReadyDelay();
	// Take reports before edits so a consumed report observes any edit
	// already published by the same command.
	const unsigned reportFields = g_fastLoadOptionReport.exchange(0, std::memory_order_acquire);
	ApplyFastLoadEdits();
	const bool wantTransition=SkeetoFeaturesOn() && g_fastLoadSettings.enabled && g_fastLoadSettings.localTransition;
	const bool levelEdge=g_fastLoadLocalLevelEdge.exchange(false,std::memory_order_acq_rel);
	const bool transitionPending=g_fastLoadLocalTransitionPending.exchange(false,std::memory_order_acq_rel);
	if(levelEdge || transitionPending || wantTransition!=transitionWanted) {
		if(wantTransition!=transitionWanted) {
			transitionWanted=wantTransition;
			g_fastLoadLocalTransitionEnabled.store(wantTransition,std::memory_order_release);
		}
		auto& local=skload::g_localTransitionWait;
		void* module=GetModuleHandleA("server.dll");
		local.read=FastLoadAsyncRead;local.write=FastLoadAsyncWrite;
		const bool localLevel=g_fastLoadLocalLevel.load(std::memory_order_relaxed);
		if(!wantTransition || !localLevel) local.End(module);
		else {
			// A foreign shutdown can be followed by the next LevelInit before
			// Paint sees the false level edge; close the previous lease here.
			if(levelEdge && local.owned) local.End(module);
			if(transitionPending) local.Begin(module);
		}
	}
	const unsigned vpkWant=SkeetoFeaturesOn()&&g_fastLoadSettings.enabled?
		((g_fastLoadSettings.mapPacks?1u:0u)|(g_fastLoadSettings.fileFilter?2u:0u)|(g_fastLoadSettings.missSpan?6u:0u)):0u;
	skvpkexp::g_controller.Configure(vpkWant);skvpkexp::g_controller.mission=FastLoadVpkMission;
	const unsigned asyncWant=(g_fastLoadSettings.asyncMesh?1u:0u)|(g_fastLoadSettings.asyncCollide?2u:0u)|(g_fastLoadSettings.asyncAnims?4u:0u);
	skload::g_nativeAsyncWant.store(asyncWant,std::memory_order_relaxed);
	const unsigned mode=SkeetoFeaturesOn()?skload::ConfiguredMode(g_fastLoadSettings.enabled,g_fastLoadSettings.pathReuse,
		g_fastLoadSettings.vpkSkip||vpkWant!=0,asyncWant!=0,g_fastLoadSettings.wait,g_fastLoadSettings.localReady,g_fastLoadSettings.earlyView,g_fastLoadSettings.diag,
		(g_fastLoadSettings.lessModelData?1u:0u)|(g_fastLoadSettings.lessTouch?2u:0u)|(g_fastLoadSettings.lessPreload?4u:0u)|(g_fastLoadSettings.lessTextureWarmup?8u:0u),vpkWant,
		(g_fastLoadSettings.wideDirectories?1u:0u)|(g_fastLoadSettings.missSpan?2u:0u)|(g_fastLoadSettings.reuseGraphics?4u:0u)
		|(g_fastLoadSettings.keepIndex?8u:0u)|(g_fastLoadSettings.readAhead?16u:0u)):0u;
	if(mode&32u)FastLoadBindNativeAsync();
	skload::g_loadingEdge=FastLoadAsyncEdge;
	const bool reading=(skload::g_mode.load()&skload::kReadAhead)!=0;
	skload::Configure(mode, g_engineVgui);
	if(reading && !(skload::g_mode.load()&skload::kReadAhead))skchapter::reader.Cancel();
	if((skload::g_mode.load()&skload::kReadAhead) && skchapter::reader.pending.load())
		skchapter::reader.Submit();
	if (g_fastLoadReset.exchange(false, std::memory_order_acq_rel)) skload::ClearStats();
	if (mode) skload::Observe(g_paintLoading.load(std::memory_order_relaxed),
		g_paintInGame.load(std::memory_order_relaxed), GetTickCount());
	if (reportFields) PrintFastLoadOptions(reportFields);
	if (!g_fastLoadReport.exchange(false, std::memory_order_acq_rel)) return;
	const auto& s = skload::g_stats;
	char text[384]{};
	const auto& x=skvpkexp::g_controller;const auto& xs=x.stats;
	snprintf(text,sizeof(text),"[Skeeto VPK Experiments] wanted=%u active=%u map=%s builds=%llu names=%llu map_skipped=%llu file_queries=%llu file_rejected=%llu mission_reads=%llu unknown=%llu failures=%llu",
		x.requested,x.enabled,x.map,(unsigned long long)xs.builds,(unsigned long long)xs.names,(unsigned long long)xs.mapSkipped,
		(unsigned long long)xs.fileQueries,(unsigned long long)xs.fileRejected,(unsigned long long)xs.missionReads,(unsigned long long)xs.unknown,(unsigned long long)xs.failures);ConEcho(text);
	snprintf(text,sizeof(text),"[Skeeto VPK File] native_checks=%llu memo_hits=%llu",
		(unsigned long long)xs.fileChecks,(unsigned long long)xs.fileHits);ConEcho(text);
	snprintf(text,sizeof(text),"[Skeeto Load Directories] wide=%d peak_stores=%u over_limit=%llu wide_builds=%llu alternate_hits=%llu list_ms=%.3f",
		int((skload::g_mode.load()&skload::kWideDirectories)!=0 && skload::g_pathUsesCandidate && skload::g_pathInstalled),
		s.maxStores,(unsigned long long)s.overLimit,(unsigned long long)s.wideBuilds,(unsigned long long)s.alternateHits,
		skload::g_frequency.QuadPart?1000.0*double(s.listTicks)/double(skload::g_frequency.QuadPart):0.0);
	ConEcho(text);
	snprintf(text,sizeof(text),"[Skeeto Load Reuse] span=%d hits=%llu stores=%llu graphics=%d status=%d server=%u client=%u reused=%u",
		int((x.enabled&4u)!=0 && skload::g_pathInstalled && skload::g_pathUsesCandidate),
		(unsigned long long)xs.spanHits,(unsigned long long)xs.spanSkipped,skload::g_graphicsInstalled?1:0,
		int(skload::g_graphicsStatus),s.serverRefresh,s.clientRefresh,s.graphicsReused);
	ConEcho(text);
	snprintf(text,sizeof(text),"[Skeeto Load Chapter] index_reuses=%llu prefetch_jobs_total=%u last_bytes=%u busy=%d",
		(unsigned long long)s.indexReuses,skchapter::reader.jobs.load(),skchapter::reader.lastBytes.load(),int(skchapter::reader.busy.load()));
	ConEcho(text);
	const auto& texture=sktexturewarm::g_controller;
	snprintf(text,sizeof(text),"[Skeeto Load Texture] active=%d status=%d skipped=%llu failures=%u",texture.installed?1:0,int(texture.status),(unsigned long long)texture.skipped,texture.failures);ConEcho(text);
	const auto& e=skload::g_loadingExperiments;
	snprintf(text,sizeof(text),"[Skeeto Load Experiments] data=%d touch=%d preload=%d owned=%d writes=%u restores=%u conflicts=%u failures=%u",
		g_fastLoadSettings.lessModelData?1:0,g_fastLoadSettings.lessTouch?1:0,g_fastLoadSettings.lessPreload?1:0,e.active?1:0,e.writes,e.restores,e.conflicts,e.failures);ConEcho(text);
	snprintf(text,sizeof(text),"[Skeeto Load Options] master=%d paths=%d vpk=%d mesh=%d collide=%d anim=%d background=%d local_start=%d early_view=%d local_transition=%d diagnostics=%d",
		g_fastLoadSettings.enabled?1:0,g_fastLoadSettings.pathReuse?1:0,g_fastLoadSettings.vpkSkip?1:0,
		g_fastLoadSettings.asyncMesh?1:0,g_fastLoadSettings.asyncCollide?1:0,g_fastLoadSettings.asyncAnims?1:0,
		g_fastLoadSettings.wait?1:0,g_fastLoadSettings.localReady?1:0,g_fastLoadSettings.earlyView?1:0,g_fastLoadSettings.localTransition?1:0,g_fastLoadSettings.diag?1:0);
	ConEcho(text);
	const auto& transition=skload::g_localTransitionWait;
	snprintf(text,sizeof(text),"[Skeeto Load Transition] active=%d status=%d writes=%u restores=%u failures=%u conflicts=%u local_level=%d",
		transition.owned?1:0,int(transition.status),transition.writes,transition.restores,transition.failures,transition.conflicts,
		g_fastLoadLocalLevel.load(std::memory_order_relaxed)?1:0);
	ConEcho(text);
	snprintf(text, sizeof(text), "[Skeeto Load] requested=%u active=%u status=%d calls=%llu drawn=%llu redraw_ms=%.3f",
		mode, skload::g_mode.load(std::memory_order_relaxed), int(skload::g_status),
		(unsigned long long)s.calls, (unsigned long long)s.drawn, skload::DrawMilliseconds());
	ConEcho(text);
	snprintf(text, sizeof(text), "[Skeeto Load] progress_to_ingame_paint_ms=%u complete=%d reentries=%u (proxy interval; not full local load or server wait)",
		s.progressToPaintMs, s.completed ? 1 : 0, s.reentries);
	ConEcho(text);
	snprintf(text, sizeof(text), "[Skeeto Load Paths] calls=%llu repeated=%llu hits=%llu bypass=%llu native_calls=%llu samples=%llu sampled_native_ms=%.3f path_status=%d path_active=%d wait_status=%d wait_active=%d wait_edges=%u finish_status=%d finish_calls=%u finish_thread=%lu owner_thread=%lu",
		(unsigned long long)s.pathCalls, (unsigned long long)s.pathCandidates, (unsigned long long)s.pathHits,
		(unsigned long long)s.pathBypasses, (unsigned long long)s.pathNativeCalls, (unsigned long long)s.pathSamples,
		skload::PathMilliseconds(), int(skload::g_pathStatus),
		skload::g_pathInstalled ? 1 : 0, int(skload::g_waitStatus), skload::g_waitSuppressed ? 1 : 0, s.waitEdges,
		int(skload::g_finishedStatus), s.finishedCalls, skload::g_finishedThread.load(std::memory_order_relaxed), skload::g_ownerThread.load(std::memory_order_relaxed));
	ConEcho(text);
	snprintf(text, sizeof(text), "[Skeeto Load IO] vpk_reads=%llu bytes=%llu small_le_4k=%llu failures=%llu samples=%llu sampled_read_ms=%.3f read_status=%d read_active=%d (main-thread API reads; includes OS cache)",
		(unsigned long long)s.readCalls, (unsigned long long)s.readBytes, (unsigned long long)s.readSmall,
		(unsigned long long)s.readFailures, (unsigned long long)s.readSamples, skload::ReadMilliseconds(),
		int(skload::g_readStatus), skload::g_readInstalled ? 1 : 0);
	ConEcho(text);
	snprintf(text, sizeof(text), "[Skeeto Load Index] active=%d status=%d queries=%llu rejected=%llu builds=%llu nodes=%llu build_ms=%.3f bypass=%llu verified=%llu mismatches=%llu mutations=%u mutation_thread=%lu",
		skload::g_pathInstalled && skload::g_pathUsesCandidate ? 1 : 0,int(skload::g_candidateStatus),
		(unsigned long long)s.indexQueries,(unsigned long long)s.indexRejected,(unsigned long long)s.indexBuilds,
		(unsigned long long)s.indexNodes,skload::g_frequency.QuadPart ? 1000.0 * double(s.indexTicks) / double(skload::g_frequency.QuadPart) : 0.0,
		(unsigned long long)s.indexBypasses,(unsigned long long)s.indexVerified,(unsigned long long)s.indexMismatches,
		skload::g_candidateMutations.load(),skload::g_candidateMutationThread.load());
	ConEcho(text);
	snprintf(text, sizeof(text), "[Skeeto Load Loops] lists=%llu rejected_calls=%llu avoided_calls=%llu",
		(unsigned long long)s.candidateLists,(unsigned long long)s.loopRejected,(unsigned long long)s.loopSkipped);
	ConEcho(text);
	snprintf(text,sizeof(text),"[Skeeto Load Async] bound=%d active=%d begins=%llu writes=%llu restores=%llu failures=%llu conflicts=%llu finish_ms=%.3f group_failures=%u",
		skload::g_nativePreload.object?1:0,skload::g_nativePreload.active?1:0,
		(unsigned long long)s.asyncBegins,(unsigned long long)s.asyncWrites,(unsigned long long)s.asyncRestores,
		(unsigned long long)s.asyncFailures,(unsigned long long)s.asyncConflicts,
		skload::g_frequency.QuadPart ? 1000.0*double(s.asyncFinishTicks)/double(skload::g_frequency.QuadPart):0.0,
		skload::g_staticPropGroups.failures);
	ConEcho(text);
	const auto& local=skload::g_localReadyDelay;
	snprintf(text,sizeof(text),"[Skeeto Load Local] active=%d status=%d begins=%u restores=%u failures=%u conflicts=%u begin_thread=%lu end_thread=%lu foreign_thread=%u",
		local.owned?1:0,int(local.status),local.begins,local.restores,local.failures,local.conflicts,
		local.beginThread,local.endThread,skload::g_localReadyForeignThread.load(std::memory_order_relaxed));
	ConEcho(text);
	const auto& view=skload::g_earlyGameView;
	snprintf(text,sizeof(text),"[Skeeto Load View] active=%d status=%d writes=%u restores=%u failures=%u conflicts=%u",
		view.owned?1:0,int(view.status),view.writes,view.restores,view.failures,view.conflicts);
	ConEcho(text);
}

skload::Status FastLoadAttachStatus() {
	return skload::g_status;
}

skload::Status FastLoadDisplayStatus() {
	return skload::g_status == skload::Status::Off && g_fastLoadSettings.enabled
		&& g_fastLoadSettings.localTransition && g_fastLoadLocalLevel.load(std::memory_order_relaxed)
		? skload::g_localTransitionWait.status : skload::g_status;
}

bool FastLoadLocalTransitionActive() {
	return skload::g_localTransitionWait.owned || skload::g_localTransitionWait.status == skload::Status::Ready;
}

void FastLoadBeforeServerLevelInit(bool background,const char* map,const char* entities,const char* folder) {
	if(!background && (skload::g_mode.load()&skload::kReadAhead) && GetCurrentThreadId()==skload::g_ownerThread.load())
		skchapter::reader.Prepare(map,entities,folder);
	g_fastLoadLocalTransitionPending.store(false, std::memory_order_release);
	FastLoadBeginLocalReady(background);
}

void FastLoadAfterServerLevelInit(bool loaded, bool background) {
	if (!loaded) skload::EndLocalReadyDelay();
	g_fastLoadLocalLevel.store(loaded && !background, std::memory_order_relaxed);
	g_fastLoadLocalLevelEdge.store(true, std::memory_order_release);
}

void FastLoadBeforeServerLevelShutdown() {
	if(skload::g_mode.load()&skload::kReadAhead)skchapter::reader.Cancel();
	g_fastLoadLocalLevel.store(false, std::memory_order_relaxed);
	g_fastLoadLocalLevelEdge.store(true, std::memory_order_release);
	g_fastLoadLocalTransitionPending.store(false, std::memory_order_release);
	if (g_run.load(std::memory_order_relaxed)
		&& GetCurrentThreadId()==skload::g_ownerThread.load(std::memory_order_relaxed)
		&& skvpkexp::g_controller.enabled)
		skvpkexp::g_controller.BeginLoad();
	// Restore before the next map's scripts can assign their own setting.
	// A foreign callback only publishes the edge for the established Paint thread.
	if (g_run.load(std::memory_order_relaxed) && GetCurrentThreadId()==skload::g_ownerThread.load(std::memory_order_relaxed)
		&& skload::g_localTransitionWait.owned)
		skload::g_localTransitionWait.End(GetModuleHandleA("server.dll"));
}

void FastLoadAfterServerLevelShutdown() {
	if (g_run.load(std::memory_order_relaxed)) skload::EndLocalReadyDelay();
}

void FastLoadOnClientLevelInit(const char* mapName) {
	if((skvpkexp::g_controller.enabled&1u) && GetCurrentThreadId()==skload::g_ownerThread.load(std::memory_order_relaxed))
		skvpkexp::g_controller.SetMap(mapName);
}

void FastLoadOnMapTransition() {
	if((skload::g_mode.load()&skload::kReadAhead) && g_fastLoadLocalLevel.load())
		skchapter::reader.pending.store(skchapter::reader.generation.load());
	if (g_fastLoadLocalTransitionEnabled.load(std::memory_order_acquire)
		&& g_fastLoadLocalLevel.load(std::memory_order_relaxed))
		g_fastLoadLocalTransitionPending.store(true, std::memory_order_release);
}

bool FastLoadHoldsFrozenPreview() {
	return skload::g_earlyGameView.HoldsFrozenPreview();
}

static void FastLoadPumpIfOwner() {
	// Main-menu/minimized Paint can stop. Apply only on the known thread and
	// never recurse into a native draw; other calls leave the request queued.
	if (GetCurrentThreadId() == skload::g_ownerThread && !skload::g_inside) FastLoadGamePump();
}

void FastLoadSetCommand(int mask) {
	unsigned fields = 0, values = 0;
	for (unsigned i = 0; i < kFastLoadOptionCount; ++i) {
		const unsigned legacyBit = kFastLoadOptions[i].legacyBit;
		if (!legacyBit) continue;
		fields |= 1u << i;
		if (mask & legacyBit) values |= 1u << i;
	}
	QueueFastLoadEdits(fields, values, true);
	FastLoadPumpIfOwner();
}

bool FastLoadOptionCommand(const char* name, const char* action) {
	unsigned fields = (1u << kFastLoadOptionCount) - 1u;
	if (name) {
		unsigned i = 0;
		while (i < kFastLoadOptionCount && _stricmp(name, kFastLoadOptions[i].name)) ++i;
		if (i == kFastLoadOptionCount) return false;
		fields = 1u << i;
	}
	if (action) {
		const bool enable = !_stricmp(action, "on");
		if (!name || (!enable && _stricmp(action, "off"))) return false;
		QueueFastLoadEdits(fields, enable ? fields : 0u, false);
	}
	g_fastLoadOptionReport.fetch_or(fields, std::memory_order_release);
	FastLoadPumpIfOwner();
	return true;
}

void FastLoadRequestProbe(FastLoadProbeRequest request, bool pumpIfOwner) {
	switch (request) {
	case FastLoadProbeRequest::Reset:
		g_fastLoadReset.store(true, std::memory_order_release);
		break;
	case FastLoadProbeRequest::Report:
		g_fastLoadReport.store(true, std::memory_order_release);
		break;
	}
	if (pumpIfOwner) FastLoadPumpIfOwner();
}
