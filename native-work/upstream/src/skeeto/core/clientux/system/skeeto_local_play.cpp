#include "clientux/system/skeeto_local_play.h"
#include "clientux/system/skeeto_local_play_bus_externs.h"
#include "clientux/listen/skeeto_listen_local.h"
#include "clientux/listen/skeeto_listen_local_externs.h"
#include "settings/skeeto_listen_local_settings.h"
#include "clientux/combat/skeeto_si_health.h"
#include "clientux/combat/skeeto_hit_feedback_runtime_externs.h"
#include "clientux/combat/skeeto_stagger_hud.h"
#include "clientux/system/skeeto_tank_predict.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"
#include "shared/skeeto_runtime.h"
#include "bus/helpers/skeeto_memread.h"
#include "shared/skeeto_ui_text.h"
#include "menu/shell/skeeto_menu_shell_externs.h"
#include <Windows.h>
#include <atomic>
#include <cstdio>
#include <cstring>

static constexpr int kSpawnVmt = 24;        // CBaseEntity::Spawn
static constexpr int kSetModelVmt = 27;

int g_offSurvCharServer = -1;
static constexpr int kGlobalsPEdictsOff = 0x58;
static constexpr int kEdictStride = 0x10;
static constexpr int kEntEdictOff = 0x28;
static constexpr int kEngPrecacheModel = 5;
static constexpr int kEngIsModelPrecached = 9;
static constexpr int kEngServerCommand = 37;
static constexpr int kEngServerExecute = 38;
static constexpr int kEngWorldToScreenMatrix = 37;
int g_witchId[8]{};
float g_witchFxPos[8][3]{};
bool g_witchFxPosValid[8]{};
static int g_witchCur = 0;
static int g_charWantProp = -1;
static char g_charWantModel[96]{};
static wchar_t g_charWantName[24]{};
static DWORD g_charReapplyAt = 0;
static DWORD g_charReapplyAt2 = 0;
static std::atomic_int g_charCommandPending{ -1 }; // -1=none, 0..7=character, 8=open picker
struct LocalPlayCharPick {
	int prop;
	const char* setting;
	const char* model;
	const wchar_t* name;
};

static const LocalPlayCharPick kLocalPlayChars[] = {
	{ 0, "nick",     "models/survivors/survivor_gambler.mdl",   L"Nick" },
	{ 1, "rochelle", "models/survivors/survivor_producer.mdl",  L"Rochelle" },
	{ 2, "coach",    "models/survivors/survivor_coach.mdl",     L"Coach" },
	{ 3, "ellis",    "models/survivors/survivor_mechanic.mdl",  L"Ellis" },
	{ 4, "bill",     "models/survivors/survivor_namvet.mdl",    L"Bill" },
	{ 5, "zoey",     "models/survivors/survivor_teenangst.mdl", L"Zoey" },
	{ 6, "francis",  "models/survivors/survivor_biker.mdl",     L"Francis" },
	{ 7, "louis",    "models/survivors/survivor_manager.mdl",   L"Louis" },
};

static bool LocalPlayOptsWanted() {
	return g_optLocalCharChange;
}

static void LocalPlayHpShow(const wchar_t* text);

static void LocalPlayResolveClientProps() {
	if (g_offMaxHealth >= 0 && g_offSurvivorCharacter >= 0)
		return;
	void* bc = GetIface("client.dll", "VClient016");
	if (!bc) return;
	using Fn = ClientClass*(__thiscall*)(void*);
	auto getCc = (Fn)VGet(bc, 7);
	if (!getCc || !IsExec((void*)getCc)) return;
	for (auto* cc = getCc(bc); cc; cc = cc->next) {
		if (!cc->name || !cc->table) continue;
		if (!strcmp(cc->name, "CTerrorPlayer")) {
			if (g_offMaxHealth < 0) g_offMaxHealth = FindOffset(cc->table, "m_iMaxHealth");
			if (g_offSurvivorCharacter < 0)
				g_offSurvivorCharacter = FindOffset(cc->table, "m_survivorCharacter");
		}
	}
	static bool s_logged = false;
	if (!s_logged) {
		s_logged = true;
		Log("localplay: props maxhp=%d zclass=%d hp=%d survChar=%d",
			g_offMaxHealth, g_offZombieClass, g_offHealth, g_offSurvivorCharacter);
	}
}





static void* LocalPlayGetGlobals() {
	void* pim = GetIface("server.dll", "PlayerInfoManager002");
	if (!pim || !IfaceAlive(pim)) return nullptr;
	using Fn = void*(__thiscall*)(void*);
	auto fn = (Fn)VGet(pim, 1);
	if (!fn || !IsExec((void*)fn)) return nullptr;
	return fn(pim);
}

static void* LocalPlayServerGameEnts() {
	void* sge = GetIface("server.dll", "ServerGameEnts001");
	return (sge && IfaceAlive(sge)) ? sge : nullptr;
}

static void* LocalPlayEdictToEntity(void* edict) {
	if (!edict || !PtrCommitted(edict)) return nullptr;
	void* sge = LocalPlayServerGameEnts();
	if (!sge) return nullptr;
	using Fn = void*(__thiscall*)(void*, void*);
	auto fn = (Fn)VGet(sge, 4); // EdictToBaseEntity
	if (!fn || !IsExec((void*)fn)) return nullptr;
	void* ent = fn(sge, edict);
	return (ent && PtrCommitted(ent)) ? ent : nullptr;
}

static void* LocalPlayEntityToEdict(void* ent) {
	if (!ent || !PtrCommitted(ent)) return nullptr;
	void* sge = LocalPlayServerGameEnts();
	if (!sge) return nullptr;
	using Fn = void*(__thiscall*)(void*, void*);
	auto fn = (Fn)VGet(sge, 3); // BaseEntityToEdict
	if (!fn || !IsExec((void*)fn)) return nullptr;
	void* ed = fn(sge, ent);
	return (ed && PtrCommitted(ed)) ? ed : nullptr;
}

// Listen-host server player only. Never guess stride/offset — that corrupted Charger AI.
static void* LocalPlayServerPlayer(int idx) {
	if (idx < 1 || idx > 64) return nullptr;
	uint8_t* g = (uint8_t*)LocalPlayGetGlobals();
	if (!g || !PtrCommitted(g + kGlobalsPEdictsOff + 4)) return nullptr;
	uint8_t* arr = *(uint8_t**)(g + kGlobalsPEdictsOff);
	if (!arr || !PtrCommitted(arr)) {
		static bool once = false;
		if (!once) { once = true; Log("localplay: pEdicts null @+0x%X", kGlobalsPEdictsOff); }
		return nullptr;
	}
	void* ed = arr + idx * kEdictStride;
	if (!PtrCommitted(ed)) return nullptr;
	void* ent = LocalPlayEdictToEntity(ed);
	if (!ent) return nullptr;
	// Cross-check: entity's edict pointer and BaseEntityToEdict must match.
	void* edFromEnt = nullptr;
	if (PtrCommitted((uint8_t*)ent + kEntEdictOff))
		edFromEnt = *(void**)((uint8_t*)ent + kEntEdictOff);
	void* edRound = LocalPlayEntityToEdict(ent);
	if (edFromEnt != ed && edRound != ed) {
		static int s_bad = 0;
		if (s_bad++ < 5)
			Log("localplay: server player reject idx=%d ed=%p ent=%p fromEnt=%p round=%p",
				idx, ed, ent, edFromEnt, edRound);
		return nullptr;
	}
	void** vt = *(void***)ent;
	if (!vt || !IsExec(vt[kSpawnVmt]) || !IsExec(vt[kSetModelVmt]))
		return nullptr;
	static bool s_ok = false;
	if (!s_ok) {
		s_ok = true;
		Log("localplay: server player ok idx=%d ent=%p pEdicts=%p stride=%d",
			idx, ent, (void*)arr, kEdictStride);
	}
	return ent;
}

static void* LocalPlayEngineServer() {
	void* es = GetIface("engine.dll", "VEngineServer022");
	if (!es) es = GetIface("engine.dll", "VEngineServer021");
	return (es && IfaceAlive(es)) ? es : nullptr;
}


static bool LocalPlayIsModelPrecached(const char* model) {
	if (!model || !model[0]) return false;
	void* es = LocalPlayEngineServer();
	if (!es) return false;
	using Fn = bool(__thiscall*)(void*, const char*);
	auto fn = (Fn)VGet(es, kEngIsModelPrecached);
	if (!fn || !IsExec((void*)fn)) return false;
	return fn(es, model);
}

static bool LocalPlayPrecacheModel(const char* model) {
	if (!model || !model[0]) return false;
	void* es = LocalPlayEngineServer();
	if (!es) return false;
	if (LocalPlayIsModelPrecached(model)) return true;
	using Fn = int(__thiscall*)(void*, const char*, bool);
	auto fn = (Fn)VGet(es, kEngPrecacheModel);
	if (!fn || !IsExec((void*)fn)) return false;
	const int idx = fn(es, model, false);
	Log("localplay: PrecacheModel '%s' -> %d", model, idx);
	return idx > 0 || LocalPlayIsModelPrecached(model);
}

void LocalPlayPrecacheAllSurvivors(const char* why) {
	if (!g_optLocalCharChange) return;
	static const char* kModels[] = {
		"models/survivors/survivor_gambler.mdl",
		"models/survivors/survivor_producer.mdl",
		"models/survivors/survivor_coach.mdl",
		"models/survivors/survivor_mechanic.mdl",
		"models/survivors/survivor_namvet.mdl",
		"models/survivors/survivor_teenangst.mdl",
		"models/survivors/survivor_biker.mdl",
		"models/survivors/survivor_manager.mdl",
	};
	static bool s_doneThisMap = false;
	static DWORD s_lastTry = 0;
	const DWORD now = GetTickCount();
	// Once per map is enough; IsModelPrecached still costs if we spam every Listen pump.
	if (s_doneThisMap && why && strcmp(why, "force") != 0 && strcmp(why, "char-menu") != 0)
		return;
	if (why && strcmp(why, "levelinit") == 0)
		s_doneThisMap = false;
	if (now - s_lastTry < 500 && why && strcmp(why, "force") != 0)
		return;
	s_lastTry = now;
	ListenLocalCvarWriteInt("precache_all_survivors", 1);
	int ok = 0, did = 0;
	for (int i = 0; i < 8; ++i) {
		if (LocalPlayIsModelPrecached(kModels[i])) { ++ok; continue; }
		if (LocalPlayPrecacheModel(kModels[i])) { ++ok; ++did; }
	}
	if (ok >= 8) s_doneThisMap = true;
	Log("localplay: survivor precache (%s) ok=%d/8 newly=%d", why ? why : "?", ok, did);
}

static void LocalPlayRememberChar(int prop, const char* model, const wchar_t* name) {
	g_charWantProp = prop;
	g_charWantModel[0] = 0;
	g_charWantName[0] = 0;
	if (model && model[0])
		strncpy_s(g_charWantModel, model, _TRUNCATE);
	if (name && name[0])
		wcsncpy_s(g_charWantName, name, _TRUNCATE);
}

static void LocalPlayScheduleCharReapply() {
	const DWORD now = GetTickCount();
	g_charReapplyAt = now + 80;
	g_charReapplyAt2 = now + 450;
}

// Apply to a survivor player index (local human or the idle bot that replaced them).
static bool LocalPlayChangeSurvivorAt(int idx, int prop, const char* model, const wchar_t* name, bool tip) {
	if (!ListenDetectHost()) return false;
	if (!g_optLocalCharChange) {
		if (tip) LocalPlayHpShow(UiText(UiId::Text_2823cc4e, L"换人物未开启（本地服页先打开开关）"));
		return false;
	}
	LocalPlayResolveClientProps();
	if (idx < 1) {
		Log("localplay: change survivor bad idx");
		return false;
	}
	void* ce = EntGet(idx);
	if (!EntReadable(ce) || g_offTeam < 0 || *(int*)((uint8_t*)ce + g_offTeam) != 2) {
		Log("localplay: change survivor needs survivor team idx=%d", idx);
		if (tip) LocalPlayHpShow(UiText(UiId::Text_eacb30f9, L"换人物失败：需要生还者"));
		return false;
	}
	// Windows: Zoey prop index crashes — use Rochelle prop with Zoey model (plugin default).
	int useProp = prop;
	if (prop == 5) useProp = 1; // ZOEY -> ROCHELLE prop

	void* se = LocalPlayServerPlayer(idx);
	if (!se) {
		Log("localplay: change survivor no server ent idx=%d", idx);
		if (tip) LocalPlayHpShow(UiText(UiId::Text_f934ffe3, L"换人物失败：找不到服务器实体"));
		return false;
	}

	// Client RecvProp offset works on CLIENT entity only (arms/icon prediction).
	if (g_offSurvivorCharacter >= 0 && g_offSurvivorCharacter <= 0x4000) {
		int* cslot = (int*)((uint8_t*)ce + g_offSurvivorCharacter);
		if (PtrCommitted(cslot)) {
			const int clientCur = *cslot;
			*cslot = useProp;
			// Find matching field on SERVER entity (same value 0–7).
			if (g_offSurvCharServer < 0 && clientCur >= 0 && clientCur <= 7) {
				int best = -1, bestDist = 0x7fffffff;
				for (int off = 0x800; off < 0x4800; off += 4) {
					int* p = (int*)((uint8_t*)se + off);
					if (!PtrCommitted(p)) continue;
					if (*p != clientCur) continue;
					int d = off - g_offSurvivorCharacter;
					if (d < 0) d = -d;
					if (d < bestDist) { bestDist = d; best = off; }
				}
				if (best >= 0) {
					g_offSurvCharServer = best;
					Log("localplay: server survChar off=%d (clientRecv=%d cur=%d)",
						best, g_offSurvivorCharacter, clientCur);
				} else {
					Log("localplay: server survChar scan miss clientCur=%d", clientCur);
				}
			}
		}
	}
	if (g_offSurvCharServer >= 0) {
		int* sslot = (int*)((uint8_t*)se + g_offSurvCharServer);
		if (PtrCommitted(sslot))
			*sslot = useProp;
	}

	if (model && model[0]) {
		if (!LocalPlayPrecacheModel(model)) {
			Log("localplay: model not precached '%s'", model);
			if (tip) LocalPlayHpShow(UiText(UiId::Text_9a80a557, L"换人物失败：模型未预缓存（关功能重进图后再开）"));
			return false;
		}
		using SetModelFn = void(__thiscall*)(void*, const char*);
		auto sm = (SetModelFn)VGet(se, kSetModelVmt);
		if (sm && IsExec((void*)sm))
			sm(se, model);
		else {
			Log("localplay: SetModel missing vmt=%d", kSetModelVmt);
			if (tip) LocalPlayHpShow(UiText(UiId::Text_93ccfd7d, L"换人物失败：SetModel不可用"));
			return false;
		}
	}
	Log("localplay: survivor idx=%d -> prop=%d/%d model=%s se=%p soff=%d",
		idx, prop, useProp, model ? model : "?", se, g_offSurvCharServer);
	if (tip && name && name[0]) {
		wchar_t tipBuf[96]{};
		swprintf_s(tipBuf, 96, UiText(UiId::Text_3f0ac02e, L"已切换人物：%s"), name);
		LocalPlayHpShow(tipBuf);
	}
	return true;
}

void LocalPlayChangeSurvivor(int prop, const char* model, const wchar_t* name) {
	LocalPlayRememberChar(prop, model, name);
	LocalPlayChangeSurvivorAt(EngLocal(), prop, model, name, true);
}

int LocalPlayCharacterFromToken(const char* token) {
	if (!token || !token[0]) return -1;
	for (int i = 0; i < (int)(sizeof(kLocalPlayChars) / sizeof(kLocalPlayChars[0])); ++i) {
		if (!_stricmp(token, kLocalPlayChars[i].setting)) return i;
	}
	if (!_stricmp(token, "n")) return 0;
	if (!_stricmp(token, "r")) return 1;
	if (!_stricmp(token, "c")) return 2;
	if (!_stricmp(token, "e")) return 3;
	if (!_stricmp(token, "b")) return 4;
	if (!_stricmp(token, "z")) return 5;
	if (!_stricmp(token, "f")) return 6;
	if (!_stricmp(token, "l")) return 7;
	return -1;
}

void LocalPlayQueueCharacter(int character) {
	if (!g_optLocalCharChange || character < 0 || character > 8) return;
	g_charCommandPending.store(character, std::memory_order_release);
}

void GameEventsLocalPlayOnPlayerSay(void* ev) {
	if (!ev || !g_optLocalCharChange) return;
	const int userId = EvInt(ev, "userid", 0);
	if (userId <= 0 || g_localUserId <= 0 || userId != g_localUserId) return;
	const char* text = EvStr(ev, "text", "");
	if (!text || text[0] != '!') return;
	if (!_stricmp(text, "!csm")) {
		LocalPlayQueueCharacter(8);
		return;
	}
	if (text[1] && !text[2])
		LocalPlayQueueCharacter(LocalPlayCharacterFromToken(text + 1));
}

void LocalPlayPumpCharacterCommand() {
	const int character = g_charCommandPending.exchange(-1, std::memory_order_acq_rel);
	if (character < 0) return;
	if (!g_optLocalCharChange || !ListenDetectHost() || !EngInGame()) return;
	if (character == 8) {
		MenuReturnReset();
		g_menuVisible = true;
		g_menuPage = kMenuPageLocalCharacterHub;
		g_menuSub = 0;
		MenuMarkDirty();
		EngClientCmd("play buttons/button14");
		return;
	}
	if (character >= (int)(sizeof(kLocalPlayChars) / sizeof(kLocalPlayChars[0]))) return;
	const LocalPlayCharPick& pick = kLocalPlayChars[character];
	LocalPlayChangeSurvivor(pick.prop, pick.model, pick.name);
}

void LocalPlayTickCharPersist() {
	if (!g_optLocalCharChange || g_charWantProp < 0 || !g_charWantModel[0]) return;
	if (!g_listenHost.load(std::memory_order_relaxed) || !EngInGame()) return;
	const DWORD now = GetTickCount();
	auto fire = [&](DWORD* slot) {
		if (!*slot || now < *slot) return;
		*slot = 0;
		const int local = EngLocal();
		if (local < 1) return;
		void* ce = EntGet(local);
		// Don't touch while idle/spectating — avoids hitching go_afk / takeover.
		if (!EntReadable(ce) || g_offTeam < 0 || *(int*)((uint8_t*)ce + g_offTeam) != 2)
			return;
		LocalPlayChangeSurvivorAt(local, g_charWantProp, g_charWantModel, nullptr, false);
	};
	fire(&g_charReapplyAt);
	fire(&g_charReapplyAt2);
}

void GameEventsLocalPlayOnCharBotSwap(void* ev, bool playerTookBot) {
	if (!ev || !g_optLocalCharChange || g_charWantProp < 0 || !g_charWantModel[0]) return;
	if (!g_listenHost.load(std::memory_order_relaxed)) return;
	RefreshLocalUserId();
	const int playerUid = EvInt(ev, "player");
	if (g_localUserId > 0 && playerUid > 0 && playerUid != g_localUserId)
		return;
	// Idle (player_bot_replace): do NOT SetModel here — that hitch made go_afk feel sluggish.
	// Takeover (bot_player_replace): engine restores stock character — re-apply after settle.
	if (playerTookBot) {
		LocalPlayScheduleCharReapply();
		Log("localplay: bot_player_replace -> reapply char prop=%d", g_charWantProp);
	}
}

void GameEventsLocalPlayOnRoundBoundary(bool start) {
	if (start) {
		LocalPlayResetHpLives();
		memset(g_witchId, 0, sizeof(g_witchId));
		memset(g_witchFxPosValid, 0, sizeof(g_witchFxPosValid));
		g_witchCur = 0;
	}
	StaggerHudClear();
	WorldTankPredictClear();
}

static void LocalPlayHpShow(const wchar_t* text) {
	if (!text || !text[0]) return;
	wcsncpy(g_hpTipLine, text, 159);
	g_hpTipLine[159] = 0;
	g_hpTipUntil = GetTickCount() + 2200;
}






static bool WitchFxCacheOrigin(int slot, int id) {
	if (slot < 0 || slot >= 8 || id <= 0 || g_offOriginCommon < 0 || g_offOriginCommon > 0x4000)
		return false;
	void* e = EntGet(id);
	if (!EntReadable(e)) return false;
	float* o = (float*)((uint8_t*)e + g_offOriginCommon);
	if (!PtrCommitted(o) || !(o[0] == o[0]) || !(o[1] == o[1]) || !(o[2] == o[2])) return false;
	g_witchFxPos[slot][0] = o[0];
	g_witchFxPos[slot][1] = o[1];
	g_witchFxPos[slot][2] = o[2] + 40.f;
	g_witchFxPosValid[slot] = true;
	return true;
}

static int LocalPlayEnsureWitchSlot(int id) {
	if (id <= 0) return -1;
	for (int i = 0; i < 8; ++i) {
		if (g_witchId[i] == id)
			return i;
	}
	int slot = -1;
	for (int i = 0; i < 8; ++i) {
		if (g_witchId[i] <= 0) {
			slot = i;
			break;
		}
	}
	if (slot < 0) {
		slot = g_witchCur;
		g_witchCur = (g_witchCur + 1) % 8;
	}
	g_witchId[slot] = id;
	g_witchFxPosValid[slot] = false;
	WitchFxCacheOrigin(slot, id);
	return slot;
}

void GameEventsLocalPlayOnWitchSpawn(void* ev) {
	if (!g_optKillFx || !ev) return;
	int id = EvInt(ev, "witchid");
	if (id <= 0) id = EvInt(ev, "entityid");
	if (id <= 0) return;
	LocalPlayEnsureWitchSlot(id);
}


void GameEventsLocalPlayOnWitchKilled(void* ev) {
	if (!ev) return;
	const int id = EvInt(ev, "witchid");
	for (int i = 0; i < 8; ++i) {
		if (g_witchId[i] == id) {
			g_witchId[i] = 0;
			g_witchFxPosValid[i] = false;
		}
	}
}




void LocalPlayRestore(const char* why) {
	g_offSurvCharServer = -1;
	g_charCommandPending.store(-1, std::memory_order_release);
	// HP bar is client UX now — do not clear it when leaving listen-host localplay.
	g_hpTipUntil = 0;
	g_hpTipLine[0] = 0;
	if (why && why[0])
		Log("localplay: restored (%s)", why);
}

void LocalPlaySync(const char* why) {
	if (!ListenDetectHost()) {
		LocalPlayRestore(why ? why : "not-host");
		return;
	}
	if (!LocalPlayOptsWanted()) {
		LocalPlayRestore("opts-off");
		return;
	}
	LocalPlayResolveClientProps();
	Log("localplay: sync (%s) char=%d",
		why ? why : "?", g_optLocalCharChange ? 1 : 0);
}


void LocalPlaySetCharChangeEnabled(bool enabled, const char* why) {
	g_optLocalCharChange = enabled;
	if (enabled) {
		if (EngInGame() && ListenDetectHost())
			LocalPlayPrecacheAllSurvivors(why ? why : "char-enable");
		return;
	}
	static const char* kPrecache[] = { "precache_all_survivors", nullptr };
	static const char* kPrecacheOff[] = { "precache_all_survivors", nullptr };
	ListenLocalRestoreNamed(kPrecacheOff);
	ListenLocalSnapForget("precache_all_survivors");
	g_charCommandPending.store(-1, std::memory_order_release);
	g_charWantProp = -1;
	g_charWantModel[0] = 0;
	g_charWantName[0] = 0;
	g_charReapplyAt = 0;
	g_charReapplyAt2 = 0;
}


void LocalPlayMenuPickCharacter(int digit) {
	if (digit < 1 || digit > 8) return;
	const LocalPlayCharPick& c = kLocalPlayChars[digit - 1];
	LocalPlayChangeSurvivor(c.prop, c.model, c.name);
}
