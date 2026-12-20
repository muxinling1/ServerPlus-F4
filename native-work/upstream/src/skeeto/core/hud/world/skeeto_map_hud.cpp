#include "bus/helpers/skeeto_surf_helpers.h"
#include "hud/ammo/skeeto_overlay_frame.h"
#include "shared/skeeto_ui_text.h"
#include "hud/satellite/skeeto_hud.h"
#include "bus/helpers/skeeto_memread.h"
#include "hud/satellite/skeeto_elim_persist.h"
#include "shared/skeeto_mission.h"
#include "platform/skeeto_game_files.h"
#include <cstring>
#include <cstdio>

static SurfOwnedHudFont mapLayoutFontSlot;
static SurfOwnedHudFont mapLayoutFontSmSlot;

// Map / campaign chapter HUD + mission title pump.

void MapHudResetPos() {
	g_mapHudAlign = 4;
	g_mapHudOffX = 0;
	g_mapHudOffY = 8;
	g_mapHudAbs = false;
}
void MapHudNudgeScreen(int dx, int dy) {
	HudNudgeAbs(&g_mapHudAbs, &g_mapHudOffX, &g_mapHudOffY, g_mapHudAlign, dx, dy);
}
void MapHudInvalidateFont() {
	g_mapHudFontId = 0;
	g_mapHudFontTall = 0;
	g_mapHudFontSmId = 0;
	g_mapHudFontSmTall = 0;
	g_mapHudLayoutStem[0] = 0;
	g_mapHudLayoutScale = -1;
	g_mapHudLayoutFontBase = -1;
}

void MapHudEnsureFonts() {
	ClampMapHud();
	const int flags = kFontFlagAntiAlias | kFontFlagDropShadow | kFontFlagOutline;
	int sm = g_mapHudFont * 3 / 4;
	if (sm < 16) sm = 16;
	const int mainWant = HudFontPx(g_mapHudFont), smWant = HudFontPx(sm);
	if (!g_mapHudFontId || g_mapHudFontTall != mainWant) {
		static SurfOwnedHudFont mapMainFont;
		unsigned long f = SurfAcquireOwnedHudFont(mapMainFont, mainWant, 800, flags);
		if (f) { g_mapHudFontId = f; g_mapHudFontTall = mainWant; }
	}
	if (!g_mapHudFontSmId || g_mapHudFontSmTall != smWant) {
		static SurfOwnedHudFont mapSmallFont;
		unsigned long f = SurfAcquireOwnedHudFont(mapSmallFont, smWant, 650, kFontFlagAntiAlias | kFontFlagDropShadow);
		if (f) { g_mapHudFontSmId = f; g_mapHudFontSmTall = smWant; }
	}
}

void MapHudStem(const char* map, char* out, int outN) {
	if (!out || outN <= 0) return;
	out[0] = 0;
	if (!map || !map[0]) return;
	const char* p = map;
	if (!_strnicmp(p, "maps/", 5) || !_strnicmp(p, "maps\\", 5)) p += 5;
	const char* slash = strrchr(p, '/');
	if (!slash) slash = strrchr(p, '\\');
	if (slash) p = slash + 1;
	strncpy(out, p, outN - 1);
	out[outN - 1] = 0;
	const size_t n = strlen(out);
	if (n > 4 && !_stricmp(out + n - 4, ".bsp"))
		out[n - 4] = 0;
}

const wchar_t* MapHudCampaignName(int camp) {
	switch (camp) {
	case 1: return UiText(UiId::Text_0650cbc4, L"死亡中心");
	case 2: return UiText(UiId::Text_aeebb913, L"黑色狂欢节");
	case 3: return UiText(UiId::Text_fbc9b38d, L"沼泽激战");
	case 4: return UiText(UiId::Text_01e9e325, L"暴风骤雨");
	case 5: return UiText(UiId::Text_56f58412, L"教区");
	case 6: return UiText(UiId::Text_d484ccce, L"短暂时刻");
	case 7: return UiText(UiId::Text_66ec98fa, L"牺牲");
	case 8: return UiText(UiId::Text_7357c8a0, L"毫不留情");
	case 9: return UiText(UiId::Text_ce6e5cf8, L"坠机险途");
	case 10: return UiText(UiId::Text_d0d4e433, L"死亡丧钟");
	case 11: return UiText(UiId::Text_6bc66717, L"寂静时分");
	case 12: return UiText(UiId::Text_012171a0, L"血腥收获");
	case 13: return UiText(UiId::Text_771ae2e6, L"刺骨寒溪");
	case 14: return UiText(UiId::Text_f420c849, L"临死一搏");
	default: return nullptr;
	}
}

int MapHudCampaignChapters(int camp) {
	static const int k[] = {
		0,
		4, // c1 Dead Center
		5, // c2 Dark Carnival
		4, // c3 Swamp Fever
		5, // c4 Hard Rain
		5, // c5 The Parish
		3, // c6 The Passing
		3, // c7 The Sacrifice
		5, // c8 No Mercy
		2, // c9 Crash Course
		5, // c10 Death Toll
		5, // c11 Dead Air
		5, // c12 Blood Harvest
		4, // c13 Cold Stream
		2, // c14 The Last Stand
	};
	if (camp < 1 || camp > 14) return 0;
	return k[camp];
}

void MapHudParse(const char* stem, int* camp, int* chap) {
	if (camp) *camp = 0;
	if (chap) *chap = 0;
	if (!stem || !stem[0]) return;
	if ((stem[0] == 'c' || stem[0] == 'C') && stem[1] >= '1' && stem[1] <= '9') {
		int i = 1, c = 0;
		while (stem[i] >= '0' && stem[i] <= '9') {
			c = c * 10 + (stem[i] - '0');
			++i;
		}
		if ((stem[i] == 'm' || stem[i] == 'M') && stem[i + 1] >= '1' && stem[i + 1] <= '9') {
			int j = i + 1, m = 0;
			while (stem[j] >= '0' && stem[j] <= '9') {
				m = m * 10 + (stem[j] - '0');
				++j;
			}
			if (c >= 1 && c <= 99 && m >= 1 && m <= 20 && (stem[j] == '_' || stem[j] == 0)) {
				if (camp) *camp = c;
				if (chap) *chap = m;
				return;
			}
		}
	}
	int found = 0;
	for (int i = 0; stem[i]; ++i) {
		if ((stem[i] != 'm' && stem[i] != 'M') || stem[i + 1] < '1' || stem[i + 1] > '9')
			continue;
		if (i > 0 && stem[i - 1] != '_')
			continue;
		int j = i + 1, m = 0;
		while (stem[j] >= '0' && stem[j] <= '9') {
			m = m * 10 + (stem[j] - '0');
			++j;
		}
		if (m >= 1 && m <= 20 && (stem[j] == '_' || stem[j] == 0 || stem[j] == '.'))
			found = m;
	}
	if (chap) *chap = found;
}

// Paint-owned, one mission (<=64 KiB) per 100 ms, <=256 enumeration entries.
// No recurring IO after completion on the same map. A new map must check its
// own potentially conflicting definitions. Disable/disconnect cancels on Paint.
static DlcGameGlobScan* g_mapMissionScan = nullptr;
static char g_mapMissionStem[80]{}, g_mapMissionMode[64]{};
static skmission::Chapters g_mapMissionChapters{};
static wchar_t g_mapMissionTitle[64]{}, g_mapMissionChapterName[64]{};
static int g_mapMissionChap = 0, g_mapMissionEntries = 0;
static bool g_mapMissionDone = false, g_mapMissionConflict = false;
static DWORD g_mapMissionNext = 0;

// Resolve at scan completion on Paint, never in either HUD's draw loop.
// Mission text is UTF-8; older locally encoded mission files use the ANSI fallback.
static void MapHudResolveMissionText(const char* text, wchar_t (&out)[64]) {
	out[0] = 0;
	if (!text[0]) return;
	if (text[0] == '#') {
		void* localize = GetIface("vgui2.dll", "VGUI_Localize005");
		if (!localize || !IfaceAlive(localize)) return;
		using FindFn = wchar_t*(__thiscall*)(void*, const char*);
		// Same verified interface/slot as the existing BOT-name localization path.
		const wchar_t* found = ((FindFn)(*(void***)localize)[2])(localize, text);
		if (!found || found[0] == '#') return;
		wcsncpy_s(out, found, _TRUNCATE);
	} else {
		wchar_t wide[260]{};
		if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, -1, wide, 260)
			&& !MultiByteToWideChar(CP_ACP, 0, text, -1, wide, 260)) return;
		wcsncpy_s(out, wide, _TRUNCATE);
	}
	// Names occupy one line even when author metadata contains tabs/newlines.
	for (wchar_t* p = out; *p; ++p) if (*p < L' ') *p = L' ';
	size_t len = wcslen(out);
	while (len && out[len - 1] == L' ') out[--len] = 0;
	size_t first = 0; while (out[first] == L' ') ++first;
	if (first) memmove(out, out + first, (len - first + 1) * sizeof(wchar_t));
}

static void MapHudMissionFile(const char* filename, void*) {
	if (!filename || strchr(filename, '/') || strchr(filename, '\\') || strstr(filename, "..")) return;
	char path[300]{}; snprintf(path, sizeof(path), "missions/%s", filename);
	void* data = nullptr; int size = 0;
	if (!DlcReadGameBinaryLimited(nullptr, path, &data, &size, 65536)) return;
	skmission::Chapters chapters{};
	const bool valid = skmission::Parse((const char*)data, (size_t)size, g_mapMissionMode, chapters);
	free(data);
	if (!valid) return;
	const int chapter = skmission::Index(chapters, g_mapMissionStem);
	if (!chapter) return;
	if (!g_mapMissionChap) { g_mapMissionChapters = chapters; g_mapMissionChap = chapter; }
	else if (g_mapMissionChapters.count != chapters.count
		|| memcmp(g_mapMissionChapters.maps, chapters.maps, sizeof(chapters.maps))) g_mapMissionConflict = true;
	else {
		// Agreeing chapter lists can still have ambiguous display names. Preserve
		// the known count and suppress only the conflicting labels.
		if (strcmp(g_mapMissionChapters.title, chapters.title)) g_mapMissionChapters.title[0] = 0;
		if (strcmp(g_mapMissionChapters.names[chapter - 1], chapters.names[chapter - 1]))
			g_mapMissionChapters.names[chapter - 1][0] = 0;
	}
}

void MapHudMissionPump(const char* mode) {
	if (!mode || !mode[0] || !g_elimLastMap[0]) {
		if (g_mapMissionScan) { DlcGameGlobScanCancel(g_mapMissionScan); g_mapMissionScan = nullptr; }
		// Keep a finished name cache across the loading paint. Chapter stats
		// freezes the display names, and a null mode must not wipe them first.
		if (!g_mapMissionDone && g_mapMissionStem[0]) {
			g_mapMissionStem[0] = g_mapMissionMode[0] = 0;
			g_mapMissionChapters = {};
			g_mapMissionChap = 0;
			g_mapHudLayoutStem[0] = 0;
			g_mapMissionTitle[0] = g_mapMissionChapterName[0] = 0;
		}
		return;
	}
	char stem[80]{}; MapHudStem(g_elimLastMap, stem, 80);
	if (_stricmp(g_mapMissionStem, stem) || _stricmp(g_mapMissionMode, mode)) {
		if (g_mapMissionScan) { DlcGameGlobScanCancel(g_mapMissionScan); g_mapMissionScan = nullptr; }
		strncpy_s(g_mapMissionStem, stem, _TRUNCATE); strncpy_s(g_mapMissionMode, mode, _TRUNCATE);
		g_mapMissionChap = 0; g_mapMissionEntries = 0; g_mapMissionNext = 0; g_mapMissionConflict = false; g_mapMissionDone = false;
		g_mapMissionChapters = {};
		g_mapMissionTitle[0] = g_mapMissionChapterName[0] = 0;
		int camp = 0, chapter = 0; MapHudParse(stem, &camp, &chapter);
		if (camp >= 1 && camp <= 14) {
			g_mapMissionDone = true; // official fast path: no mission enumeration/IO
			if (chapter > 0) {
				char token[80]{};
				snprintf(token, sizeof(token), "#L4D360UI_LevelName_COOP_C%dM%d", camp, chapter);
				MapHudResolveMissionText(token, g_mapMissionChapterName);
			}
		}
		g_mapHudLayoutStem[0] = 0;
	}
	if (g_mapMissionDone) return;
	const DWORD now = GetTickCount(); if (g_mapMissionNext && (LONG)(now - g_mapMissionNext) < 0) return;
	g_mapMissionNext = now + 100;
	if (!g_mapMissionScan) g_mapMissionScan = DlcGameGlobScanBegin("missions/*.txt");
	if (!g_mapMissionScan) { g_mapMissionDone = true; return; }
	const int result = DlcGameGlobScanPump(g_mapMissionScan, 1, &MapHudMissionFile, nullptr);
	if (result || ++g_mapMissionEntries >= 256) {
		DlcGameGlobScanCancel(g_mapMissionScan); g_mapMissionScan = nullptr; g_mapMissionDone = true;
		// An incomplete inventory or conflicting definitions cannot establish a denominator.
		if (g_mapMissionConflict || result != 1) { g_mapMissionChap = 0; g_mapMissionChapters = {}; }
		if (g_mapMissionChap > 0) {
			MapHudResolveMissionText(g_mapMissionChapters.title, g_mapMissionTitle);
			MapHudResolveMissionText(g_mapMissionChapters.names[g_mapMissionChap - 1], g_mapMissionChapterName);
		}
		g_mapHudLayoutStem[0] = 0;
	}
}

bool MapHudChapterCounts(const char* stem, int* chapter, int* total) {
	int camp = 0; MapHudParse(stem, &camp, chapter);
	*total = MapHudCampaignChapters(camp);
	if (!*total && g_mapMissionDone && !g_mapMissionConflict
		&& !_stricmp(g_mapMissionStem, stem) && g_mapMissionChap > 0) {
		*chapter = g_mapMissionChap; *total = g_mapMissionChapters.count;
	}
	return *chapter > 0 && *total > 0;
}

const wchar_t* MapHudMissionName(const char* stem, bool chapterName) {
	if (!g_mapMissionDone || g_mapMissionConflict || _stricmp(g_mapMissionStem, stem)) return nullptr;
	const wchar_t* name = chapterName ? g_mapMissionChapterName : g_mapMissionTitle;
	return name[0] ? name : nullptr;
}

void MapHudCopyDisplayNames(const char* map, wchar_t* campaign, int campaignCap, wchar_t* chapter, int chapterCap) {
	if (campaign && campaignCap > 0) campaign[0] = 0;
	if (chapter && chapterCap > 0) chapter[0] = 0;
	if (!campaign || campaignCap <= 1 || !chapter || chapterCap <= 1) return;
	char stem[80]{}; MapHudStem(map, stem, 80);
	if (!stem[0]) return;
	int camp = 0, chap = 0; MapHudParse(stem, &camp, &chap);
	const wchar_t* campName = (camp >= 1 && camp <= 14) ? MapHudCampaignName(camp) : nullptr;
	if (!campName) campName = MapHudMissionName(stem, false);
	if (campName) wcsncpy_s(campaign, campaignCap, campName, _TRUNCATE);
	const wchar_t* level = MapHudMissionName(stem, true);
	if (level) wcsncpy_s(chapter, chapterCap, level, _TRUNCATE);
	else if (camp >= 1 && camp <= 14 && chap > 0) {
		char token[80]{};
		snprintf(token, sizeof(token), "#L4D360UI_LevelName_COOP_C%dM%d", camp, chap);
		wchar_t resolved[64]{};
		MapHudResolveMissionText(token, resolved);
		if (resolved[0]) wcsncpy_s(chapter, chapterCap, resolved, _TRUNCATE);
	}
}

void MapHudPaintHud() {
	const bool preview = HudMenuPage(22);
	if (!HudWantsDraw(g_optMapHud, 22)) return;
	if (!g_run.load(std::memory_order_relaxed)) return;
	if (!SkeetoFeaturesOn()) return;
	if (!g_engine || !EngInGame()) return;
	if (!MenuEnsureSurf()) return;
	MapHudEnsureFonts();
	if (!g_mapHudFontId) return;
	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh)) return;

	const int sc = g_mapHudScale;

	char stem[80]{};
	MapHudStem(g_elimLastMap[0] ? g_elimLastMap : nullptr, stem, 80);
	if (!stem[0] && (preview || HudLayoutPeer(g_optMapHud, 22)))
		strncpy(stem, "c1m2_streets", 79);
	if (!stem[0]) return;

	const int layoutMainPx = HudScalePx(g_mapHudLayoutFont, sc);
	int layoutSmBase = HudSmLayoutBase(g_mapHudLayoutFont);
	const int layoutSmPx = HudScalePx(layoutSmBase, sc);
	unsigned long layoutMainFont = HudAcquireLayoutFont(layoutMainPx, mapLayoutFontSlot, 800);
	unsigned long layoutSmFont = HudAcquireLayoutFont(layoutSmPx, mapLayoutFontSmSlot, 650);
	if (!layoutMainFont) return;

	static int measuredMainPx = 0, measuredSmallPx = 0;
	const bool layoutStale = _stricmp(g_mapHudLayoutStem, stem) != 0
		|| g_mapHudLayoutScale != sc
		|| g_mapHudLayoutFontBase != g_mapHudLayoutFont
		|| measuredMainPx != mapLayoutFontSlot.px || measuredSmallPx != mapLayoutFontSmSlot.px;
	if (layoutStale) {
		strncpy(g_mapHudLayoutStem, stem, 79);
		g_mapHudLayoutStem[79] = 0;
		g_mapHudLayoutScale = sc;
		g_mapHudLayoutFontBase = g_mapHudLayoutFont;
		measuredMainPx = mapLayoutFontSlot.px;
		measuredSmallPx = mapLayoutFontSmSlot.px;
		int camp = 0, chap = 0;
		MapHudParse(stem, &camp, &chap);
		int total = 0; MapHudChapterCounts(stem, &chap, &total);
		const wchar_t* campName = (camp >= 1 && camp <= 14) ? MapHudCampaignName(camp) : nullptr;
		if (!campName) campName = MapHudMissionName(stem, false);
		if (campName && chap > 0 && total > 0)
			swprintf_s(g_mapHudLayoutLine1, 80, UiText(UiId::Text_c995d810, L"%s  第%d/%d关"), campName, chap, total);
		else if (campName)
			swprintf_s(g_mapHudLayoutLine1, 80, L"%s", campName);
		else if (chap > 0 && total > 0)
			swprintf_s(g_mapHudLayoutLine1, 80, UiText(UiId::Text_3a60e4ed, L"三方图  第%d/%d关"), chap, total);
		else if (chap > 0)
			swprintf_s(g_mapHudLayoutLine1, 80, UiText(UiId::Text_55c6fb10, L"三方图  第%d关"), chap);
		else
			swprintf_s(g_mapHudLayoutLine1, 80, UiText(UiId::Text_18d473a8, L"三方图"));
		const wchar_t* chapterName = MapHudMissionName(stem, true);
		if (chapterName)
			swprintf_s(g_mapHudLayoutLine2, 80, L"%s", chapterName);
		else if (camp > 0 && chap > 0)
			swprintf_s(g_mapHudLayoutLine2, 80, L"c%dm%d  %S", camp, chap, stem);
		else
			swprintf_s(g_mapHudLayoutLine2, 80, L"%S", stem);
		g_mapHudLayoutW1 = SurfTextWFont(layoutMainFont, g_mapHudLayoutLine1);
		g_mapHudLayoutW2 = layoutSmFont ? SurfTextWFont(layoutSmFont, g_mapHudLayoutLine2) : g_mapHudLayoutW1;
		g_mapHudLayoutH1 = mapLayoutFontSlot.linePx + 2;
		g_mapHudLayoutH2 = (layoutSmFont ? mapLayoutFontSmSlot.linePx : mapLayoutFontSlot.linePx) + 2;
		g_mapHudLayoutInner = g_mapHudLayoutW1;
		if (g_mapHudLayoutW2 > g_mapHudLayoutInner) g_mapHudLayoutInner = g_mapHudLayoutW2;
		if (g_mapHudLayoutInner < 128) g_mapHudLayoutInner = 128;
		const int padX = 14;
		const int padY = 10;
		const int barH = 4;
		g_mapHudLayoutPanelW = padX * 2 + g_mapHudLayoutInner;
		g_mapHudLayoutPanelH = padY * 2 + barH + 6 + g_mapHudLayoutH1 + 4 + g_mapHudLayoutH2 + 2;
		g_mapHudLayoutChapPct = (chap > 0 && total > 0) ? chap * 100 / total : 0;
		g_mapHudLayoutGaugeSegs = (total > 0 && total <= 12) ? total : 8;
	}
	const wchar_t* line1 = g_mapHudLayoutLine1;
	const wchar_t* line2 = g_mapHudLayoutLine2;
	const int w1 = g_mapHudLayoutW1;
	const int w2 = g_mapHudLayoutW2;
	const int h1 = g_mapHudLayoutH1;
	const int h2 = g_mapHudLayoutH2;
	const int inner = g_mapHudLayoutInner;
	const int panelW = HudScalePx(g_mapHudLayoutPanelW, sc);
	const int panelH = HudScalePx(g_mapHudLayoutPanelH, sc);
	const int chapPct = g_mapHudLayoutChapPct;
	const int gaugeSegs = g_mapHudLayoutGaugeSegs;
	const int padX = HudScalePx(14, sc);
	const int padY = HudScalePx(10, sc);
	const int barH = 4;
	int x = 0, y = 0;
	HudFinalizePos(&g_mapHudAbs, &g_mapHudOffX, &g_mapHudOffY, g_mapHudAlign, sw, sh, panelW, panelH, &x, &y);
	const COLORREF accent = RGB(148, 112, 255);
	HudPanelShadow(x, y, panelW, panelH);
	HudGlassBody(x, y, panelW, panelH);
	HudCornerBrackets(x, y, panelW, panelH, 10, accent, preview ? 200 : 120);

	const int tx = x + padX;
	int ty = y + padY;
	int tagW = 0;
	if (g_mapHudFontSmId)
		tagW = SurfTextWFont(g_mapHudFontSmId, L"MAP") + 10;
	const int gaugeW = (tagW > 0 && inner > tagW + 48) ? (inner - tagW - 4) : inner;
	HudSegGauge(tx, ty, gaugeW, barH, chapPct, accent, gaugeSegs);
	if (g_mapHudFontSmId && tagW > 0) {
		HudTagPill(tx + inner - tagW + 4, ty - 1, g_mapHudFontSmId, L"MAP",
			RGB(220, 210, 255), RGB(100, 72, 180));
	}
	ty += barH + 6;
	SurfTextAt(g_mapHudFontId, tx, ty, RGB(236, 228, 255), line1);
	ty += h1 + 2;
	if (g_mapHudFontSmId)
		SurfTextAt(g_mapHudFontSmId, tx, ty, RGB(170, 158, 200), line2);
	if (preview) {
		SurfColor(148, 112, 255, 170);
		SurfOutline(x, y, x + panelW, y + panelH);
	}
}
