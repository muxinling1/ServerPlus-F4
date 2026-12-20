#include "hud/satellite/skeeto_clock_hud.h"
#include "hud/satellite/skeeto_instrument_skin.h"
#include "hud/satellite/skeeto_clock_hud_externs.h"
#include "settings/skeeto_settings_registry.h"
#include "bus/skeeto_proxy_bridge.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "bus/skeeto_host.h"
#include "shared/skeeto_runtime.h"
#include "shared/skeeto_ui_text.h"
#include "menu/shell/skeeto_menu_pages.h"
#include "menu/shell/skeeto_menu_page.h"
#include "menu/pages/skeeto_clock_hud_menu.h"
#include <Windows.h>
#include <atomic>
#include <cstdio>
#include <cstring>

static SurfOwnedHudFont clockLayoutTimeFontSlot;
static SurfOwnedHudFont clockLayoutDateFontSlot;

bool g_optClock = false;
int g_clockAlign = 1;    // legacy; ignored once g_clockAbs
bool g_clockAbs = false;
int g_clockOffX = 16;
int g_clockOffY = 16;
int g_clockFont = 26;    // time px; date is derived
int g_clockScale = 100;
bool g_clockTexture = false;
int g_clockLayoutFont = 26;
static bool g_clockHudSawLayoutFont = false;

void ClockSettingsLoadBegin() {
	g_clockHudSawLayoutFont = false;
}

void ClockSettingsLoadEnd() {
	if (!g_clockHudSawLayoutFont) g_clockLayoutFont = g_clockFont;
	HudClampFont(&g_clockLayoutFont);
}

static unsigned long g_clockTimeFont = 0;
static int g_clockTimeFontTall = 0;
static unsigned long g_clockDateFont = 0;
static int g_clockDateFontTall = 0;

void ClampClockHud() {
	if (g_clockAlign < 0) g_clockAlign = 0;
	if (g_clockAlign > 3) g_clockAlign = 3;
	ClampHudAbsCoord(g_clockAbs, &g_clockOffX, &g_clockOffY, 0, 600);
	if (g_clockFont < kHudFontMin) g_clockFont = kHudFontMin;
	if (g_clockFont > kHudFontMax) g_clockFont = kHudFontMax;
}

void ClockInvalidateFont() {
	g_clockTimeFont = 0;
	g_clockTimeFontTall = 0;
	g_clockDateFont = 0;
	g_clockDateFontTall = 0;
}


void ClockResetPos() {
	g_clockAlign = 1;
	g_clockOffX = 16;
	g_clockOffY = 16;
	g_clockAbs = false;
}

int ClockDateLayoutTall(int layoutTimeFont) {
	int d = layoutTimeFont * 3 / 4;
	if (d < 18) d = 18;
	if (layoutTimeFont > 20 && d > layoutTimeFont - 2) d = layoutTimeFont - 2;
	return d;
}

void ClockNudgeScreen(int dx, int dy) {
	HudNudgeAbs(&g_clockAbs, &g_clockOffX, &g_clockOffY, g_clockAlign, dx, dy);
}

int ClockDateTall() {
	int d = g_clockFont * 3 / 4;
	if (d < 18) d = 18;
	if (g_clockFont > 20 && d > g_clockFont - 2) d = g_clockFont - 2;
	return d;
}

void SurfEnsureClockFonts() {
	ClampClockHud();
	const int timeTall = HudFontPx(g_clockFont);
	const int dateTall = HudFontPx(ClockDateTall());
	if (g_clockTimeFont && g_clockTimeFontTall == timeTall
		&& g_clockDateFont && g_clockDateFontTall == dateTall)
		return;
	const int timeFlags = kFontFlagAntiAlias | kFontFlagDropShadow | kFontFlagOutline;
	const int dateFlags = kFontFlagAntiAlias | kFontFlagDropShadow;
	static SurfOwnedHudFont timeFont;
	unsigned long tf = SurfAcquireOwnedHudFont(timeFont, timeTall, 800, timeFlags);
	static SurfOwnedHudFont dateFont;
	unsigned long df = SurfAcquireOwnedHudFont(dateFont, dateTall, 600, dateFlags);
	if (!tf || !df) return;
	g_clockTimeFont = tf;
	g_clockTimeFontTall = timeTall;
	g_clockDateFont = df;
	g_clockDateFontTall = dateTall;
}

void ClockPaintHud() {
	const bool preview = HudMenuPage(kMenuPageWorldClock);
	if (!HudWantsDraw(g_optClock, kMenuPageWorldClock)) return;
	if (!g_run.load(std::memory_order_relaxed)) return;
	if (!SkeetoFeaturesOn()) return;
	if (!g_engine || !EngInGame()) return;
	if (!MenuEnsureSurf()) return;
	SurfEnsureClockFonts();
	SurfEnsureHudSubFont();
	if (!g_clockTimeFont || !g_clockDateFont) return;

	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh)) return;

	const int sc = g_clockScale;
	SYSTEMTIME st{};
	GetLocalTime(&st);
	static constexpr UiTextList<7> kWeek = {{
		{UiId::Text_7f01ae09, L"日"},
		{UiId::Text_0eeab7b8, L"一"},
		{UiId::Text_a1db2cda, L"二"},
		{UiId::Text_df280cf1, L"三"},
		{UiId::Text_256be3fe, L"四"},
		{UiId::Text_23c0b483, L"五"},
		{UiId::Text_bacffcf1, L"六"}
	}};
	const wchar_t* week = kWeek[st.wDayOfWeek <= 6 ? st.wDayOfWeek : 0];

	wchar_t timeBuf[16]{};
	swprintf_s(timeBuf, 16, L"%02u:%02u:%02u", st.wHour, st.wMinute, st.wSecond);
	wchar_t dateBuf[40]{};
	swprintf_s(dateBuf, 40, UiText(UiId::Text_f0e98150, L"%u月%u日  周%s"), st.wMonth, st.wDay, week);

	const int timeW = SurfTextWFont(g_clockTimeFont, timeBuf);
	const int dateW = SurfTextWFont(g_clockDateFont, dateBuf);

	if (g_clockTexture) {
		using namespace instrument;
		const int reserved = SurfTextWFont(g_clockTimeFont, L"88:88:88");
		Size size = Fit({HudScalePx(214, sc), HudScalePx(76, sc)}, ClockDigits,
			timeW > reserved ? timeW : reserved, g_clockTimeFontTall);
		size = Fit(size, ClockDate, dateW, g_clockDateFontTall);
		int x = 0, y = 0;
		if (DrawPlate(Clock, &g_clockAbs, &g_clockOffX, &g_clockOffY, g_clockAlign, sw, sh, size, &x, &y)) {
			DrawCenter(x, y, size, ClockDigits, g_clockTimeFont, timeW, g_clockTimeFontTall,
				RGB(236, 252, 255), timeBuf);
			DrawCenter(x, y, size, ClockDate, g_clockDateFont, dateW, g_clockDateFontTall,
				RGB(164, 216, 228), dateBuf);
			const int bx = x + Px(size.w, 13), by = y + Px(size.h, 87);
			const int width = Px(size.w, 76);
			const int fill = width * st.wSecond / 59;
			SurfColor(64, 214, 232, 200);
			if (fill > 0) SurfFill(bx, by, bx + fill, by + 2);
			SurfColor(255, 255, 255, 28);
			SurfFill(bx + fill, by, bx + width, by + 2);
			return;
		}
	}

	const int layoutTimePx = HudScalePx(g_clockLayoutFont, sc);
	const int layoutDatePx = HudScalePx(ClockDateLayoutTall(g_clockLayoutFont), sc);
	unsigned long layoutTimeFont = HudAcquireLayoutFont(layoutTimePx, clockLayoutTimeFontSlot, 800);
	unsigned long layoutDateFont = HudAcquireLayoutFont(layoutDatePx, clockLayoutDateFontSlot, 600);
	if (!layoutTimeFont || !layoutDateFont) return;

	const int layoutTimeW = SurfTextWFont(layoutTimeFont, timeBuf);
	const int layoutDateW = SurfTextWFont(layoutDateFont, dateBuf);
	const int timeH = layoutTimePx + 2;
	const int dateH = layoutDatePx + 2;
	const int padX = HudScalePx(14, sc);
	const int padY = HudScalePx(10, sc);
	int inner = layoutTimeW;
	if (layoutDateW > inner) inner = layoutDateW;
	if (inner < HudScalePx(104, sc)) inner = HudScalePx(104, sc);
	const int panelW = padX * 2 + inner;
	const int panelH = padY * 2 + timeH + HudScalePx(8, sc) + dateH + HudScalePx(6, sc);

	int x = 0, y = 0;
	HudFinalizePos(&g_clockAbs, &g_clockOffX, &g_clockOffY, g_clockAlign, sw, sh, panelW, panelH, &x, &y);

	const COLORREF accent = RGB(64, 214, 232);
	HudPanelShadow(x, y, panelW, panelH);
	HudGlassBody(x, y, panelW, panelH);
	HudCornerBrackets(x, y, panelW, panelH, HudScalePx(12, sc), accent, preview ? 210 : 130);
	if (g_hudSubFont)
		SurfTextAt(g_hudSubFont, x + padX, y + padY, RGB(120, 190, 204), L"LOCAL");

	const int tx = x + padX;
	int ty = y + padY + (g_hudSubFont ? 14 : 0);
	const int timeX = x + panelW - padX - timeW;
	SurfTextAt(g_clockTimeFont, timeX, ty, RGB(236, 252, 255), timeBuf);
	ty += timeH + 2;
	SurfColor(64, 214, 232, 80);
	SurfFill(tx, ty, x + panelW - padX, ty + 1);
	ty += 4;
	const int dateX = x + panelW - padX - dateW;
	SurfTextAt(g_clockDateFont, dateX, ty, RGB(164, 216, 228), dateBuf);
	ty += dateH + 2;
	const int tickW = x + panelW - padX - tx;
	const int secFill = tickW * (int)st.wSecond / 59;
	if (secFill > 0) {
		SurfColor(64, 214, 232, 200);
		SurfFill(tx, ty, tx + secFill, ty + 2);
	}
	SurfColor(255, 255, 255, 28);
	SurfFill(tx + secFill, ty, tx + tickW, ty + 2);
	if (preview) {
		SurfColor(80, 230, 255, 180);
		SurfOutline(x, y, x + panelW, y + panelH);
	}
}

static void ClockSettingsSave(FILE* f) {
	if (!f) return;
	fprintf(f,
		"clock=%d\n"
		"clock_align=%d\n"
		"clock_abs=%d\n"
		"clock_offset_x=%d\n"
		"clock_offset_y=%d\n"
		"clock_font=%d\n"
		"clock_scale=%d\n"
		"clock_layout_font=%d\nclock_texture=%d\n",
		g_optClock ? 1 : 0, g_clockAlign, g_clockAbs ? 1 : 0,
		g_clockOffX, g_clockOffY, g_clockFont, g_clockScale, g_clockLayoutFont, g_clockTexture ? 1 : 0);
}
static void ClockSettingsLoad(const char* key, const char* value) {
	if (!key || !value) return;
	int v = 0;
	if (!_stricmp(key, "clock") && sscanf(value, "%d", &v) == 1)
		g_optClock = v != 0;
	else if (!_stricmp(key, "clock_texture") && sscanf(value, "%d", &v) == 1)
		g_clockTexture = v != 0;
	else if (!_stricmp(key, "clock_align") && sscanf(value, "%d", &v) == 1)
		g_clockAlign = v;
	else if (!_stricmp(key, "clock_abs") && sscanf(value, "%d", &v) == 1)
		g_clockAbs = v != 0;
	else if (!_stricmp(key, "clock_offset_x") && sscanf(value, "%d", &v) == 1)
		g_clockOffX = v;
	else if (!_stricmp(key, "clock_offset_y") && sscanf(value, "%d", &v) == 1)
		g_clockOffY = v;
	else if (!_stricmp(key, "clock_font") && sscanf(value, "%d", &v) == 1)
		g_clockFont = v;
	else if (!_stricmp(key, "clock_scale") && sscanf(value, "%d", &v) == 1)
		g_clockScale = v;
	else if (!_stricmp(key, "clock_layout_font") && sscanf(value, "%d", &v) == 1) {
		g_clockLayoutFont = v;
		g_clockHudSawLayoutFont = true;
	}
}
void ClockSettingsResetDefaults() {
	g_optClock = false;
	g_clockTexture = false;
	g_clockAlign = 1;
	g_clockAbs = false;
	g_clockOffX = 16;
	g_clockOffY = 16;
	g_clockFont = 26;
}

struct ClockSettingsReg {
	ClockSettingsReg() {
		SkeetoSettingsRegister({ "clock_hud", &ClockSettingsSave, &ClockSettingsLoad, &ClockSettingsResetDefaults });
	}
};
static ClockSettingsReg g_clockSettingsReg;

int ClockHudMenuPageCount() {
	return MenuPageCountForItems(SinglePageMenuItemCount(kClockHudMenuItems));
}

static void ClockHudMenuAdjustFont(int delta) {
	g_clockFont += delta;
	ClampClockHud();
	ClockInvalidateFont();
	SaveSettings();
	Log("menu: clockFont=%d", g_clockFont);
	EngClientCmd("play buttons/button14");
}

bool ClockHudMenuKey(int digit) {
	if (g_menuPage != kMenuPageWorldClock) return false;
	if (digit == 0) {
		g_menuPage = 11;
		EngClientCmd("play buttons/button11");
		return true;
	}
	const ClockHudMenuItem* item = SinglePageMenuItemAt(kClockHudMenuItems, g_menuSub, digit);
	if (!item) return false;
	switch (item->action) {
	case ClockHudMenuAction::Toggle:
		g_optClock = !g_optClock;
		break;
	case ClockHudMenuAction::AdjustScale:
		g_clockScale = MenuHudScaleCycle(g_clockScale, kHudScaleMin, kHudScaleMax, kHudScaleStep);
		g_clockScale = HudClampScale(g_clockScale);
		break;
	case ClockHudMenuAction::ToggleTexture:
		g_clockTexture = !g_clockTexture;
		break;
	case ClockHudMenuAction::ResetPosition:
		ClockResetPos();
		break;
	default:
		return false;
	}
	ClampClockHud();
	SaveSettings();
	Log("menu: clock=%d align=%d ox=%d oy=%d font=%d",
		g_optClock ? 1 : 0, g_clockAlign, g_clockOffX, g_clockOffY, g_clockFont);
	EngClientCmd("play buttons/button14");
	return true;
}

bool ClockHudMenuAdjust(int dir) {
	if (g_menuPage != kMenuPageWorldClock) return false;
	if (MenuFontAdjustHeld()) ClockHudMenuAdjustFont(dir * kHudFontStep);
	else {
		g_clockScale = ClampAdd(g_clockScale, dir * kHudScaleStep, kHudScaleMin, kHudScaleMax);
		g_clockScale = HudClampScale(g_clockScale);
		SaveSettings();
	}
	return true;
}
