#include "hud/world/skeeto_route_progress_hud.h"
#include "hud/world/skeeto_route_progress_hud_externs.h"
#include "settings/skeeto_settings_registry.h"
#include "bus/skeeto_proxy_bridge.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "bus/skeeto_host.h"
#include "shared/skeeto_ui_text.h"
#include "menu/shell/skeeto_menu_pages.h"
#include "navigation/skeeto_navigation.h"
#include <Windows.h>
#include <atomic>
#include <cstdio>
#include <cstring>

void RouteProgressHudPaint() {
	const bool preview = HudMenuPage(kMenuPageRouteProgressHud)
		|| HudLayoutPeer(g_optRouteProgressHud, kMenuPageRouteProgressHud);
	const int threshold = preview ? 50 : g_routeProgressMode == 1
		? skeeto_nav::ProgressPercent() : skeeto_nav::ProgressNotice();
	if (threshold < 0 || (!preview && g_routeProgressMode == 0 && threshold == 0) || !MenuEnsureSurf()) return;
	const int tall = HudFontPx(24);
	static SurfOwnedHudFont progressFont;
	const unsigned long font = SurfAcquireOwnedHudFont(progressFont, tall, 700, kFontFlagAntiAlias | kFontFlagDropShadow);
	if (!font) return;
	// Cached percentage label, remeasured only on value/font/language changes.
	static wchar_t text[96]{}; static int previous = 0, previousTall = 0, previousEpoch = 0, textWidth = 0;
	static unsigned long previousFont = 0; static bool previousEnglish = false;
	const bool serverFlow = !preview && skeeto_nav::ProgressAuthoritative();
	static bool previousServerFlow = false;
	const bool english = g_uiEnglish.load(std::memory_order_relaxed);
	if (threshold != previous || font != previousFont || tall != previousTall
		|| serverFlow != previousServerFlow || english != previousEnglish || previousEpoch != progressFont.epoch) {
		previousEpoch = progressFont.epoch;
		previous = threshold; previousFont = font; previousTall = tall; previousEnglish = english;
		previousServerFlow = serverFlow;
		swprintf_s(text, serverFlow ? UiText(UiId::ProgressServerToast, L"章节完成度 %d%%")
			: UiText(UiId::ProgressToast, L"章节路程约 %d%%"), threshold);
		textWidth = SurfTextWFont(font, text);
	}
	int sw = 0, sh = 0; if (!SurfGetScreenSize(&sw, &sh)) return;
	const int pad = HudScalePx(14, 100);
	const int trackH = HudScalePx(4, 100);
	const int width = textWidth + pad * 2;
	const int height = progressFont.linePx + pad + trackH + HudScalePx(8, 100);
	int x = 0, y = 0;
	HudFinalizePos(&g_routeProgressAbs, &g_routeProgressX, &g_routeProgressY, 4,
		sw, sh, width, height, &x, &y);
	const COLORREF accent = RGB(104, 214, 176);
	HudPanelShadow(x, y, width, height);
	HudGlassBody(x, y, width, height);
	HudTopAccent(x, y, width, accent, 2);
	HudCornerBrackets(x, y, width, height, HudScalePx(8, 100), accent, 160);
	SurfTextAt(font, x + pad, y + HudScalePx(8, 100), RGB(236, 246, 242), text);
	const int trackX = x + pad;
	const int trackY = y + height - pad / 2 - trackH;
	const int trackW = width - pad * 2;
	SurfColor(255, 255, 255, 28);
	SurfFill(trackX, trackY, trackX + trackW, trackY + trackH);
	int filled = trackW * (threshold < 0 ? 0 : threshold > 100 ? 100 : threshold) / 100;
	if (filled < 2 && threshold > 0) filled = 2;
	SurfColor(104, 214, 176, 230);
	SurfFill(trackX, trackY, trackX + filled, trackY + trackH);
}


bool g_routeProgressSound = true;

void RouteProgressSettingsResetDefaults() {
	g_routeProgressSound = true;
	g_optRouteProgressHud = false;
	g_routeProgressMode = 0;
	g_routeProgressAbs = false;
	g_routeProgressX = 0;
	g_routeProgressY = 120;
}

static void RouteProgressSettingsSave(FILE* f) {
	if (!f) return;
	fprintf(f, "route_progress_hud=%d\nroute_progress_abs=%d\nroute_progress_x=%d\nroute_progress_y=%d\n",
		g_optRouteProgressHud ? 1 : 0, g_routeProgressAbs ? 1 : 0, g_routeProgressX, g_routeProgressY);
	fprintf(f, "route_progress_mode=%d\n", g_routeProgressMode);
	fprintf(f, "route_progress_sound=%d\n", g_routeProgressSound ? 1 : 0);
}
static void RouteProgressSettingsLoad(const char* key, const char* value) {
	if (!key || !value) return;
	int v = 0;
	if (!_stricmp(key, "route_progress_sound") && sscanf(value, "%d", &v) == 1)
		g_routeProgressSound = v != 0;
	else if (!_stricmp(key, "route_progress_hud") && sscanf(value, "%d", &v) == 1)
		g_optRouteProgressHud = v != 0;
	else if (!_stricmp(key, "route_progress_mode") && sscanf(value, "%d", &v) == 1)
		g_routeProgressMode = v == 1 ? 1 : 0;
	else if (!_stricmp(key, "route_progress_abs") && sscanf(value, "%d", &v) == 1)
		g_routeProgressAbs = v != 0;
	else if (!_stricmp(key, "route_progress_x") && sscanf(value, "%d", &v) == 1)
		g_routeProgressX = v;
	else if (!_stricmp(key, "route_progress_y") && sscanf(value, "%d", &v) == 1)
		g_routeProgressY = v;
}
struct RouteProgressSettingsReg {
	RouteProgressSettingsReg() {
		SkeetoSettingsRegister({ "route_progress_hud", &RouteProgressSettingsSave, &RouteProgressSettingsLoad, &RouteProgressSettingsResetDefaults });
	}
};
static RouteProgressSettingsReg g_routeProgressSettingsReg;
