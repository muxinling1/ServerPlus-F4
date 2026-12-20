#include "hud/satellite/skeeto_voice_hud.h"
#include "shared/skeeto_animation_clock.h"
#include "settings/skeeto_settings_save_schedule.h"
#include "hud/satellite/skeeto_voice_hud_externs.h"
#include "settings/skeeto_settings_registry.h"
#include "bus/skeeto_proxy_bridge.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "bus/skeeto_host.h"
#include "shared/skeeto_runtime.h"
#include "shared/skeeto_ui_text.h"
#include "menu/shell/skeeto_menu_pages.h"
#include <Windows.h>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <cstdint>

bool g_optVoiceHud = false;     // speaking-player chips; CVoiceStatus bits, no ent scan
bool g_voiceHudAbs = false;
int g_voiceHudAlign = 4;
int g_voiceHudOffX = 0;
int g_voiceHudOffY = 0;
int g_voiceHudFont = 16;
int g_voiceHudScale = 100;
int g_voiceHudLayoutFont = 16;

// =============================================================================
// Voice speaking chips HUD. Menu stays on the bus.
// =============================================================================

// Paint-thread only. Same two CVoiceStatus fields vanilla HUD reads:
//   +0x10 DWORD  = other players currently speaking (CHudVoiceStatus)
//   +0x25 byte   = local PTT (CHudVoiceSelfStatus / teammate Voice panel)
// Never walks the entity table. Name lookup only for newly set speakers.
static constexpr int kVoiceHudMax = 8;
static constexpr int kVoiceHudHoldMs = 180;
static void** g_voiceHudMgrSlot = nullptr;
static bool g_voiceHudTried = false;
static bool g_voiceHudLogged = false;
static int g_voiceHudSpeakLogLeft = 8;
struct VoiceHudCache {
	wchar_t name[32];
	DWORD holdUntil;
	bool live;
	bool skip;
};
static VoiceHudCache g_voiceHudCache[32]{};

void VoiceHudClear() {
	memset(g_voiceHudCache, 0, sizeof(g_voiceHudCache));
}

static void* VoiceHudMgr() {
	if (!g_voiceHudTried) {
		if (!GetModuleHandleA("client.dll")) return nullptr;
		g_voiceHudTried = true;
		const uintptr_t hit = FindPat("client.dll", "A1 ?? ?? ?? ?? 85 C0 75 25 68 74 28 00 00");
		if (hit && PtrCommitted((void*)(hit + 1))) {
			const uintptr_t slotVa = *(uint32_t*)(hit + 1);
			if (slotVa && PtrCommitted((void*)slotVa))
				g_voiceHudMgrSlot = (void**)slotVa;
		}
		if (!g_voiceHudLogged) {
			g_voiceHudLogged = true;
			Log("voice-hud: mgr-slot=%p", g_voiceHudMgrSlot);
		}
	}
	if (!g_voiceHudMgrSlot) return nullptr;
	return *g_voiceHudMgrSlot;
}

static void VoiceHudDrawHorn(int x, int cy, int sc, int pulse) {
	const int bodyW = HudScalePx(4, sc);
	const int bodyH = HudScalePx(8, sc);
	const int hornW = HudScalePx(7, sc);
	const int hornH = HudScalePx(12, sc);
	const int x1 = x + bodyW;
	SurfColor(90, 230, 255, 230);
	SurfFill(x, cy - bodyH / 2, x1, cy + (bodyH + 1) / 2);
	const int hy0 = cy - hornH / 2;
	for (int i = 0; i < hornH; ++i) {
		const int fromEdge = i < hornH / 2 ? i : (hornH - 1 - i);
		const int w = 2 + (fromEdge * (hornW - 2) * 2) / (hornH > 1 ? hornH : 1);
		SurfFill(x1, hy0 + i, x1 + w, hy0 + i + 1);
	}
	const int waveX = x1 + hornW + HudScalePx(1, sc);
	for (int w = 0; w < 3; ++w) {
		const int phase = (pulse + w * 28) % 84;
		const int r = HudScalePx(5, sc) + w * HudScalePx(3, sc) + phase / 20;
		const int aa = 210 - phase * 2 - w * 28;
		if (r >= 4 && aa > 24)
			SurfDrawArc(waveX, cy, r, -0.9f, 0.9f, 7, 80, 220, 255, aa);
	}
}

void VoiceHudPaint() {
	const bool preview = HudMenuPage(kMenuPageVoiceHud);
	if (!HudWantsDraw(g_optVoiceHud, kMenuPageVoiceHud)) return;
	if (!g_optVoiceHud && !preview) {
		VoiceHudClear();
		return;
	}
	if (!g_run.load(std::memory_order_relaxed) || !SkeetoFeaturesOn()) return;
	if (!g_engine || !EngInGame() || EngDrawingLoading() || !MenuEnsureSurf()) {
		if (!preview) VoiceHudClear();
		return;
	}
	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh) || sw < 160 || sh < 120) return;
	const DWORD now = SkeetoAnimationMs();
	void* mgr = preview ? nullptr : VoiceHudMgr();
	uint32_t bits = 0;
	bool localTalk = false;
	if (mgr) {
		bits = *(uint32_t*)((uint8_t*)mgr + 0x10);
		localTalk = ((uint8_t*)mgr)[0x25] != 0;
	}
	const int localEnt = EngLocal();
	if (localTalk && localEnt >= 1 && localEnt <= 32)
		bits |= (1u << (localEnt - 1));
	if (!preview && g_voiceHudSpeakLogLeft > 0 && (bits || localTalk)) {
		--g_voiceHudSpeakLogLeft;
		Log("voice-hud: bits=%08x local=%d ent=%d", bits, localTalk ? 1 : 0, localEnt);
	}
	struct Row { const wchar_t* name; int alpha; };
	Row rows[kVoiceHudMax]{};
	int n = 0;
	if (preview) {
		rows[n++] = { UiText(UiId::Text_bd40abe0, L"你自己"), 255 };
		rows[n++] = { L"SteamName_ExampleLongID", 255 };
	} else {
		for (int i = 0; i < 32 && n < kVoiceHudMax; ++i) {
			VoiceHudCache& c = g_voiceHudCache[i];
			const bool isLocal = (i + 1) == localEnt;
			const bool talking = (bits & (1u << i)) != 0;
			if (talking) {
				if (c.skip && !isLocal) continue;
				if (!c.name[0]) {
					PlayerInfo pi{};
					if (!EngPlayerInfo(i + 1, &pi) || !pi.name[0]
						|| (!isLocal && PlayerInfoIsBot(pi))) {
						c.skip = !isLocal;
						continue;
					}
					MultiByteToWideChar(CP_UTF8, 0, pi.name, -1, c.name, 32);
					c.name[31] = 0;
				}
				c.skip = false;
				c.live = true;
				c.holdUntil = now + (DWORD)kVoiceHudHoldMs;
			} else {
				c.skip = false;
				c.live = false;
				if (!c.name[0] || (LONG)(now - c.holdUntil) >= 0) {
					c.name[0] = 0;
					c.holdUntil = 0;
					continue;
				}
			}
			if (!c.name[0]) continue;
			int a = 255;
			if (!c.live && c.holdUntil) {
				const DWORD left = c.holdUntil - now;
				a = (int)(left * 255u / (DWORD)kVoiceHudHoldMs);
				if (a < 0) a = 0;
				if (a > 255) a = 255;
			}
			rows[n++] = { c.name, a };
		}
	}
	if (n <= 0 && HudLayoutPeer(g_optVoiceHud, kMenuPageVoiceHud)) {
		rows[n++] = { UiText(UiId::Text_bd40abe0, L"你自己"), 255 };
		rows[n++] = { L"SteamName_ExampleLongID", 255 };
	}
	if (n <= 0) return;
	ClampVoiceHud();
	const int sc = HudClampScale(g_voiceHudScale);
	const int fontPx = HudScalePx(g_voiceHudLayoutFont, sc);
	if (!g_voiceHudFontId || g_voiceHudFontTall != fontPx) {
		static SurfOwnedHudFont voiceFont;
		g_voiceHudFontId = SurfAcquireOwnedHudFont(voiceFont, fontPx, 700,
			kFontFlagAntiAlias | kFontFlagDropShadow | kFontFlagOutline);
		g_voiceHudFontTall = fontPx;
	}
	const unsigned long font = g_voiceHudFontId;
	if (!font) return;
	const int iconW = HudScalePx(28, sc);
	const int gapX = HudScalePx(6, sc);
	const int rowH = (fontPx > HudScalePx(16, sc) ? fontPx : HudScalePx(16, sc)) + HudScalePx(2, sc);
	const int gapY = HudScalePx(2, sc);
	int maxW = 0;
	for (int i = 0; i < n; ++i) {
		const int w = iconW + gapX + SurfTextWFont(font, rows[i].name);
		if (w > maxW) maxW = w;
	}
	const int panelW = maxW;
	const int panelH = n * rowH + (n - 1) * gapY;
	int x = 0, y = 0;
	if (!g_voiceHudAbs) {
		g_voiceHudOffX = (sw - panelW) / 2;
		g_voiceHudOffY = sh / 2 + HudScalePx(36, sc);
		if (g_voiceHudOffX < 0) g_voiceHudOffX = 0;
		if (g_voiceHudOffY < 0) g_voiceHudOffY = 0;
		g_voiceHudAbs = true;
		RequestDeferredSettingsSave(GetTickCount() + 800);
	}
	HudPlaceAbs(sw, sh, panelW, panelH, g_voiceHudOffX, g_voiceHudOffY, &x, &y);
	const int pulse = (int)(now % 840u) / 10;
	for (int i = 0; i < n; ++i) {
		const int cy0 = y + i * (rowH + gapY);
		VoiceHudDrawHorn(x, cy0 + rowH / 2, sc, pulse);
		SurfTextAt(font, x + iconW + gapX, cy0 + (rowH - fontPx) / 2,
			RGB(235, 250, 255), rows[i].name);
	}
}


void ClampVoiceHud() {
	if (g_voiceHudAlign < 0) g_voiceHudAlign = 0;
	if (g_voiceHudAlign > 5) g_voiceHudAlign = 5;
	ClampHudAbsCoord(g_voiceHudAbs, &g_voiceHudOffX, &g_voiceHudOffY, -400, 600);
	HudClampFont(&g_voiceHudFont);
	g_voiceHudScale = HudClampScale(g_voiceHudScale);
	g_voiceHudLayoutFont = g_voiceHudFont;
}


void VoiceHudInvalidateFont() {
	g_voiceHudFontId = 0;
	g_voiceHudFontTall = 0;
}


void VoiceHudNudgeScreen(int dx, int dy) {
	HudNudgeAbs(&g_voiceHudAbs, &g_voiceHudOffX, &g_voiceHudOffY, g_voiceHudAlign, dx, dy);
}


void VoiceHudResetPos() {
	g_voiceHudAbs = false;
	g_voiceHudAlign = 4;
	g_voiceHudOffX = 0;
	g_voiceHudOffY = 0;
	g_voiceHudFont = 16;
	g_voiceHudScale = 100;
	g_voiceHudLayoutFont = 16;
}

void VoiceHudResetForSettingsLoad() {
	g_optVoiceHud = false;
	VoiceHudClear();
	VoiceHudResetPos();
}

static void VoiceHudSettingsLoad(const char* key, const char* value) {
	if (!key || !value) return;
	int v = 0;
	if (!strcmp(key, "voice_hud") && sscanf(value, "%d", &v) == 1)
		g_optVoiceHud = v != 0;
	else if (!strcmp(key, "voice_hud_abs") && sscanf(value, "%d", &v) == 1)
		g_voiceHudAbs = v != 0;
	else if (!strcmp(key, "voice_hud_align") && sscanf(value, "%d", &v) == 1)
		g_voiceHudAlign = v;
	else if (!strcmp(key, "voice_hud_offset_x") && sscanf(value, "%d", &v) == 1)
		g_voiceHudOffX = v;
	else if (!strcmp(key, "voice_hud_offset_y") && sscanf(value, "%d", &v) == 1)
		g_voiceHudOffY = v;
	else if (!strcmp(key, "voice_hud_font") && sscanf(value, "%d", &v) == 1)
		g_voiceHudFont = v;
	else if (!strcmp(key, "voice_hud_scale") && sscanf(value, "%d", &v) == 1)
		g_voiceHudScale = v;
}

bool VoiceHudLoadSetting(const char* line) {
	const char* eq = strchr(line, '=');
	if (!eq || eq <= line) return false;
	char key[64];
	const size_t n = (size_t)(eq - line);
	if (n >= sizeof(key)) return false;
	memcpy(key, line, n);
	key[n] = 0;
	if (strcmp(key, "voice_hud") && strcmp(key, "voice_hud_abs") && strcmp(key, "voice_hud_align")
		&& strcmp(key, "voice_hud_offset_x") && strcmp(key, "voice_hud_offset_y")
		&& strcmp(key, "voice_hud_font") && strcmp(key, "voice_hud_scale"))
		return false;
	VoiceHudSettingsLoad(key, eq + 1);
	return true;
}

static void VoiceHudSettingsSave(FILE* f) {
	if (!f) return;
	fprintf(f,
		"voice_hud=%d\n"
		"voice_hud_abs=%d\n"
		"voice_hud_align=%d\n"
		"voice_hud_offset_x=%d\n"
		"voice_hud_offset_y=%d\n"
		"voice_hud_font=%d\n"
		"voice_hud_scale=%d\n",
		g_optVoiceHud ? 1 : 0,
		g_voiceHudAbs ? 1 : 0,
		g_voiceHudAlign,
		g_voiceHudOffX,
		g_voiceHudOffY,
		g_voiceHudFont,
		g_voiceHudScale);
}
struct VoiceHudSettingsReg {
	VoiceHudSettingsReg() {
		SkeetoSettingsRegister({ "voice_hud", &VoiceHudSettingsSave, &VoiceHudSettingsLoad });
	}
};
static VoiceHudSettingsReg g_voiceHudSettingsReg;
