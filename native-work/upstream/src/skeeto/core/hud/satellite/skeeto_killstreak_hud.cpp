#include "hud/satellite/skeeto_killstreak_hud.h"
#include "shared/skeeto_animation_clock.h"
#include "hud/satellite/skeeto_killstreak_skin.h"
#include "hud/satellite/skeeto_killstreak_hud_externs.h"
#include "settings/skeeto_settings_registry.h"
#include "bus/skeeto_proxy_bridge.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "platform/skeeto_game_files.h"
#include "bus/skeeto_host.h"
#include "shared/skeeto_runtime.h"
#include "shared/skeeto_ui_text.h"
#include "menu/shell/skeeto_menu_pages.h"
#include <Windows.h>
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>

bool g_optKillStreakHud = false;
static int g_killStreakHudStyle = killstreak_hud::kDefaultStyle;
int g_killStreakWindowSec = 8;
bool g_optKillStreakSound = false;
char g_killStreakSound[128]{};
int g_killStreakHudAlign = 4;
bool g_killStreakHudAbs = false;
int g_killStreakHudOffX = 0;
int g_killStreakHudOffY = 210;
int g_killStreakCount = 0;
DWORD g_killStreakLastKillAt = 0;
DWORD g_killStreakShowBorn = 0;
DWORD g_killStreakShowUntil = 0;
DWORD g_killStreakSoundPlayAt = 0;
char g_killStreakPendingSound[128]{};
unsigned long g_killStreakTitleFont = 0;
unsigned long g_killStreakCountFont = 0;
int g_killStreakHudScale = 100;
int g_killStreakHudFontTitle = 16;
int g_killStreakHudFontCount = 34;
int g_killStreakHudFontTitleTall = 0;
int g_killStreakHudFontCountTall = 0;

static const int kKillStreakWindows[] = { 3, 5, 8, 10, 20, 30, 60, 0 };
static constexpr int kKillStreakWindowCount = sizeof(kKillStreakWindows) / sizeof(kKillStreakWindows[0]);

static void ClampKillStreakWindow() {
	for (int i = 0; i < kKillStreakWindowCount; ++i)
		if (g_killStreakWindowSec == kKillStreakWindows[i]) return;
	g_killStreakWindowSec = 8;
}

void CycleKillStreakWindow() {
	ClampKillStreakWindow();
	for (int i = 0; i < kKillStreakWindowCount; ++i) {
		if (g_killStreakWindowSec != kKillStreakWindows[i]) continue;
		g_killStreakWindowSec = kKillStreakWindows[(i + 1) % kKillStreakWindowCount];
		return;
	}
}

int KillStreakHudStyle() { return g_killStreakHudStyle; }

void CycleKillStreakHudStyle() {
	g_killStreakHudStyle = killstreak_hud::NextStyle(g_killStreakHudStyle);
}

void KillStreakHudResetPos() {
	g_killStreakHudAlign = 4;
	g_killStreakHudOffX = 0;
	g_killStreakHudOffY = 210;
	g_killStreakHudAbs = false;
}

void KillStreakHudClear() {
	g_killStreakCount = 0;
	g_killStreakLastKillAt = 0;
	g_killStreakShowBorn = 0;
	g_killStreakShowUntil = 0;
	g_killStreakSoundPlayAt = 0;
	g_killStreakPendingSound[0] = 0;
}

void KillStreakHudNudgeScreen(int dx, int dy) {
	HudNudgeAbs(&g_killStreakHudAbs, &g_killStreakHudOffX, &g_killStreakHudOffY,
		g_killStreakHudAlign, dx, dy);
}

void KillStreakHudEnsureFonts() {
	const int flags = kFontFlagAntiAlias | kFontFlagDropShadow | kFontFlagOutline;
	HudClampFont(&g_killStreakHudFontTitle);
	HudClampFont(&g_killStreakHudFontCount);
	const int titleWant = HudFontPx(g_killStreakHudFontTitle);
	const int countWant = HudFontPx(g_killStreakHudFontCount);
	if (!g_killStreakTitleFont || g_killStreakHudFontTitleTall != titleWant) {
		static SurfOwnedHudFont titleFont;
		g_killStreakTitleFont = SurfAcquireOwnedHudFont(titleFont, titleWant, 800, flags);
		g_killStreakHudFontTitleTall = titleWant;
	}
	if (!g_killStreakCountFont || g_killStreakHudFontCountTall != countWant) {
		static SurfOwnedHudFont countFont;
		g_killStreakCountFont = SurfAcquireOwnedHudFont(countFont, countWant, 900, flags);
		g_killStreakHudFontCountTall = countWant;
	}
}

static void PaintStreakPlateText(int x, int y, int w, int h, killstreak_hud::Area area,
	unsigned long font, int tall, int weight, SurfOwnedHudFont& fittedFont, COLORREF color, const wchar_t* text) {
	const int left = w * area.left / 100, right = w * area.right / 100;
	const int top = h * area.top / 100, bottom = h * area.bottom / 100;
	const int maxWidth = right - left, maxHeight = bottom - top;
	int textWidth = SurfTextWFont(font, text);
	if (tall > maxHeight || textWidth > maxWidth) {
		int fit = (std::min)(maxHeight, maxWidth * tall / (std::max)(1, textWidth));
		const int flags = kFontFlagAntiAlias | kFontFlagDropShadow | kFontFlagOutline;
		fit = (std::max)(fit, kSurfOwnedFontMinPx);
		font = SurfAcquireOwnedHudFont(fittedFont, fit, weight, flags);
		if (!font) return;
		textWidth = SurfTextWFont(font, text);
		tall = fit;
	}
	SurfTextAt(font, x + (left + right - textWidth) / 2, y + (top + bottom - tall) / 2, color, text);
}

void KillStreakHudPaint() {
	bool preview = HudMenuPage(kMenuPageKillStreakHud);
	const bool peer = HudLayoutPeer(g_optKillStreakHud, kMenuPageKillStreakHud);
	if (!preview && !peer && (!g_optKillStreakHud || !g_killStreakShowUntil)) return;
	if (!g_run.load(std::memory_order_relaxed) || !SkeetoFeaturesOn()) return;
	if (!g_engine || !EngInGame() || EngDrawingLoading()) return;

	const DWORD now = SkeetoAnimationMs();
	if (!preview && g_killStreakSoundPlayAt && GetTickCount() >= g_killStreakSoundPlayAt) {
		g_killStreakSoundPlayAt = 0;
		if (g_optKillStreakSound && g_killStreakPendingSound[0])
			PlayHitSound(g_killStreakPendingSound);
		g_killStreakPendingSound[0] = 0;
	}
	if (!MenuEnsureSurf()) return;
	if (!preview && now >= g_killStreakShowUntil) {
		g_killStreakShowBorn = 0;
		g_killStreakShowUntil = 0;
		if (!peer) return;
		preview = true;
	}
	KillStreakHudEnsureFonts();
	if (!g_killStreakTitleFont || !g_killStreakCountFont) return;

	int alpha = 255;
	if (!preview) {
		const DWORD elapsed = now - g_killStreakShowBorn;
		const DWORD remain = g_killStreakShowUntil - now;
		if (elapsed < 120) alpha = (int)(elapsed * 255 / 120);
		else if (remain < 420) alpha = (int)(remain * 255 / 420);
		if (alpha < 12) return;
		if (alpha > 255) alpha = 255;
	}

	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh)) return;
	const int sc = g_killStreakHudScale;
	const int panelW = HudScalePx(360, sc);
	const int panelH = HudScalePx(76, sc);
	wchar_t countText[24]{};
	swprintf_s(countText, UiText(UiId::Text_3d63bccd, L"%d连杀"), preview ? 5 : g_killStreakCount);
	int x = 0, y = 0;
	const auto skin = killstreak_hud::Resolve(g_killStreakHudStyle);
	if (skin) {
		const int plateH = killstreak_hud::Height(skin, panelW);
		HudFinalizePos(&g_killStreakHudAbs, &g_killStreakHudOffX, &g_killStreakHudOffY,
			g_killStreakHudAlign, sw, sh, panelW, plateH, &x, &y);
		if (killstreak_hud::Draw(skin, x, y, panelW, plateH, alpha)) {
			const bool red = g_killStreakHudStyle == 1;
			const auto& plate = *skin.plate;
			static SurfOwnedHudFont titleFit, subtitleFit, countFit;
			PaintStreakPlateText(x, y, panelW, plateH, plate.title, g_killStreakTitleFont,
				g_killStreakHudFontTitleTall, 800, titleFit, red ? RGB(255, 238, 226) : RGB(224, 196, 255),
				red ? L"KILL STREAK" : L"SPECIAL INFECTED");
			if (red) {
				PaintStreakPlateText(x, y, panelW, plateH, plate.subtitle, g_killStreakTitleFont,
					g_killStreakHudFontTitleTall, 800, subtitleFit, RGB(232, 165, 153), L"SPECIAL INFECTED");
			}
			PaintStreakPlateText(x, y, panelW, plateH, plate.count, g_killStreakCountFont,
				g_killStreakHudFontCountTall, 900, countFit, red ? RGB(255, 189, 165) : RGB(241, 214, 255), countText);
			return;
		}
	}
	HudFinalizePos(&g_killStreakHudAbs, &g_killStreakHudOffX, &g_killStreakHudOffY,
		g_killStreakHudAlign, sw, sh, panelW, panelH, &x, &y);

	// Compact industrial banner: dark cut-frame, red energy spine, central claw badge.
	HudPanelShadow(x, y, panelW, panelH);
	const int inset = HudScalePx(8, sc);
	SurfColor(7, 8, 12, alpha * 190 / 255);
	SurfFill(x + inset, y, x + panelW - inset, y + panelH);
	SurfColor(20, 7, 8, alpha * 150 / 255);
	SurfFill(x + HudScalePx(184, sc), y + HudScalePx(5, sc), x + panelW - inset, y + panelH - HudScalePx(5, sc));
	SurfColor(255, 255, 255, alpha * 18 / 255);
	SurfFill(x + HudScalePx(12, sc), y + HudScalePx(2, sc), x + panelW - HudScalePx(12, sc), y + HudScalePx(3, sc));
	SurfColor(230, 48, 36, alpha * 230 / 255);
	SurfFill(x + inset, y, x + HudScalePx(126, sc), y + HudScalePx(2, sc));
	SurfFill(x + HudScalePx(234, sc), y + panelH - HudScalePx(2, sc), x + panelW - inset, y + panelH);
	HudCornerBrackets(x + inset, y, panelW - inset * 2, panelH, HudScalePx(11, sc), RGB(220, 58, 42), alpha * 165 / 255);

	// Badge: double diamond and three claw slashes, drawn with a fixed number of lines.
	const int bx = x + HudScalePx(62, sc), by = y + panelH / 2;
	for (int d = 0; d < 2; ++d) {
		const int r = HudScalePx(25 - d * 5, sc);
		SurfColor(d ? 255 : 128, d ? 74 : 34, d ? 52 : 30, alpha * (d ? 220 : 150) / 255);
		SurfLine(bx, by - r, bx + r, by);
		SurfLine(bx + r, by, bx, by + r);
		SurfLine(bx, by + r, bx - r, by);
		SurfLine(bx - r, by, bx, by - r);
	}
	SurfColor(255, 94, 58, alpha * 235 / 255);
	for (int i = -1; i <= 1; ++i) {
		const int clawOff = HudScalePx(7, sc);
		SurfLine(bx - HudScalePx(9, sc) + i * clawOff, by + HudScalePx(12, sc),
			bx + HudScalePx(5, sc) + i * clawOff, by - HudScalePx(13, sc));
	}

	SurfTextAt(g_killStreakTitleFont, x + HudScalePx(98, sc), y + HudScalePx(12, sc), RGB(255, 238, 226), L"KILL STREAK");
	SurfTextAt(g_killStreakTitleFont, x + HudScalePx(98, sc), y + HudScalePx(40, sc), RGB(190, 100, 88), L"SPECIAL INFECTED");

	const int countW = SurfTextWFont(g_killStreakCountFont, countText);
	SurfTextAt(g_killStreakCountFont, x + panelW - HudScalePx(24, sc) - countW, y + HudScalePx(18, sc),
		RGB(255, 82, 52), countText);

	if (preview) {
		SurfColor(232, 64, 45, 145);
		SurfOutline(x + inset, y, x + panelW - inset, y + panelH);
	}
}

bool KillStreakIsSpecialName(const char* name) {
	if (!name || !name[0]) return false;
	static const char* const kNames[] = {
		"Smoker", "Boomer", "Hunter", "Spitter", "Jockey", "Charger", "Tank", "Witch", nullptr
	};
	for (int i = 0; kNames[i]; ++i) {
		if (!_stricmp(name, kNames[i])) return true;
	}
	return false;
}

void KillStreakHudOnSpecialDeath(const char* victimName) {
	if (!g_optKillStreakHud || !KillStreakIsSpecialName(victimName)) return;
	const DWORD now = GetTickCount();
	const DWORD gap = g_killStreakLastKillAt ? (now - g_killStreakLastKillAt) : 0xFFFFFFFFu;
	const bool inWindow = g_killStreakWindowSec == 0
		|| (g_killStreakLastKillAt && gap < (DWORD)g_killStreakWindowSec * 1000u);
	if (g_killStreakLastKillAt && inWindow)
		++g_killStreakCount;
	else
		g_killStreakCount = 1;
	g_killStreakLastKillAt = now;
	if (g_killStreakCount >= 3) {
		g_killStreakShowBorn = SkeetoAnimationMs();
		g_killStreakShowUntil = g_killStreakShowBorn + 2000u;
		if (g_optKillStreakSound && g_killStreakSound[0]) {
			strncpy(g_killStreakPendingSound, g_killStreakSound, sizeof(g_killStreakPendingSound) - 1);
			g_killStreakPendingSound[sizeof(g_killStreakPendingSound) - 1] = 0;
			g_killStreakSoundPlayAt = now + 1000u;
		}
	}
}


void KillStreakHudInvalidateFont() {
	g_killStreakTitleFont = 0;
	g_killStreakCountFont = 0;
}

static constexpr int kKillStreakSoundMax = 64;
static char g_killStreakSoundList[kKillStreakSoundMax][128]{};
static int g_killStreakSoundCount = 0;

static void KillStreakSoundAddFile(const char* filename, void*) {
	if (!filename || !filename[0] || g_killStreakSoundCount >= kKillStreakSoundMax) return;
	const char* base = filename;
	for (const char* p = filename; *p; ++p)
		if (*p == '/' || *p == '\\') base = p + 1;
	const size_t n = strlen(base);
	if (n < 5 || n > 100 || _stricmp(base + n - 4, ".mp3") != 0) return;
	if (strpbrk(base, "\";\r\n")) return;
	char path[128]{};
	snprintf(path, sizeof(path), "skeeto/streak/%s", base);
	for (int i = 0; i < g_killStreakSoundCount; ++i)
		if (!_stricmp(g_killStreakSoundList[i], path)) return;
	strncpy(g_killStreakSoundList[g_killStreakSoundCount], path, 127);
	g_killStreakSoundList[g_killStreakSoundCount][127] = 0;
	++g_killStreakSoundCount;
}

static void KillStreakSoundRefreshList() {
	g_killStreakSoundCount = 0;
	char root[MAX_PATH]{};
	SkeetoGameRoot(root, sizeof(root));
	if (root[0]) {
		char pat[MAX_PATH]{};
		snprintf(pat, sizeof(pat), "%s\\left4dead2\\sound\\skeeto\\streak\\*.mp3", root);
		WIN32_FIND_DATAA fd{};
		HANDLE h = FindFirstFileA(pat, &fd);
		if (h != INVALID_HANDLE_VALUE) {
			do {
				if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
					KillStreakSoundAddFile(fd.cFileName, nullptr);
			} while (FindNextFileA(h, &fd));
			FindClose(h);
		}
	}
	DlcForEachGameGlob("sound/skeeto/streak/*.mp3", &KillStreakSoundAddFile, nullptr);
	Log("killstreak sound list n=%d", g_killStreakSoundCount);
}

static int KillStreakSoundIndexOf(const char* path) {
	if (!path || !path[0]) return -1;
	for (int i = 0; i < g_killStreakSoundCount; ++i)
		if (!_stricmp(g_killStreakSoundList[i], path)) return i;
	return -1;
}

bool KillStreakSoundPick(bool advance) {
	KillStreakSoundRefreshList();
	if (g_killStreakSoundCount <= 0) {
		g_killStreakSound[0] = 0;
		return false;
	}
	int idx = KillStreakSoundIndexOf(g_killStreakSound);
	if (idx < 0) idx = 0;
	else if (advance) idx = (idx + 1) % g_killStreakSoundCount;
	strncpy(g_killStreakSound, g_killStreakSoundList[idx], sizeof(g_killStreakSound) - 1);
	g_killStreakSound[sizeof(g_killStreakSound) - 1] = 0;
	return true;
}

const char* KillStreakSoundDisplayName() {
	const char* p = strrchr(g_killStreakSound, '/');
	return (p && p[1]) ? p + 1 : g_killStreakSound;
}

void KillStreakSettingsResetDefaults() {
	g_optKillStreakHud = false;
	g_killStreakWindowSec = 8;
	g_killStreakHudStyle = killstreak_hud::kDefaultStyle;
	g_optKillStreakSound = false;
	g_killStreakSound[0] = 0;
	KillStreakHudResetPos();
	KillStreakHudClear();
}

static void KillStreakSettingsSave(FILE* f) {
	if (!f) return;
	fprintf(f,
		"killstreakhud=%d\n"
		"killstreakhud_window=%d\n"
		"killstreakhud_style=%d\n"
		"killstreakhud_sound=%d\n"
		"killstreakhud_sound_file=%s\n"
		"killstreakhud_abs=%d\n"
		"killstreakhud_align=%d\n"
		"killstreakhud_offset_x=%d\n"
		"killstreakhud_offset_y=%d\n",
		g_optKillStreakHud ? 1 : 0,
		g_killStreakWindowSec,
		g_killStreakHudStyle,
		g_optKillStreakSound ? 1 : 0,
		g_killStreakSound,
		g_killStreakHudAbs ? 1 : 0,
		g_killStreakHudAlign,
		g_killStreakHudOffX,
		g_killStreakHudOffY);
	fprintf(f,
		"killstreakhud_scale=%d\n"
		"killstreakhud_font_title=%d\n"
		"killstreakhud_font_count=%d\n",
		g_killStreakHudScale, g_killStreakHudFontTitle, g_killStreakHudFontCount);
}
static void KillStreakSettingsLoad(const char* key, const char* value) {
	if (!key || !value) return;
	int v = 0;
	if (!_stricmp(key, "killstreakhud") && sscanf(value, "%d", &v) == 1)
		g_optKillStreakHud = v != 0;
	else if (!_stricmp(key, "killstreakhud_window") && sscanf(value, "%d", &v) == 1)
		g_killStreakWindowSec = v;
	else if (!_stricmp(key, "killstreakhud_style") && sscanf(value, "%d", &v) == 1)
		g_killStreakHudStyle = killstreak_hud::NormalizeStyle(v);
	else if (!_stricmp(key, "killstreakhud_sound") && sscanf(value, "%d", &v) == 1)
		g_optKillStreakSound = v != 0;
	else if (!_stricmp(key, "killstreakhud_sound_file")) {
		sscanf(value, "%127[^\r\n]", g_killStreakSound);
	} else if (!_stricmp(key, "killstreakhud_abs") && sscanf(value, "%d", &v) == 1)
		g_killStreakHudAbs = v != 0;
	else if (!_stricmp(key, "killstreakhud_align") && sscanf(value, "%d", &v) == 1)
		g_killStreakHudAlign = v;
	else if (!_stricmp(key, "killstreakhud_offset_x") && sscanf(value, "%d", &v) == 1)
		g_killStreakHudOffX = v;
	else if (!_stricmp(key, "killstreakhud_offset_y") && sscanf(value, "%d", &v) == 1)
		g_killStreakHudOffY = v;
	else if (!_stricmp(key, "killstreakhud_scale") && sscanf(value, "%d", &v) == 1)
		g_killStreakHudScale = v;
	else if (!_stricmp(key, "killstreakhud_font_title") && sscanf(value, "%d", &v) == 1)
		g_killStreakHudFontTitle = v;
	else if (!_stricmp(key, "killstreakhud_font_count") && sscanf(value, "%d", &v) == 1)
		g_killStreakHudFontCount = v;
}
struct KillStreakSettingsReg {
	KillStreakSettingsReg() {
		SkeetoSettingsRegister({ "killstreak_hud", &KillStreakSettingsSave, &KillStreakSettingsLoad });
	}
};
static KillStreakSettingsReg g_killStreakSettingsReg;
