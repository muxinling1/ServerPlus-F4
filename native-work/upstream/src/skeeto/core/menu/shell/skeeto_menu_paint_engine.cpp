#include "menu/shell/skeeto_menu_paint_engine.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <cstring>

#include "menu/shell/skeeto_menu_pages.h"
#include "menu/shell/skeeto_menu_layout.h"
#include "menu/shell/skeeto_menu_shell_externs.h"
#include "menu/shell/skeeto_menu_discovery_runtime.h"
#include "bus/skeeto_proxy_bridge.h"
#include "shared/skeeto_ui_text.h"
#include "platform/skeeto_background.h"
#include "platform/skeeto_background_externs.h"
#include "ui_main/skeeto_mainui_shell_state.h"
#include "shared/skeeto_acid_externs.h"
#include "clientux/listen/skeeto_listen_local.h"
#include "hud/satellite/skeeto_killstreak_hud.h"
#include "hud/satellite/skeeto_killstreak_hud_externs.h"
#include "hud/satellite/skeeto_voice_hud_externs.h"
#include "hud/world/skeeto_tank_notice_hud.h"
#include "hud/world/skeeto_director_phase_hud_externs.h"
#include "view/skeeto_freecam.h"

int MenuPageSubCount(int page);
void MenuSubSync();
void MenuUpdateScale();
void MenuPaintCrashMark();
int UiBgA();

#include "menu/shell/skeeto_menu_discovery_host.h"
#include "menu/pages/skeeto_combat_visual_menu.h"
#include "menu/shell/skeeto_menu_shell_pages.h"
#include "menu/pages/skeeto_xhair_menu.h"
#include "menu/pages/skeeto_cf_xhair_menu.h"
#include "menu/pages/skeeto_feedback_picker.h"
#include "menu/pages/skeeto_cf_feedback_menu.h"
#include "menu/pages/skeeto_custom_hud_hub_menu.h"
#include "menu/pages/skeeto_fastload_menu.h"
#include "menu/pages/skeeto_navigation_menu.h"
#include "settings/skeeto_nativeui_settings.h"
#include "nativeui/skeeto_nativeui_game_menu.h"
#include "ui_main/skeeto_ui_main_menu.h"
#include "ui_esc/skeeto_ui_esc_menu.h"
#include "menu/pages/skeeto_supply_radar_menu.h"
#include "menu/pages/skeeto_background_menu.h"
#include "menu/pages/skeeto_help_debug_menu.h"
#include "menu/pages/skeeto_skeeto_script_menu.h"
#include "menu/pages/skeeto_sound_volume_menu.h"
#include "menu/pages/skeeto_career_archive_menu.h"
#include "menu/pages/skeeto_cfg_override_menu.h"
#include "menu/pages/skeeto_last_music_menu.h"
#include "menu/pages/skeeto_safe_music_menu.h"
#include "menu/pages/skeeto_client_convenience_menu.h"
#include "menu/pages/skeeto_local_listen_menu.h"
#include "menu/pages/skeeto_crash_guard_menu.h"
#include "menu/pages/skeeto_interact_scan_menu.h"
#include "menu/pages/skeeto_supply_scan_menu.h"
#include "menu/pages/skeeto_audio_client_menu.h"
#include "menu/pages/skeeto_visual_client_menu.h"
#include "menu/pages/skeeto_stock_hud_menu.h"
#include "menu/pages/skeeto_platform_menu.h"
#include "menu/pages/skeeto_client_feature_menu.h"
#include "menu/pages/skeeto_si_warning_hud_menu.h"
#include "menu/pages/skeeto_world_names_menu.h"
#include "menu/pages/skeeto_survivor_glow_menu.h"
#include "shared/skeeto_survivor_glow_palette.h"
#include "menu/pages/skeeto_tab_board_menu.h"
#include "menu/pages/skeeto_overlay_hud_menu.h"
#include "menu/pages/skeeto_plugins_menu.h"
#include "menu/pages/skeeto_netgraph_hud_menu.h"
#include "menu/pages/skeeto_memory_hud_menu.h"
#include "menu/pages/skeeto_clock_hud_menu.h"
#include "menu/pages/skeeto_hold_to_fire_menu.h"
#include "menu/pages/skeeto_tps_aim_menu.h"
#include "menu/pages/skeeto_viewmodel_menu.h"
#include "menu/pages/skeeto_fpb_menu.h"
#include "menu/pages/skeeto_hit_feedback_menu.h"
#include "menu/pages/skeeto_elim_menu.h"
#include "menu/pages/skeeto_map_hud_menu.h"
#include "menu/pages/skeeto_hud_nest_menu.h"
#include "menu/pages/skeeto_satellite_menu.h"
#include "menu/pages/skeeto_world_notice_menu.h"
#include "menu/pages/skeeto_ammo_menu.h"
#include "menu/pages/skeeto_killfeed_menu.h"
#include "menu/pages/skeeto_mate_menu.h"
#include "menu/pages/skeeto_voice_menu.h"
#include "menu/pages/skeeto_team_hud_menu.h"
#include "menu/pages/skeeto_throw_notice_menu.h"
#include "menu/pages/skeeto_laser_round_menu.h"
#include "menu/pages/skeeto_client_dmg_num_menu.h"
#include "menu/pages/skeeto_damage_kill_hud_menu.h"
#include "menu/pages/skeeto_tongue_cut_menu.h"

static const COLORREF kUiBgRgb[kUiBgCount] = {
	RGB(32, 32, 36), RGB(0, 0, 0), RGB(18, 38, 88),
	RGB(14, 56, 28), RGB(80, 20, 28), RGB(86, 86, 94)
};
static const COLORREF kUiTextRgb[kUiTextCount] = {
	RGB(220, 220, 220), RGB(255, 255, 255), RGB(255, 236, 210),
	RGB(180, 230, 255), RGB(255, 230, 140)
};
static const COLORREF kUiTitleRgb[kUiTitleCount] = {
	RGB(255, 220, 100), RGB(255, 255, 255), RGB(255, 160, 60),
	RGB(80, 220, 255), RGB(220, 220, 220)
};

static COLORREF ScaleRgb(COLORREF c, int pct) {
	if (pct < 0) pct = 0;
	if (pct > 100) pct = 100;
	return RGB(GetRValue(c) * pct / 100, GetGValue(c) * pct / 100, GetBValue(c) * pct / 100);
}
static COLORREF UiBgRgb() {
	int i = (g_uiBg >= 0 && g_uiBg < kUiBgCount) ? g_uiBg : 0;
	return kUiBgRgb[i];
}
static COLORREF UiTextRgb() {
	int i = (g_uiText >= 0 && g_uiText < kUiTextCount) ? g_uiText : 0;
	return kUiTextRgb[i];
}
static COLORREF UiTitleRgb() {
	if (g_uiTitle == 4) return UiTextRgb();
	int i = (g_uiTitle >= 0 && g_uiTitle < kUiTitleCount) ? g_uiTitle : 0;
	return kUiTitleRgb[i];
}
static COLORREF UiHintRgb() { return ScaleRgb(UiTextRgb(), 62); }
static COLORREF UiMutedRgb() { return ScaleRgb(UiTextRgb(), 52); }
static COLORREF UiSectionRgb() { return ScaleRgb(UiTitleRgb(), 82); }
static COLORREF UiAccentRgb() { return UiTitleRgb(); }

static void MenuCommitContentLayout() {
	const int reserve = MenuFooterReserve();
	int h = g_menuContentBottom + reserve;
	// Measure failed / empty > keep full reference height (never shrink to a stub panel).
	if (g_menuContentBottom < 48)
		h = kMenuDesignH;
	constexpr int kMinH = 220;
	if (h < kMinH) h = kMinH;
	int maxH = kMenuDesignH;
	if (g_menuClientCh > 40 && g_menuScale > 0.01f) {
		maxH = (int)((g_menuClientCh - 2 * kMenuMargin) / g_menuScale);
		if (maxH < kMinH) maxH = kMinH;
	}
	// Prefer fitting content; only clamp to screen so we never draw taller than the client.
	if (h > maxH) h = maxH;
	g_menuFrameDesignH = h;
	g_menuH = (int)(h * g_menuScale + 0.5f);
	if (g_menuClientCh > 40 && g_menuH > g_menuClientCh - 2 * kMenuMargin)
		g_menuH = g_menuClientCh - 2 * kMenuMargin;
	if (g_menuH < 120) g_menuH = 120;
	const int w = MenuFrameDesignW();
	g_menuW = (int)(w * g_menuScale + 0.5f);
	if (g_menuClientCw > 40 && g_menuW > g_menuClientCw - 2 * kMenuMargin)
		g_menuW = g_menuClientCw - 2 * kMenuMargin;
	if (g_menuW < 200) g_menuW = 200;
	MenuPlacePanelXY();
}

// Numbered adjustments keep the option/value white and the full localized hint and active < orange.
static void MenuPaintNumberedLine(int x, int y, COLORREF color,
	COLORREF bodyColor, COLORREF mutedColor, COLORREF adjustColor, const wchar_t* text) {
	if (!text || text[0] != L'[' || text[1] < L'1' || text[1] > L'9' || text[2] != L']' || color == mutedColor) {
		SurfText(x, y, color, text);
		return;
	}
	constexpr const wchar_t* shortcuts[] = { L"- / +", L"-/+", L"`-`/`=`" };
	const wchar_t* cursor = text;
	bool split = false;
	for (;;) {
		const wchar_t* key = nullptr;
		size_t length = 0;
		for (const wchar_t* shortcut : shortcuts) {
			const wchar_t* found = wcsstr(cursor, shortcut);
			if (found && (!key || found < key)) {
				key = found;
				length = wcslen(shortcut);
			}
		}
		if (!key) {
			SurfText(x, y, split || color == adjustColor ? bodyColor : color, cursor);
			return;
		}
		const wchar_t* end = key + length;
		const wchar_t* localizedHint = UiText(UiId::TextXhairAdjustMark, L"  - / + 调节");
		const wchar_t* instructions[] = { localizedHint + wcslen(L"  - / +"), L" adjust", L" to adjust" };
		for (const wchar_t* instruction : instructions) {
			const size_t size = wcslen(instruction);
			if (!_wcsnicmp(end, instruction, size)) {
				end += size;
				break;
			}
		}
		if (key > cursor && ((key[-1] == L'（' && *end == L'）') || (key[-1] == L'(' && *end == L')'))) {
			--key;
			++end;
		}
		// MenuChoiceLabel appends this marker only to the active row.
		if (!wcscmp(end, L"  <")) end += 3;

		wchar_t body[192]{};
		const size_t bodyLength = static_cast<size_t>(key - cursor);
		if (bodyLength >= _countof(body)) {
			SurfText(x, y, bodyColor, cursor);
			return;
		}
		wcsncpy_s(body, _countof(body), cursor, bodyLength);
		SurfText(x, y, bodyColor, body);
		x += SurfTextW(body);
		wchar_t hint[32]{};
		wcsncpy_s(hint, _countof(hint), key, static_cast<size_t>(end - key));
		SurfText(x, y, adjustColor, hint);
		x += SurfTextW(hint);
		cursor = end;
		if (!*cursor) return;
		split = true;
	}
}

void MenuPaintEngine() {
	MenuDiscoveryPump();
	if (!g_menuVisible || g_menuParked) return;
	if (!g_run.load(std::memory_order_relaxed)) return;
	if (!MenuEnsureSurf()) return;
	MenuSubSync();
	MenuPaintCrashMark();

	MenuUpdateScale();
	SurfEnsureFont((int)(g_uiFont * g_menuScale + 0.5f));

	const COLORREF cTitle = UiTitleRgb();
	// Neutral numbered rows share one white, including the gray and warm-white themes.
	const COLORREF cText = g_uiText < 3 ? RGB(255, 255, 255) : UiTextRgb();
	const COLORREF cHint = UiHintRgb();
	const COLORREF cMuted = UiMutedRgb();
	const COLORREF cAccent = UiAccentRgb();
	const COLORREF cSection = UiSectionRgb();
	const COLORREF cHudOff = RGB(255, 152, 48);
	const COLORREF cAdjust = RGB(255, 190, 70);

	auto line = [&](int y, COLORREF color, const wchar_t* text) {
		if (y == 10) {
			text = MenuDiscoveryHeading(text);
			if ((g_menuPage == kMenuPageRoot || MenuDiscoveryPage(g_menuPage)) && g_menuDiscoveryNoticeUntil
				&& static_cast<int>(g_menuDiscoveryNoticeUntil - GetTickCount()) > 0)
				text = g_menuDiscoveryFailed ? UiText(UiId::FindInputFailed,L"输入窗口打开或读取失败，请重试。")
					: UiText(UiId::FindInputBusy,L"文字输入服务正忙，请先完成其他输入窗口。");
		}
		MenuNoteBottom(y + MenuDesignLineH());
		if (text && text[0])
			MenuNoteTextDesign(14, text);
		if (g_menuLayoutDry) return;
		MenuPaintNumberedLine(MenuSx(14), MenuSy(y), color, cText, cMuted, cAdjust, text);
	};
	auto rule = [&]() {
		if (g_menuLayoutDry) return;
		SurfColor(GetRValue(cText), GetGValue(cText), GetBValue(cText), 180);
		SurfLine(MenuSx(10), MenuSy(36), MenuSx(MenuFrameDesignW() - 10), MenuSy(36));
	};
	auto footerNav = [&]() {
		const wchar_t* nav = UiText(UiId::Text_7ddb0a2b, L"[0] 返回    [/Esc 关闭");
		if (g_menuLayoutDry) {
			MenuNoteTextDesign(14, nav);
			return;
		}
		const int fy = g_menuFrameDesignH - MenuFooterReserve() + 6;
		SurfText(MenuSx(14), MenuSy(fy), cAccent, nav);
	};
	// 新增多页功能必须绘制独立的红色描边翻页提示，不能只写进灰色说明。
	// 同时参加测量预留高度；复用 epoch 字体，禁止在逐帧路径反复创建字体。
	auto pageNav = [&](int pages) {
		if (pages <= 1) return;
		MenuNoteBottom(g_menuContentBottom + MenuDesignLineH() + 10);
		if (g_menuLayoutDry) return;
		const wchar_t* tip = g_menuSub <= 0 ? UiText(UiId::Text_b825dd88, L"→ 下一页（→键）")
			: g_menuSub >= pages - 1 ? UiText(UiId::Text_465c2dbc, L"← 上一页（←键）")
			: UiText(UiId::Text_bf89c110, L"← 上一页（←键）   → 下一页（→键）");
		static unsigned long tipFont = 0;
		static int tipFontEpoch = 0;
		const unsigned long useFont = MenuOutlineTipFont(&tipFont, &tipFontEpoch);
		const int left = MenuSx(14), right = MenuSx(MenuFrameDesignW() - 14);
		const int width = SurfTextWFont(useFont, tip);
		int x = left;
		if (x + width > right) x = right - width;
		if (x < left) x = left;
		const int y = MenuSy(g_menuFrameDesignH - MenuFooterReserve() - MenuDesignLineH());
		SurfTextAt(useFont, x, y, RGB(255, 56, 56), tip);
	};
	// Menu row colors:
	// - binary on/off > col() green/red
	// - enter-settings / multi-value cycle / one-shot action / non-interactive > cText
	//   (cMuted when locked/unavailable)
	// - rows that must preview a real color (outline, title swatch, etc.) > that color
	auto onoff = [](bool v) { return v ? UiText(UiId::Text_10ffed01, L"【开】") : UiText(UiId::Text_d50b7932, L"【关】"); };
	auto col = [](bool v) { return v ? RGB(50, 255, 50) : RGB(255, 50, 50); };
	wchar_t buf[192]{};

	// Pass 0 = measure content (no draw). Pass 1 = fill panel, draw.
	// Width: two measure passes so wrap height tracks the widened panel.
	// CRITICAL: never Commit after wiping contentBottom — that shrunk every page to a stub.
	for (int pass = 0; pass < 2; ++pass) {
		const int measureIters = (pass == 0) ? 2 : 1;
		for (int mi = 0; mi < measureIters; ++mi) {
		g_menuLayoutDry = (pass == 0);
		if (pass == 0) {
			g_menuContentBottom = 0;
			g_menuContentRight = 0;
			if (mi == 0)
				g_menuFrameDesignW = kMenuDesignW;
		}
		if (pass == 1 && mi > 0)
			break;
		if (pass == 1) {
			const COLORREF bg = UiBgRgb();
			SurfColor(GetRValue(bg), GetGValue(bg), GetBValue(bg), UiBgA());
			SurfFill(g_menuOx, g_menuOy, g_menuOx + g_menuW, g_menuOy + g_menuH);
			static bool s_fillOk = false;
			if (!s_fillOk) {
				s_fillOk = true;
				Log("menu: engine fill ok %dx%d at %d,%d scale=%.2f designH=%d",
					g_menuW, g_menuH, g_menuOx, g_menuOy, g_menuScale, g_menuFrameDesignH);
			}
			SurfColor(GetRValue(cText), GetGValue(cText), GetBValue(cText), 150);
			SurfOutline(g_menuOx, g_menuOy, g_menuOx + g_menuW, g_menuOy + g_menuH);
		}


	// Each numbered page selects one painter before the shared layout tail.
	auto paintPage = [&]() {
		switch (g_menuPage) {
		case kMenuPageHitFeedback:
			HitFeedbackMenuPaint(line, rule, footerNav, pageNav, cTitle, cSection, cText, cHint, cMuted, cAdjust);
			break;
		case kMenuPageSearch:
			MenuDiscoveryPaint(line,rule,footerNav,pageNav,cTitle,cText,cHint,cAccent);
			break;
		case kMenuPageRoot:
			MenuShellRootPaint(line, rule, footerNav, pageNav, cTitle, cText, cHint, cAccent);
			break;
		case kMenuPageCrashGuard:
		case kMenuPageClearDecals:
		case kMenuPageCacheOffload:
			CrashGuardHubMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cAdjust, onoff, col);
			break;
		case kMenuPageGameUi:
			GameUiHubMenuPaint(line, rule, footerNav, cTitle, cText);
			break;
		case kMenuPagePluginPlatform:
		case kMenuPagePluginPage:
			PluginHubMenuPaint(line, rule, footerNav, pageNav, cTitle, cText, cHint, cMuted, cAdjust);
			break;
		case kMenuPageChatUiPosition:
		case kMenuPageChatUi:
		case kMenuPageConsoleUi:
			NativeUiPagesMenuPaint(line, rule, footerNav, pageNav, cTitle, cText, cHint, col, cAdjust);
			break;
		case kMenuPageEscMenuUi:
			EscUiSetupMenuPaint(line, rule, footerNav, pageNav, cTitle, cText, cHint, cMuted, onoff, col);
			break;
		case kMenuPageMainMenuUi:
			MainUiSetupMenuPaint(line, rule, footerNav, cTitle, cText, cHint, onoff, col);
			break;
		case kMenuPageSupplyRadar:
		case kMenuPageSupplyRadarItems:
		case kMenuPageSupplyRadarLayout:
			SupplyRadarMenuPaint(line, rule, footerNav, pageNav, cTitle, cText, cHint, cMuted, cAdjust, onoff, col);
			break;
		case kMenuPageNavigation:
		case kMenuPageNavDisplay:
		case kMenuPageNavRoute:
		case kMenuPageNavSupplies:
		case kMenuPageNavWeapons:
			NavigationMenuPaint(line, rule, footerNav, pageNav, cTitle, cText, cHint, cMuted, cAdjust, onoff, col);
			break;
		case kMenuPageBackgroundEngine:
			BackgroundEngineMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cAdjust, onoff, col);
			break;
		case kMenuPageCareerArchive:
			CareerArchiveMenuPaint(line, rule, footerNav, pageNav, cTitle, cText, cHint, cMuted, cSection);
			break;
		case kMenuPageCfgOverride:
			CfgOverrideMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cSection, cAdjust, onoff, col);
			break;
		case kMenuPageHelpDebug:
			HelpDebugMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, onoff, col);
			break;
		case kMenuPageDisclaimer:
			DisclaimerMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted);
			break;
		case kMenuPageTpsAim:
			TpsAimMenuPaint(line, rule, footerNav, cTitle, cHint);
			break;
		case kMenuPageBackItems:
			BackItemsMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, onoff, col);
			break;
		case kMenuPageGunFeel:
			GunFeelMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cAdjust, onoff, col);
			break;
		case kMenuPageParryFlash:
		case kMenuPageThrowLand:
		case kMenuPageSilentSi:
		case kMenuPageBotNames:
		case kMenuPageBotNameEdit:
			ClientFeatureHubMenuPaint(line, rule, footerNav, pageNav, cTitle, cText, cHint, cMuted, cSection, cAdjust, onoff, col);
			break;
		case kMenuPageSkeetoScript:
			SkeetoScriptHubMenuPaint(line, rule, footerNav, pageNav, cTitle, cText, cHint, cMuted, cAdjust, onoff, col);
			break;
		case kMenuPageCombatVisual:
			CombatVisualMenuPaint(line, rule, footerNav, pageNav, cTitle, cText, cHint, onoff, col);
			break;
		case kMenuPageFastLoad:
		case kMenuPageFastLoadExperiments:
			FastLoadMenuPaint(line, rule, footerNav, pageNav, cTitle, cText, cHint, cMuted, onoff, col);
			break;
		case kMenuPageViewModel:
			ViewModelMenuPaint(line, rule, footerNav, pageNav, cTitle, cText, cHint, cMuted, cAdjust);
			break;
		case kMenuPageNecolaStartup:
			NecolaStartupMenuPaint(line, rule, footerNav, cTitle, onoff, col);
			break;
		case kMenuPageLastMusic:
			LastMusicMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, onoff, col, cAdjust);
			break;
		case kMenuPageSafeMusic:
		case kMenuPageSafeMusicList:
			SafeMusicMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, onoff, col, cAdjust);
			break;
		case kMenuPageClientConvenience:
			ClientConvenienceMenuPaint(line, rule, footerNav, pageNav, cTitle, cText, cHint, onoff, col, cHint);
			break;
		case kMenuPageOverlayHud:
			OverlayHudHubMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, onoff, col, cAdjust);
			break;
		case kMenuPageSoundVolume:
			SoundVolumeMenuPaint(line, rule, footerNav, pageNav, cTitle, cText, cHint, cMuted, cAdjust, onoff, col);
			break;
		case kMenuPageForceCvar:
			ForceCvarMenuPaint(line, rule, footerNav, pageNav, cTitle, cText, cHint, cAdjust, onoff, col);
			break;
		case kMenuPageDspLock:
			DspLockMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, onoff, col);
			break;
		case kMenuPageColorCorrection:
			ColorCorrectionMenuPaint(line, rule, footerNav, cTitle, cText, cHint, onoff, col);
			break;
		case kMenuPageLocalListen:
		case kMenuPageLocalBug:
		case kMenuPageLocalDirector:
		case kMenuPageLocalSlots:
		case kMenuPageLocalDebugCvars:
		case kMenuPageLocalCharacterHub:
		case kMenuPageLocalCharacterPick:
			LocalListenHubMenuPaint(line, rule, footerNav, pageNav, cTitle, cText, cHint, cMuted, cAdjust, onoff, col);
			break;
		case kMenuPageCrosshairHub:
			XhairHubMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, onoff, col);
			break;
		case kMenuPageStaticCrosshair:
			XhairStaticMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cAdjust, onoff, col);
			break;
		case kMenuPageRingCrosshair:
			XhairRingMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cAdjust, onoff, col);
			break;
		case kMenuPageCfCrosshair:
			CfXhairMenuPaint(line, rule, footerNav, pageNav, cTitle, cText, cMuted, cAdjust, onoff, col);
			break;
		case kMenuPageFeedbackPicker:
			FeedbackPickerPaint(line, rule, footerNav, pageNav, cTitle, cText, cAccent, cAdjust);
			break;
		case kMenuPageCfFeedback:
			CfFeedbackMenuPaint(line, rule, footerNav, pageNav, cTitle, cText, cMuted, cAdjust, onoff, col);
			break;
		case kMenuPageTextureCrosshair:
			XhairTextureMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cAdjust, onoff, col);
			break;
		case kMenuPageMenuStyle:
			MenuShellStylePaint(line, rule, footerNav, cTitle, cText, cHint, cSection, cAdjust, onoff, col);
			break;
		case kMenuPageElimHud:
			ElimHudMenuPaint(line, rule, footerNav, pageNav, cTitle, cText, cHint, cMuted, cHudOff, cAdjust);
			break;
		case kMenuPageElimLines:
			ElimHudLinesMenuPaint(line, rule, footerNav, cTitle, cHint);
			break;
		case kMenuPageCustomHudHub:
			CustomHudHubMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cHudOff, cAdjust, onoff, col);
			break;
		case kMenuPageHudSuites:
		case kMenuPageOrbit:
		case kMenuPageOrbitParts:
		case kMenuPageKoi:
		case kMenuPageKoiParts:
		case kMenuPageDeadPrint:
		case kMenuPageDeadPrintParts:
		case kMenuPageSignal:
		case kMenuPageSignalParts:
			HudSuiteMenuPaint(line, rule, footerNav, cTitle, cText, cMuted, onoff, col);
			break;
		case kMenuPageHudSteamAvatars:
			HudSteamAvatarMenuPaint(line, rule, footerNav, cTitle, cMuted, onoff, col);
			break;
		case kMenuPageSiWarningHud:
			SiWarningHudMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cAdjust, onoff, col);
			break;
		case kMenuPageTabBoard:
		case kMenuPageChapStats:
		case kMenuPageChapStatsSize:
		case kMenuPageChapStatsDisplay:
		case kMenuPageChapStatsScoreHud:
		case kMenuPageTabBoardStyle:
		case kMenuPageChapStatsStyle:
			TabBoardHubMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cAdjust, onoff, col);
			break;
		case kMenuPageSupplyScan:
		case kMenuPageSupplyScanFilter:
		case kMenuPageSupplyScanHud:
			SupplyScanMenuPaintBundle(line, rule, footerNav, pageNav, cTitle, cText, cHint, cMuted, cAdjust, onoff, col);
			break;
		case kMenuPageClientPerf:
			ClientPerfMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, onoff, col);
			break;
		case kMenuPageAlarmCarGlow:
			AlarmCarGlowMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cAdjust, onoff, col);
			break;
		case kMenuPageViewRollSetup:
			ViewRollSetupMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cAdjust, onoff, col);
			break;
		case kMenuPageDissolveSetup:
			DissolveSetupMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cAdjust, onoff, col);
			break;
		case kMenuPageCampaignOutline:
			CampaignOutlineMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cAdjust, onoff, col);
			break;
		case kMenuPageAcidOutlineSetup:
			AcidOutlineSetupMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cAdjust, onoff, col);
			break;
		case kMenuPageShotgunReload:
			ShotgunReloadMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cAdjust, onoff, col);
			break;
		case kMenuPageFreeCam:
			FreeCamMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cAdjust, onoff, col);
			break;
		case kMenuPageWorldNoticeMeleeSkeet:
		case kMenuPageWorldNoticeLevel:
		case kMenuPageWorldNoticeSkeet:
		case kMenuPageWorldNoticeTongueCut:
		case kMenuPageWorldNoticeMeleeCrown:
		case kMenuPageWorldNoticeCrown:
		case kMenuPageWorldNoticeRockSkeet:
		case kMenuPageWorldNoticeTankSlayer:
		case kMenuPageWorldInteraction:
		case kMenuPageWorldNoticeBlackWhite:
			WorldNoticeSettingsPaint(line, rule, footerNav, cTitle, cText, cMuted, cAdjust, onoff);
			break;
		case kMenuPageWorldHud:
			WorldHudHubMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cAdjust, onoff, col);
			break;
		case kMenuPageInfectedHp:
			InfectedHpMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cAdjust, onoff, col);
			break;
		case kMenuPageStaggerHud:
			StaggerHudMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cAdjust, onoff, col);
			break;
		case kMenuPageWorldTankPredict:
			WorldTankPredictMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cAdjust, onoff, col);
			break;
		case kMenuPageRouteProgressHud:
			RouteProgressHudMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cAdjust, onoff, col);
			break;
		case kMenuPageKillStreakHud:
			KillStreakHudMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cAdjust, onoff, col);
			break;
		case kMenuPageSpotlightVision:
			SpotlightVisionMenuPaint(line, rule, footerNav, cTitle, cText, cMuted, onoff, col);
			break;
		case kMenuPageHideVanillaHud:
			HideVanillaHudMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, onoff, col);
			break;
		case kMenuPageEmsHud:
			EmsHudMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cHudOff, onoff, col);
			break;
		case kMenuPageFpb:
		case kMenuPageFpbDynamic:
		case kMenuPageFpbPos:
		case kMenuPageFpbDiag:
			FpbMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cAdjust);
			break;
		case kMenuPageInteractScan:
			InteractScanMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cAdjust, onoff, col);
			break;
		case kMenuPageSurvivorGlow:
			SurvivorGlowMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cAdjust, onoff, col);
			break;
		case kMenuPageWorldClock:
			ClockHudMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cHudOff, cAdjust);
			break;
		case kMenuPageSpeed:
			SpeedHudMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cHudOff, cAdjust);
			break;
		case kMenuPageRoundTimer:
			RoundTimerHudMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cHudOff, cAdjust);
			break;
		case kMenuPageMapProgressHud:
			MapProgressHudMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cHudOff, cAdjust);
			break;
		case kMenuPageItemHud:
			ItemHudMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cHudOff, cAdjust);
			break;
		case kMenuPageControlHud:
			ControlHudMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cHudOff, cAdjust);
			break;
		case kMenuPageRescueProgressHud:
			RescueProgressHudMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cHudOff, cAdjust);
			break;
		case kMenuPageInteractHud:
			InteractHudMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cHudOff, cAdjust);
			break;
		case kMenuPageFinaleHud:
			FinaleHudMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cHudOff, cAdjust);
			break;
		case kMenuPageAmmoGfxHud:
			AmmoGfxHudMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cAdjust);
			break;
		case kMenuPageUpgradeAmmoHud:
			UpgradeAmmoHudMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cAdjust);
			break;
		case kMenuPageKillFeed:
			KillFeedMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cAdjust);
			break;
		case kMenuPageMateLast:
		case kMenuPageMateLow:
		case kMenuPageMateSave:
			MateAlertHudMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cAdjust);
			break;
		case kMenuPageTeamHealth:
			TeamHealthMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cHudOff, cAdjust);
			break;
		case kMenuPageExtraAmmoHud:
			ExtraAmmoHudMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cHudOff, cAdjust);
			break;
		case kMenuPageAdrenalineHud:
			AdrenalineHudMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cHudOff, cAdjust);
			break;
		case kMenuPageShoveHud:
			ShoveHudMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cHudOff, cAdjust);
			break;
		case kMenuPageHazardHud:
			HazardHudMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cHudOff, cAdjust);
			break;
		case kMenuPageDirectorHud:
			DirectorHudMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cHudOff, cAdjust);
			break;
		case kMenuPageDirectorPhaseHud:
			DirectorPhaseHudMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cHudOff, cAdjust);
			break;
		case kMenuPageVoiceHud:
			VoiceHudMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cHudOff, cAdjust);
			break;
		case kMenuPageBwSelfHud:
			BwSelfHudMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cHudOff, cAdjust);
			break;
		case kMenuPageWitchStartleHud:
			WitchStartleHudMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cHudOff, cAdjust);
			break;
		case kMenuPageTankSpawnNotice:
			TankSpawnNoticeMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cHudOff, cAdjust);
			break;
		case kMenuPageTankRockNotice:
			TankRockNoticeMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cHudOff, cAdjust);
			break;
		case kMenuPageBossPresenceHud:
			BossPresenceHudMenuPaint(line, rule, footerNav, cTitle, cHint, cAdjust);
			break;
		case kMenuPageSiPresenceHud:
			SiPresenceHudMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cHudOff, cAdjust);
			break;
		case kMenuPageTankTargetHud:
			TankTargetHudMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cHudOff, cAdjust);
			break;
		case kMenuPageDamageSourceHud:
			DamageSourceHudMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cHudOff, cAdjust);
			break;
		case kMenuPageFriendlyFireHud:
			FriendlyFireHudMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cHudOff, cAdjust);
			break;
		case kMenuPageSiAggroHud:
			SiAggroHudMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cHudOff, cAdjust);
			break;
		case kMenuPageWitchRageHud:
			WitchRageHudMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cHudOff, cAdjust);
			break;
		case kMenuPageBossDmgBoardHud:
			BossDmgBoardHudMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cHudOff, cAdjust);
			break;
		case kMenuPageIgniteHud:
			IgniteHudMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cHudOff, cAdjust);
			break;
		case kMenuPageWitchHpHud:
			WitchHpHudMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cHudOff, cAdjust);
			break;
		case kMenuPageTongueCutHud:
			TongueCutHudMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cHudOff, cAdjust);
			break;
		case kMenuPageFireGateHud:
			FireGateHudMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cHudOff, cAdjust);
			break;
		case kMenuPageDamageKillHud:
			DamageKillHudMenuPaint(line, rule, footerNav, cTitle, cText, RGB(255, 222, 80), cAdjust);
			break;
		case kMenuPageClientDmgNum:
			ClientDmgNumMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cHudOff, cAdjust);
			break;
		case kMenuPageNetGraphHud:
			NetGraphHudMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cAdjust);
			break;
		case kMenuPageMemoryHud:
			MemoryHudMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cAdjust);
			break;
		case kMenuPageWorldNamesColor:
			WorldNamesMenuPaint(line, rule, footerNav, cTitle, cText, cMuted, cAdjust, onoff, col);
			break;
		case kMenuPageThrowNoticeHud:
			ThrowNoticeHudMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cHudOff, cAdjust);
			break;
		case kMenuPageLaserRoundNotice:
			LaserRoundNoticeMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cHudOff, cAdjust);
			break;
		case kMenuPageXhairThirdPerson:
			XhairTpMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cAdjust, onoff, col);
			break;
		case kMenuPageHoldSemiSetup:
			HoldSemiMenuPaint(line, rule, footerNav, cTitle, cText, cHint);
			break;
		case kMenuPageWModelScale:
			WModelScaleMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, cAdjust, onoff, col);
			break;
		default:
			// Edit pages are owned by the overlay descriptor table.
			if (OverlayHudEditPage(g_menuPage))
				OverlayHudHubMenuPaint(line, rule, footerNav, cTitle, cText, cHint, cMuted, onoff, col, cAdjust);
			break;
		}
	};
	paintPage();

		if (pass == 0) {
			MenuCommitWidthFromContent();
			if (mi + 1 >= measureIters)
				MenuCommitContentLayout();
		}
		} // measureIters
	} // two-pass: measure then draw
}
