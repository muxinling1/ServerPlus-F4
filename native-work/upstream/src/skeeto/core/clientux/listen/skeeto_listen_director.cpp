#include "clientux/listen/skeeto_listen_director.h"
#include "clientux/listen/skeeto_listen_director_bus_externs.h"
#include "hud/satellite/skeeto_hud.h"
#include "bus/skeeto_host.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "shared/skeeto_ui_text.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/helpers/skeeto_memread.h"
#include "clientux/listen/skeeto_listen_local_externs.h"
#include <algorithm>
#include <cstdio>
#include <cstring>


void LocalDirectorNudgeScreen(int dx, int dy) {
	HudNudgeAbs(&g_localDirectorAbs, &g_localDirectorOffX, &g_localDirectorOffY,
		g_localDirectorAlign, dx, dy);
}

const wchar_t* DirectorTempoName(int tempo) {
	switch (tempo) {
	case 0: return L"BUILD_UP";
	case 1: return L"SUSTAIN_PEAK";
	case 2: return L"PEAK_FADE";
	case 3: return L"RELAX";
	default: return L"";
	}
}

struct ListenDirectorInfo {
	int tempo = 0;
	bool haveRemain = false;
	int remainSec = 0;
	bool haveLock = false;
	bool locked = false;
	bool haveFlow = false;
	int flow = 0;
};

static bool ListenFloatOk(float v, float lo, float hi) {
	return v == v && v >= lo && v <= hi;
}

// Listen-host server.dll only. Client tempo at director+0x10EC is a different object.
// This server.dll (x86, SHA-256 a93ec916a8f26fbea85688c321d2ba8dd346d435fab09a0b926dd950c2e1ea12):
// CDirector+0x194 is the 0..3 tempo, +0x1A0 is the phase-timer timestamp.
// RELAX stores the lead flow at +0x1A4 and leaves for BUILD_UP once that lead passes
// +0x1A4 + RelaxMaxFlowTravel. +0x24C is the lead's current flow, not the map length.
static void** ListenDirectorSlot() {
	static const auto slot = []() -> void** {
		const uintptr_t music = FindPat("server.dll",
			"55 8B EC 83 EC ?? 56 57 8B F9 8B 0D ?? ?? ?? ?? E8 ?? ?? ?? ?? 84 C0 0F");
		void** address = nullptr;
		if (music) skmem::Copy(&address, reinterpret_cast<const void*>(music + 12), sizeof(address));
		return address;
	}();
	return slot;
}

namespace {
using FindServerCommon = void*(__thiscall*)(void*, void*, const char*);
struct ListenCommonSearch { void* list; FindServerCommon find; };

ListenCommonSearch ResolveListenCommonSearch() {
	// Retail x86 6c543884...: Entities.FindByClassname registration points to
	// RVA 0x21e300. Its inner call uses gEntList and FindEntityByClassname,
	// without crossing into VScript or allocating script handles.
	uintptr_t refs[2]{};
	if (CountPat("server.dll", "8B 4D 0C 51 50 B9 ?? ?? ?? ?? E8 82 65 E9 FF 5F 85 C0 74 0B 8B C8", refs, 2) != 1)
		return {};
	const auto code = refs[0];
	void* list = nullptr;
	if (!skmem::Copy(&list, reinterpret_cast<const void*>(code + 6), sizeof(list)) || !list) return {};
	const auto target = code + 15 - 0x169a7e;
	uint8_t bytes[11]{};
	constexpr uint8_t prefix[]{0x55,0x8b,0xec,0x53,0x56,0x8b,0xf1,0x8b,0x4d,0x08,0x57};
	if (!IsExec(reinterpret_cast<void*>(target))
		|| !skmem::Copy(bytes, reinterpret_cast<const void*>(target), sizeof(bytes))
		|| std::memcmp(bytes, prefix, sizeof(bytes)) != 0) return {};
	auto field = [](const char* sig, const char* name) {
		const uintptr_t address = FindPat("server.dll", sig);
		const char* value = nullptr;
		char fieldName[32]{};
		return address && skmem::Copy(&value, reinterpret_cast<const void*>(address + 6), sizeof(value))
			&& skmem::CopyCStr(fieldName, sizeof(fieldName), value) && std::strcmp(fieldName, name) == 0;
	};
	if (!field("C7 05 ?? ?? ?? ?? ?? ?? ?? ?? C7 05 ?? ?? ?? ?? EC 00 00 00 C7 05 ?? ?? ?? ?? ?? ?? ?? ?? 89 35", "m_iHealth")
		|| !field("C7 05 ?? ?? ?? ?? ?? ?? ?? ?? C7 05 ?? ?? ?? ?? F0 00 00 00 89 35 ?? ?? ?? ?? 89 35 ?? ?? ?? ?? 89 35", "m_lifeState"))
		return {};
	return {list, reinterpret_cast<FindServerCommon>(target)};
}

__declspec(noinline) bool CountLiveServerCommons(ListenCommonSearch search, int& count) {
	static bool rejected = false;
	if (rejected) return false;
	__try {
		void* previous = nullptr;
		int live = 0;
		for (int visited = 0; visited <= 2047; ++visited) {
			void* entity = search.find(search.list, previous, "infected");
			if (!entity) { count = live; return true; }
			if (entity == previous) return false;
			previous = entity;
			int health = 0;
			uint8_t life = 0;
			if (!EntRead(entity, 0xec, &health) || !EntRead(entity, 0xf0, &life)) return false;
			if (health > 0 && life == 0) ++live; // LIFE_ALIVE; no death-throes entities.
		}
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		skmem::NoteFault(reinterpret_cast<uintptr_t>(search.find));
		rejected = true;
	}
	return false;
}
} // namespace

bool ListenLiveCommonCount(int& count) {
	if (!ListenIsHost() || GetCurrentThreadId() != g_paintTid || !EngInGame() || EngDrawingLoading())
		return false;
	static const ListenCommonSearch search = ResolveListenCommonSearch();
	return search.find && CountLiveServerCommons(search, count);
}

bool ListenCampaignFlowPercent(int* percent) {
	if (!ListenIsHost()) return false;
	const char* mode = ReadMpGamemode();
	if (!mode || (_stricmp(mode, "coop") && _stricmp(mode, "realism"))) return false;
	// server.dll x86 6c543884...: GetMaxFlowDistance's registered VScript
	// accessor loads TheNavMesh and returns its +0x5f8 float. The director
	// getter independently returns +0x24c (GetFurthestSurvivorFlow).
	static const auto meshSlot = []() -> void** {
		const uintptr_t getter = FindPat("server.dll", "A1 ?? ?? ?? ?? D9 80 F8 05 00 00 C3");
		void** address = nullptr;
		if (getter) skmem::Copy(&address, reinterpret_cast<const void*>(getter + 1), sizeof(address));
		return address;
	}();
	void** directorSlot = ListenDirectorSlot();
	if (!meshSlot || !directorSlot) return false;
	void* mesh = nullptr;
	void* director = nullptr;
	float maximum = 0.f;
	float lead = 0.f;
	if (!skmem::Copy(&mesh, meshSlot, sizeof(mesh)) || !EntRead(mesh, 0x5f8, &maximum)
		|| !skmem::Copy(&director, directorSlot, sizeof(director)) || !EntRead(director, 0x24c, &lead)
		|| !ListenFloatOk(maximum, 1.f, 1000000.f) || !ListenFloatOk(lead, 0.f, 1000000.f)) return false;
	*percent = static_cast<int>((std::min)(100.f, lead / maximum * 100.f));
	return true;
}

static bool ListenDirectorSample(ListenDirectorInfo* out) {
	static bool tried = false;
	static void** globalsSlot = nullptr;
	if (!tried) {
		tried = true;
		const uintptr_t nowFn = FindPat("server.dll", "A1 ?? ?? ?? ?? D9 40 0C C3");
		if (nowFn && PtrCommitted((void*)(nowFn + 5))) {
			const uintptr_t slot = *(uint32_t*)(nowFn + 1);
			if (slot && PtrCommitted((void*)slot)) globalsSlot = (void**)slot;
		}
		Log("listen director: dir=%p time=%p", ListenDirectorSlot(), globalsSlot);
	}
	void** dirSlot = ListenDirectorSlot();
	if (!out || !dirSlot || !PtrCommitted(dirSlot)) return false;
	void* dir = *dirSlot;
	if (!dir || !PtrCommitted(dir)) return false;
	auto* base = (uint8_t*)dir;
	if (!PtrCommitted(base + 0x194)) return false;
	const int tempo = *(int*)(base + 0x194);
	if (tempo < 0 || tempo > 3) return false;
	*out = {};
	out->tempo = tempo;
	if (globalsSlot && PtrCommitted(globalsSlot) && PtrCommitted(base + 0x1A0)) {
		void* globals = *globalsSlot;
		if (globals && PtrCommitted((uint8_t*)globals + 0xC)) {
			const float now = *(float*)((uint8_t*)globals + 0xC);
			const float stamp = *(float*)(base + 0x1A0);
			const float left = stamp - now;
			if (ListenFloatOk(now, 0.f, 1000000.f) && ListenFloatOk(stamp, 0.f, 1000000.f)
				&& left > 0.f && left <= 600.f) {
				out->haveRemain = true;
				out->remainSec = (int)(left + 0.5f);
			}
		}
	}
	void* mode = nullptr;
	void* flag = nullptr;
	void* pace = nullptr;
	if (PtrCommitted(base + 0x648)) {
		mode = *(void**)(base + 0x638);
		flag = *(void**)(base + 0x640);
		pace = *(void**)(base + 0x644);
	}
	if (mode && flag && pace && PtrCommitted(mode) && PtrCommitted((uint8_t*)mode + 0x111)
		&& PtrCommitted(flag) && PtrCommitted((uint8_t*)pace + 8)) {
		const char* gameMode = ReadMpGamemode();
		out->haveLock = true;
		out->locked = (gameMode && !_stricmp(gameMode, "versus"))
			|| *(int*)mode != 5
			|| *(uint8_t*)flag != 0
			|| *(uint8_t*)((uint8_t*)mode + 0x111) != 0
			|| *(uint8_t*)((uint8_t*)pace + 8) != 0;
	}
	if (out->tempo == 3 && PtrCommitted(base + 0x1A4) && PtrCommitted(base + 0x24C)) {
		const float anchor = *(float*)(base + 0x1A4);
		const float lead = *(float*)(base + 0x24C);
		int limitN = 0;
		float limit = 0.f;
		static void* travel = nullptr;
		if (!travel) travel = FindCvarVar("director_relax_max_flow_travel");
		if (travel && CvarReadPair(travel, &limitN, &limit)
			&& ListenFloatOk(anchor, 0.f, 1000000.f) && ListenFloatOk(lead, 0.f, 1000000.f)
			&& ListenFloatOk(limit, 0.f, 100000.f)) {
			float left = anchor + limit - lead;
			if (left < 0.f) left = 0.f;
			out->haveFlow = true;
			out->flow = (int)(left + 0.5f);
		}
	}
	return true;
}

void ListenDirectorPanelPaint() {
	const bool preview = HudMenuPage(kMenuPageLocalDirector);
	const bool peer = HudLayoutPeer(g_optLocalDirector, kMenuPageLocalDirector);
	if (!preview && !ListenDetectHost()) return;
	if (peer && !ListenDetectHost()) return;
	if (!g_run.load(std::memory_order_relaxed) || !SkeetoFeaturesOn()) return;
	if (!g_engine || !EngInGame() || EngDrawingLoading() || HudCustomHidden()) return;
	if (!MenuEnsureSurf()) return;
	ListenDirectorInfo info{};
	const bool live = ListenDetectHost() && ListenDirectorSample(&info);
	const wchar_t* livePhase = live ? DirectorTempoName(info.tempo) : L"";
	if ((!livePhase || !livePhase[0]) && !preview && !peer) return;
	wchar_t rows[4][96]{};
	int rowN = 0;
	int accentTempo = 0;
	if (livePhase && livePhase[0]) {
		accentTempo = info.tempo;
		swprintf_s(rows[rowN++], UiText(UiId::LocalDirectorPhase, L"阶段  %s"), livePhase);
		if (info.tempo == 3 && info.haveRemain && (!info.haveFlow || info.flow > 0))
			swprintf_s(rows[rowN++], UiText(UiId::LocalDirectorCountdown, L"倒计时  %d 秒"), info.remainSec);
		if (info.haveLock)
			swprintf_s(rows[rowN++], UiText(UiId::LocalDirectorLock, L"锁定  %s"),
				info.locked ? UiText(UiId::LocalDirectorLockOn, L"是") : UiText(UiId::LocalDirectorLockOff, L"否"));
		if (info.haveFlow)
			swprintf_s(rows[rowN++], UiText(UiId::LocalDirectorFlow, L"路程  %d 码"), info.flow);
	} else {
		swprintf_s(rows[rowN++], UiText(UiId::LocalDirectorPhase, L"阶段  %s"), L"BUILD_UP");
		swprintf_s(rows[rowN++], UiText(UiId::LocalDirectorCountdown, L"倒计时  %d 秒"), 12);
		swprintf_s(rows[rowN++], UiText(UiId::LocalDirectorLock, L"锁定  %s"), UiText(UiId::LocalDirectorLockOff, L"否"));
		swprintf_s(rows[rowN++], UiText(UiId::LocalDirectorFlow, L"路程  %d 码"), 3000);
	}
	ClampLocalDirectorHud();
	const int want = HudFontPx(g_localDirectorFont);
	static SurfOwnedHudFont directorFont;
	const unsigned long font = SurfAcquireOwnedHudFont(directorFont, want, 700,
		kFontFlagAntiAlias | kFontFlagDropShadow);
	if (!font) return;
	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh) || sw < 640 || sh < 400) return;
	int textW = 0;
	for (int i = 0; i < rowN; ++i) {
		const int w = SurfTextWFont(font, rows[i]);
		if (w > textW) textW = w;
	}
	const int sc = g_localDirectorScale;
	const int lineH = directorFont.linePx + HudScalePx(4, sc);
	const int pad = HudScalePx(10, sc);
	const int bar = HudScalePx(3, sc);
	const int panelW = textW + pad * 2 + bar + HudScalePx(6, sc);
	const int panelH = lineH * rowN + pad * 2;
	int x = 0, y = 0;
	HudFinalizePos(&g_localDirectorAbs, &g_localDirectorOffX, &g_localDirectorOffY,
		g_localDirectorAlign, sw, sh, panelW, panelH, &x, &y);
	const COLORREF accent = DirectorTempoColor(accentTempo);
	HudPanelShadow(x, y, panelW, panelH);
	HudGlassBody(x, y, panelW, panelH);
	HudTopAccent(x, y, panelW, accent, 2);
	HudCornerBrackets(x, y, panelW, panelH, HudScalePx(8, sc), accent, 150);
	SurfColor(GetRValue(accent), GetGValue(accent), GetBValue(accent), 200);
	SurfFill(x, y + 2, x + bar, y + panelH - 2);
	for (int i = 0; i < rowN; ++i) {
		const int rowY = y + pad + lineH * i;
		if (i > 0) {
			SurfColor(255, 255, 255, 22);
			SurfFill(x + pad + bar, rowY - HudScalePx(2, sc), x + panelW - pad, rowY - HudScalePx(1, sc));
		}
		SurfTextAt(font, x + pad + bar + HudScalePx(4, sc), rowY,
			i == 0 ? accent : RGB(236, 242, 246), rows[i]);
	}
}

COLORREF DirectorTempoColor(int tempo) {
	switch (tempo) {
	case 0: return RGB(242, 76, 92);    // BUILD_UP
	case 1: return RGB(255, 178, 58);   // SUSTAIN_PEAK
	case 2: return RGB(80, 164, 236);    // PEAK_FADE
	case 3: return RGB(72, 214, 132);    // RELAX
	default: return RGB(72, 214, 132);
	}
}
