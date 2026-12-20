#include "bus/skeeto_ui_reload.h"
#include "bus/skeeto_ui_reload_bus_externs.h"
#include "bus/skeeto_host.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "bus/skeeto_proxy_bridge.h"
#include "menu/shell/skeeto_menu_layout.h"
#include "shared/skeeto_ui_text.h"
#include "shared/skeeto_runtime.h"
#include "shared/skeeto_tex_xhair_externs.h"
#include "navigation/skeeto_navigation.h"
#include "clientux/combat/skeeto_client_dmg_num.h"
#include "hud/satellite/skeeto_clock_hud.h"
#include "hud/satellite/skeeto_elim_hud.h"
#include "hud/satellite/skeeto_netgraph_hud.h"
#include "hud/satellite/skeeto_memory_hud.h"
#include "hud/satellite/skeeto_cache_offload_hud.h"
#include "hud/satellite/skeeto_si_presence_hud.h"
#include "hud/satellite/skeeto_voice_hud.h"
#include "hud/satellite/skeeto_killstreak_hud.h"
#include "hud/satellite/skeeto_hud.h"
#include "hud/satellite/skeeto_adren_shove_hud.h"
#include "hud/satellite/skeeto_satellite_hud_externs.h"
#include "hud/satellite/skeeto_notice_hud_externs.h"
#include "hud/world/skeeto_finale_rescue_hud.h"
#include "hud/world/skeeto_tank_notice_hud.h"
#include "hud/world/skeeto_tank_rock_notice.h"
#include "clientux/music/skeeto_last_music.h"
#include "hud/team/skeeto_mate_alert.h"
#include "clientux/combat/skeeto_stagger_hud.h"

static DWORD g_sktUiReloadAt = 0;
static DWORD g_sktUiWatchQuietUntil = 0;
static int g_sktUiVideoPhase = 0;
static int g_sktUiVideoW = 0;
static int g_sktUiVideoH = 0;
static int g_sktUiVideoWindowed = 1;
static DWORD g_sktUiVideoAt = 0;
static int g_sktUiVideoSoftLeft = 0;
static DWORD g_sktUiVideoSoftAt = 0;

static void SktUiRebindHudMats() {
	if (!g_surf || g_hudMatN <= 0) return;
	using SetFileFn = void(__thiscall*)(void*, int, const char*, int, bool);
	auto setFile = (SetFileFn)VGet(g_surf, kVmtSurfDrawSetTextureFile);
	if (!setFile || !IsExec((void*)setFile)) return;
	for (int i = 0; i < g_hudMatN; ++i) {
		HudMatCache& c = g_hudMat[i];
		if (c.id < 0 || !c.name[0]) continue;
		__try {
			setFile(g_surf, c.id, c.name, 0, false);
			c.rebind = false;
		} __except (EXCEPTION_EXECUTE_HANDLER) {
			c.probeMisses = 0;
			c.retry = true;
			c.rebind = false;
			c.id = -1;
			c.tw = 0;
			c.th = 0;
		}
	}
	HudMatRebuildHot();
}

static void SktUiRebindTexXhair() {
	if (!g_surf || g_texXhairId < 0 || !g_texXhairBound[0]) return;
	using SetFileFn = void(__thiscall*)(void*, int, const char*, int, bool);
	auto setFile = (SetFileFn)VGet(g_surf, kVmtSurfDrawSetTextureFile);
	if (!setFile || !IsExec((void*)setFile)) return;
	__try {
		setFile(g_surf, g_texXhairId, g_texXhairBound, 0, false);
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		g_texXhairId = -1;
		g_texXhairBound[0] = 0;
		g_texXhairW = g_texXhairH = 0;
	}
	g_texXhairMissingUntil = 0;
	g_texXhairProbeMisses = 0;
	g_texXhairProbeAt = 0;
}

// 0 fullscreen, 1 windowed, 2 borderless.
static int SktUiWindowedFlag() {
	HWND hwnd = (g_gameHwnd && IsWindow(g_gameHwnd)) ? g_gameHwnd : FindGameWindow();
	if (hwnd) {
		const LONG style = GetWindowLong(hwnd, GWL_STYLE);
		if (style & (WS_CAPTION | WS_THICKFRAME))
			return 1;
	}
	if (CmdLineHasFlag("-window") || CmdLineHasFlag("-sw"))
		return 1;
	if (CmdLineHasFlag("-noborder"))
		return 2;
	char root[MAX_PATH]{};
	SkeetoGameRoot(root, sizeof(root));
	if (!root[0]) return 0;
	char path[MAX_PATH]{};
	snprintf(path, sizeof(path), "%s\\left4dead2\\cfg\\video.txt", root);
	FILE* f = fopen(path, "rb");
	if (!f) {
		snprintf(path, sizeof(path), "%s\\cfg\\video.txt", root);
		f = fopen(path, "rb");
	}
	if (!f) return 0;
	char buf[2048]{};
	const size_t n = fread(buf, 1, sizeof(buf) - 1, f);
	fclose(f);
	buf[n < sizeof(buf) ? n : sizeof(buf) - 1] = 0;
	auto readQuoted01 = [](const char* key, const char* bufIn) -> int {
		const char* p = strstr(bufIn, key);
		if (!p) return -1;
		const char* end = p + 80;
		for (const char* s = p; s < end && *s; ++s) {
			if (s[0] == '"' && s[2] == '"' && (s[1] == '0' || s[1] == '1'))
				return s[1] - '0';
		}
		return -1;
	};
	const int fs = readQuoted01("setting.fullscreen", buf);
	const int nb = readQuoted01("setting.nowindowborder", buf);
	if (fs == 1) return 0;
	if (nb == 1) return 2;
	if (fs == 0) return 1;
	return 0;
}

static void SktUiIssueVideoMode(int windowed) {
	char cmd[96]{};
	snprintf(cmd, sizeof(cmd), "mat_setvideomode %d %d %d",
		g_sktUiVideoW, g_sktUiVideoH, windowed);
	EngClientCmdUnrestricted(cmd);
}

static void SktUiDropAllFonts() {
	++g_sktFontEpoch;
	// Navigation owns ISurface font-size state outside the shared HUD cache.
	skeeto_nav::InvalidateFonts();
	SurfFillFlush();
	SurfDrawColorInvalidate();
	if (g_menuGdiFont) {
		DeleteObject(g_menuGdiFont);
		g_menuGdiFont = nullptr;
	}
	g_menuGdiFontTall = 0;
	g_menuFont = 0;
	g_menuFontTall = 0;
	g_hudFont = 0;
	ClientDmgNumInvalidateFonts();
	MenuShellInvalidateFont();
	ElimInvalidateFont();
	ClockInvalidateFont();
	ElimHudInvalidateSpeedTimerFonts();
	MemoryHudInvalidateFont();
	CacheOffloadHudInvalidateFont();
	VoiceHudInvalidateFont();
	FinaleHudInvalidateFont();
	LastMusicInvalidateFont();
	TankNoticeHudInvalidateFont();
	TankRockNoticeHudInvalidateFont();
	AdrenHudInvalidateFont();
	ShoveHudInvalidateFont();
	HazHudInvalidateFont();
	MapHudInvalidateFont();
	CapHudInvalidateFont();
	ReviveHudInvalidateFont();
	WitchStartleHudInvalidateFont();
	InteractHudDropFont();
	KillStreakHudInvalidateFont();
	g_dirPhaseFontId = 0;
	g_hudSubFont = 0;
	StaggerHudInvalidateFont();
	g_teamFont = 0;
	g_teamFontSm = 0;
	g_teamFontLg = 0;
	g_dirFont = 0;
	g_teamWorldNamesFont = 0;
	g_teamWorldNamesFontPx = 0;
	g_teamWorldFont = 0;
	g_worldKillFont = 0;
	MateAlertInvalidateFont();
	MenuMarkDirty();
}

static bool SktUiSoftReload(bool force) {
	const DWORD now = GetTickCount();
	if (!force && g_sktUiReloadAt && (LONG)(now - g_sktUiReloadAt) < 1500) {
		ConEcho("[Skeeto] UI reload skipped; wait a moment");
		return false;
	}
	g_sktUiReloadAt = now;
	g_sktUiReloadNoticeUntil = now + 2500u;
	g_sktUiFontsHold = false;
	SktUiDropAllFonts();
	SktUiRebindHudMats();
	SktUiRebindTexXhair();
	ConEcho("[Skeeto] SKT UI fonts/textures rebuilt");
	Log("ui soft reload epoch=%d", g_sktFontEpoch);
	return true;
}

void SktUiPumpReload() {
	const DWORD now = GetTickCount();
	if (g_sktUiReloadRequest) {
		g_sktUiReloadRequest = false;
		SktUiSoftReload(false);
	}
	if (g_sktUiVideoRequest) {
		g_sktUiVideoRequest = false;
		if (g_sktUiVideoPhase != 0) {
			ConEcho("[Skeeto] display reset already running");
		} else if (g_sktUiVideoAt && (LONG)(now - g_sktUiVideoAt) < 10000) {
			ConEcho("[Skeeto] display reset skipped; wait a moment");
		} else {
			g_sktUiVideoAt = now;
			g_sktUiVideoPhase = 1;
		}
	}
	if (g_sktUiVideoPhase == 1) {
		int sw = 0, sh = 0;
		if (!SurfGetScreenSize(&sw, &sh) || sw < 640 || sh < 480) {
			ConEcho("[Skeeto] display reset could not read the screen size");
			g_sktUiFontsHold = false;
			g_sktUiVideoPhase = 0;
			return;
		}
		g_sktUiVideoW = sw;
		g_sktUiVideoH = sh;
		g_sktUiVideoWindowed = SktUiWindowedFlag();
		g_sktUiWatchQuietUntil = now + 10000u;
		g_sktUiFontsHold = true;
		SktUiDropAllFonts();
		const int other = (g_sktUiVideoWindowed == 0) ? 1 : 0;
		g_sktUiVideoPhase = 2; // Publish before commands that may re-enter Paint.
		SktUiIssueVideoMode(other);
		ConEcho("[Skeeto] bouncing display mode; fonts rebuild after settle");
		return;
	}
	if (g_sktUiVideoPhase == 2) {
		g_sktUiVideoAt = now;
		g_sktUiVideoPhase = 3;
		SktUiIssueVideoMode(g_sktUiVideoWindowed);
		return;
	}
	if (g_sktUiVideoPhase == 3) {
		// Wait until the mode bounce has finished — same window where a manual
		// skeeto_ui_reload already restores text. Bounded: one wait, then at most
		// two SoftReload passes (not an unbounded heal loop).
		if ((LONG)(now - g_sktUiVideoAt) < 3000) return;
		g_sktUiVideoSoftLeft = 2;
		g_sktUiVideoSoftAt = now;
		g_sktUiVideoPhase = 4;
	}
	if (g_sktUiVideoPhase == 4) {
		if ((LONG)(now - g_sktUiVideoSoftAt) < 0) return;
		SktUiSoftReload(true);
		--g_sktUiVideoSoftLeft;
		if (g_sktUiVideoSoftLeft <= 0) {
			g_sktUiVideoPhase = 0;
			return;
		}
		g_sktUiVideoSoftAt = now + 1500u;
	}
}

void SktUiReloadNoticePaint() {
	if (!g_sktUiReloadNoticeUntil) return;
	const DWORD now = GetTickCount();
	if ((LONG)(now - g_sktUiReloadNoticeUntil) >= 0) {
		g_sktUiReloadNoticeUntil = 0;
		return;
	}
	if (!g_surf || !MenuEnsureSurf()) return;
	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh) || sw < 80) return;
	if (!g_menuFont)
		SurfEnsureFont(g_uiFont > 0 ? g_uiFont : 18);
	if (!g_menuFont) return;
	const wchar_t* text = UiText(UiId::SktUiReloadDone, L"SKT UI 已重载");
	const int tw = SurfTextWFont(g_menuFont, text);
	const int th = g_menuFontTall > 0 ? g_menuFontTall : 18;
	const int pad = 12;
	const int w = tw + pad * 2;
	const int h = th + 14;
	int x = sw / 2 - w / 2;
	if (x < 8) x = 8;
	const int y = 36;
	SurfColor(6, 18, 12, 220);
	SurfFill(x, y, x + w, y + h);
	SurfColor(90, 220, 130, 240);
	SurfFill(x, y, x + w, y + 3);
	SurfTextAt(g_menuFont, x + pad, y + 6, RGB(190, 255, 200), text);
}

void SktUiWatchScreen() {
	if (g_sktUiVideoPhase != 0) return;
	if (g_sktUiWatchQuietUntil && (LONG)(GetTickCount() - g_sktUiWatchQuietUntil) < 0) return;
	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh)) return;
	static int s_w = 0, s_h = 0, s_pendW = 0, s_pendH = 0;
	static DWORD s_pendAt = 0;
	if (!s_w) {
		s_w = sw;
		s_h = sh;
		return;
	}
	if (sw == s_w && sh == s_h) {
		s_pendAt = 0;
		return;
	}
	const DWORD now = GetTickCount();
	if (!s_pendAt || sw != s_pendW || sh != s_pendH) {
		s_pendW = sw;
		s_pendH = sh;
		s_pendAt = now;
		return;
	}
	if ((LONG)(now - s_pendAt) < 500) return;
	s_w = sw;
	s_h = sh;
	s_pendAt = 0;
	g_sktUiWatchQuietUntil = now + 2000u;
	SktUiSoftReload(true);
}

