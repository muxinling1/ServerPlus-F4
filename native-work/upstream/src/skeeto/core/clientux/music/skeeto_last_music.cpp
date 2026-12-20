#include "clientux/music/skeeto_last_music.h"
#include "shared/skeeto_animation_clock.h"
#include "settings/skeeto_settings_save_schedule.h"
#include "bus/helpers/skeeto_surf_helpers.h"

#include "platform/skeeto_background.h"
#include "bus/skeeto_host.h"
#include "bus/helpers/skeeto_memread.h"
#include "platform/skeeto_player_resource.h"
#include "bus/skeeto_proxy_bridge.h"
#include "settings/skeeto_settings_registry.h"

#include <cstdio>
#include <cstring>

bool LastMusicMenuActive();

static bool g_optLastMusic = false;
static bool g_lastMusicAutoStop = true;
static bool g_lastMusicNotice = true, g_lastMusicHudAbs = false;
static int g_lastMusicHudScale = 100, g_lastMusicHudX = 0, g_lastMusicHudY = 120;
static int g_lastMusicAdjustSel = 0; // 0 volume, 1 notice size, 2 notice position
static DWORD g_lastMusicNoticeBorn = 0, g_lastMusicNoticeUntil = 0;
static unsigned long g_lastMusicHudFont = 0;
static int g_lastMusicHudFontTall = 0;
static int g_lastMusicMode = 2, g_lastMusicVolume = 100, g_lastMusicVolumeStep = 5;
static std::atomic_bool g_lastMusicSwap{false};
static std::atomic_bool g_lastMusicEventWanted{false}, g_lastMusicRoundFailed{false}, g_lastMusicReset{false};

LastMusicMenuState LastMusicMenuOptions() {
	return {g_optLastMusic,      g_lastMusicMode,   g_lastMusicVolumeStep, g_lastMusicVolume,
	        g_lastMusicAutoStop, g_lastMusicNotice, g_lastMusicHudScale,   g_lastMusicAdjustSel};
}

void LastMusicBeginMenu() {
	g_lastMusicAdjustSel = 0;
}
int* LastMusicVolumePtr() {
	return &g_lastMusicVolume;
}
void LastMusicResetVolume() {
	g_lastMusicVolume = 100;
	LastMusicAdjustVolume(0);
}

void LastMusicNudgeNotice(int dx, int dy) {
	HudNudgeAbs(&g_lastMusicHudAbs, &g_lastMusicHudX, &g_lastMusicHudY, 4, dx, dy);
}

void LastMusicInvalidateFont() {
	g_lastMusicHudFont = 0;
	g_lastMusicHudFontTall = 0;
}

void LastMusicResetSettings() {
	g_optLastMusic = false;
	g_lastMusicAutoStop = true;
	g_lastMusicNotice = true;
	g_lastMusicHudScale = 100;
	g_lastMusicHudX = 0;
	g_lastMusicHudY = 120;
	g_lastMusicHudAbs = false;
	g_lastMusicAdjustSel = 0;
	g_lastMusicNoticeUntil = 0;
	g_lastMusicMode = 2;
	g_lastMusicVolume = 100;
	g_lastMusicVolumeStep = 5;
}

bool LastMusicLoadSetting(const char* line) {
	int v = 0;
	if (sscanf(line, "last_music_enabled=%d", &v) == 1) {
		g_optLastMusic = v != 0;
		return true;
	}
	if (sscanf(line, "last_music_notice=%d", &v) == 1) {
		g_lastMusicNotice = v != 0;
		return true;
	}
	if (sscanf(line, "last_music_hud_scale=%d", &v) == 1) {
		g_lastMusicHudScale = HudClampScale(v);
		return true;
	}
	if (sscanf(line, "last_music_hud_x=%d", &v) == 1) {
		g_lastMusicHudX = ClampAdd(v, 0, -4096, 7680);
		return true;
	}
	if (sscanf(line, "last_music_hud_y=%d", &v) == 1) {
		g_lastMusicHudY = ClampAdd(v, 0, -4096, 4320);
		return true;
	}
	if (sscanf(line, "last_music_hud_abs=%d", &v) == 1) {
		g_lastMusicHudAbs = v != 0;
		return true;
	}
	if (sscanf(line, "last_music_auto_stop=%d", &v) == 1) {
		g_lastMusicAutoStop = v != 0;
		return true;
	}
	if (sscanf(line, "last_music_mode=%d", &v) == 1) {
		g_lastMusicMode = v >= 0 && v < 5 ? v : 2;
		return true;
	}
	if (sscanf(line, "last_music_volume=%d", &v) == 1) {
		g_lastMusicVolume = v < 0 ? 0 : v > 100 ? 100 : v;
		return true;
	}
	if (sscanf(line, "last_music_volume_step=%d", &v) == 1) {
		g_lastMusicVolumeStep = v == 1 || v == 5 || v == 10 || v == 20 ? v : 5;
		return true;
	}
	return false;
}

void LastMusicSaveSettings(FILE* f) {
	fprintf(f,
	        "last_music_enabled=%d\nlast_music_mode=%d\nlast_music_volume=%d\nlast_music_volume_step=%d\nlast_music_"
	        "auto_stop=%d\nlast_music_notice=%d\nlast_music_hud_scale=%d\nlast_music_hud_x=%d\nlast_music_hud_y=%"
	        "d\nlast_music_hud_abs=%d\n",
	        g_optLastMusic ? 1 : 0, g_lastMusicMode, g_lastMusicVolume, g_lastMusicVolumeStep,
	        g_lastMusicAutoStop ? 1 : 0, g_lastMusicNotice ? 1 : 0, g_lastMusicHudScale, g_lastMusicHudX,
	        g_lastMusicHudY, g_lastMusicHudAbs ? 1 : 0);
}

static void LastMusicSettingsLoad(const char* key, const char* value) {
	if (!key || !key[0] || !value) return;
	if (strncmp(key, "last_music_", 11) != 0) return;
	char line[256];
	const int n = snprintf(line, sizeof(line), "%s=%s", key, value);
	if (n <= 0 || n >= (int)sizeof(line)) return;
	LastMusicLoadSetting(line);
}

struct LastMusicSettingsReg {
	LastMusicSettingsReg() {
		SkeetoSettingsRegister({ "last_music", &LastMusicSaveSettings, &LastMusicSettingsLoad, &LastMusicResetSettings });
	}
};
static LastMusicSettingsReg g_lastMusicSettingsReg;

void LastMusicApplyMenuAction(LastMusicMenuAction action) {
	switch (action) {
	case LastMusicMenuAction::ToggleEnabled:
		g_optLastMusic = !g_optLastMusic;
		break;
	case LastMusicMenuAction::CycleMode:
		g_lastMusicMode = (g_lastMusicMode + 1) % 5;
		break;
	case LastMusicMenuAction::AdjustVolume:
		g_lastMusicAdjustSel = 0;
		LastMusicAdjustVolume(0);
		break;
	case LastMusicMenuAction::CycleVolumeStep: {
		const int steps[] = {1, 5, 10, 20};
		int index = 0;
		for (int i = 0; i < 4; ++i)
			if (steps[i] == g_lastMusicVolumeStep) index = i;
		g_lastMusicVolumeStep = steps[(index + 1) % 4];
		break;
	}
	case LastMusicMenuAction::RescanTrack:
		SkeetoLastMusicReload();
		break;
	case LastMusicMenuAction::ToggleAutoStop:
		g_lastMusicAutoStop = !g_lastMusicAutoStop;
		break;
	case LastMusicMenuAction::ToggleNotice:
		g_lastMusicNotice = !g_lastMusicNotice;
		if (!g_lastMusicNotice) g_lastMusicNoticeUntil = 0;
		break;
	case LastMusicMenuAction::SelectNoticeSize:
		g_lastMusicAdjustSel = 1;
		break;
	case LastMusicMenuAction::SelectNoticePosition:
		if (g_lastMusicAdjustSel == 2) {
			g_lastMusicHudAbs = false;
			g_lastMusicHudX = 0;
			g_lastMusicHudY = 120;
		}
		g_lastMusicAdjustSel = 2;
		break;
	}
}

// Event and connection edges only publish state. Paint owns the sample and the trigger edge.
void LastMusicRequestReset() {
	g_lastMusicReset.store(true, std::memory_order_release);
	g_lastMusicRoundFailed.store(false, std::memory_order_release);
}

void LastMusicOnLevelInit() {
	g_lastMusicRoundFailed.store(false, std::memory_order_release);
	g_lastMusicReset.store(true, std::memory_order_release);
}

void LastMusicOnEvent(const char* n) {
	if (n && (!strcmp(n, "round_start") || !strcmp(n, "game_newmap") || !strcmp(n, "map_transition")))
		LastMusicRequestReset();
	else if (n && g_lastMusicEventWanted.load(std::memory_order_acquire) &&
	         (!strcmp(n, "player_bot_replace") || !strcmp(n, "bot_player_replace")))
		g_lastMusicSwap.store(true, std::memory_order_release);
	else if (n && !strcmp(n, "mission_lost") && g_lastMusicEventWanted.load(std::memory_order_acquire))
		g_lastMusicRoundFailed.store(true, std::memory_order_release);
}

static bool LastMusicShouldPlay(int mode, int total, int alive, int standing, bool selfAlive, bool selfStanding,
                                bool failed) {
	if (total < 2 || alive < 0 || standing < 0 || standing > alive || alive > total) return false;
	switch (mode) {
	case 0:
		return failed || alive == 0;
	case 1:
		return alive == 1;
	case 2:
		return standing == 1;
	case 3:
		return alive == 1 && selfAlive;
	case 4:
		return standing == 1 && selfStanding;
	default:
		return false;
	}
}
const wchar_t* LastMusicModeName(int mode) {
	static const UiTextEntry names[] = {{UiId::LastMusicWipe, L"团灭后"},
	                                    {UiId::LastMusicOneAlive, L"仅一人存活"},
	                                    {UiId::LastMusicOneStanding, L"仅一人未倒地"},
	                                    {UiId::LastMusicSelfAlive, L"仅自己存活"},
	                                    {UiId::LastMusicSelfStanding, L"仅自己未倒地"}};
	const auto& name = names[mode >= 0 && mode < 5 ? mode : 2];
	return UiText(name.id, name.chinese);
}
void LastMusicAdjustVolume(int delta) {
	g_lastMusicVolume = ClampAdd(g_lastMusicVolume, delta, 0, 100);
	AudioMixerPushConVars();
	RequestDeferredSettingsSave(GetTickCount() + 400);
	MenuMarkDirty();
}
void LastMusicAdjustSelected(int direction) {
	if (g_lastMusicAdjustSel == 1) {
		g_lastMusicHudScale = HudClampScale(g_lastMusicHudScale + direction * kHudScaleStep);
		SaveSettings();
		MenuMarkDirty();
	} else if (g_lastMusicAdjustSel == 0)
		LastMusicAdjustVolume(direction * g_lastMusicVolumeStep);
}
bool LastMusicNoticeWanted() {
	if (!g_optLastMusic || !g_lastMusicNotice || !SkeetoFeaturesOn()) return false;
	const bool preview = LastMusicMenuActive() && g_lastMusicAdjustSel != 0;
	return preview || (g_lastMusicNoticeUntil && (LONG)(GetTickCount() - g_lastMusicNoticeUntil) < 0);
}
void LastMusicNoticePaint() {
	if (!LastMusicNoticeWanted()) return;
	if (!g_run.load(std::memory_order_relaxed) || !g_engine || !g_paintInGame.load(std::memory_order_relaxed) ||
	    g_paintLoading.load(std::memory_order_relaxed))
		return;
	const bool preview = LastMusicMenuActive() && g_lastMusicAdjustSel != 0;
	int alpha = 255;
	if (!preview) {
		alpha = SkeetoNoticeAlpha(SkeetoAnimationMs() - g_lastMusicNoticeBorn, 5000u);
		if (alpha < 12) return;
	}
	if (!MenuEnsureSurf()) return;
	static unsigned long measuredFont = 0;
	static const wchar_t* measuredText = nullptr;
	static int textW = 0;
	const int sc = HudClampScale(g_lastMusicHudScale), want = HudFontPx(MulDiv(22, sc, 100));
	if (!g_lastMusicHudFont || g_lastMusicHudFontTall != want) {
		static SurfOwnedHudFont musicFont;
		unsigned long font = SurfAcquireOwnedHudFont(musicFont, want, 900, kFontFlagAntiAlias | kFontFlagDropShadow | kFontFlagOutline);
		if (font) {
			g_lastMusicHudFont = font;
			g_lastMusicHudFontTall = want;
			measuredFont = 0;
		}
	}
	if (!g_lastMusicHudFont) return;
	const wchar_t* text = UiText(UiId::LastMusicNoticeText, L"会赢吗？");
	// Cache measured static text until font or language changes.
	if (measuredFont != g_lastMusicHudFont || measuredText != text) {
		textW = SurfTextWFont(g_lastMusicHudFont, text);
		measuredFont = g_lastMusicHudFont;
		measuredText = text;
	}
	const int stripe = HudScalePx(4, sc), padX = HudScalePx(14, sc), padY = HudScalePx(8, sc);
	const int inner = textW < HudScalePx(72, sc) ? HudScalePx(72, sc) : textW;
	const int panelW = stripe + padX * 2 + inner, panelH = padY * 2 + g_lastMusicHudFontTall + 2;
	int sw = 0, sh = 0, x = 0, y = 0;
	if (!SurfGetScreenSize(&sw, &sh)) return;
	HudFinalizePos(&g_lastMusicHudAbs, &g_lastMusicHudX, &g_lastMusicHudY, 4, sw, sh, panelW, panelH, &x, &y);
	const COLORREF accent = RGB(64, 144, 255);
	HudPanelShadow(x, y, panelW, panelH);
	SurfColor(8, 16, 32, alpha * 105 / 255);
	SurfFill(x, y, x + panelW, y + panelH);
	SurfColor(255, 255, 255, alpha * 14 / 255);
	SurfFill(x + stripe + 1, y + 1, x + panelW - 1, y + 2);
	SurfColor(64, 144, 255, alpha * 235 / 255);
	SurfFill(x, y, x + stripe, y + panelH);
	HudCornerBrackets(x, y, panelW, panelH, 8, accent, alpha * 150 / 255);
	SurfTextAt(g_lastMusicHudFont, x + stripe + padX + (inner - textW) / 2, y + padY, RGB(218, 236, 255), text);
	if (preview) {
		SurfColor(64, 144, 255, alpha * 130 / 255);
		SurfOutline(x, y, x + panelW, y + panelH);
	}
}

// Only read the actual NetVar bytes. Heap objects may span several readable
// VirtualQuery regions; a region boundary is not an entity allocation boundary.
// Paint-owned, at most two regions for a field of at most four bytes.
static bool LastMusicReadField(const void* entity, int offset, void* value, size_t bytes) {
	if (!entity || !value || offset < 0 || offset > 0x4000 || !bytes || bytes > sizeof(int)) return false;
	const uintptr_t base = (uintptr_t)entity;
	if (base > UINTPTR_MAX - (uintptr_t)offset) return false;
	const uintptr_t address = base + (uintptr_t)offset;
	if (address > UINTPTR_MAX - bytes) return false;
	return skmem::Copy(value, (const void*)address, bytes);
}
static bool LastMusicRoster(int* total, int* alive, int* standing, bool* selfAlive, bool* selfStanding) {
	*total = *alive = *standing = 0;
	*selfAlive = *selfStanding = false;
	if (g_offHanging < 0 || g_offHanging > 0x4000) return false;
	const int local = EngLocal();
	void* pr = TabPrFindResource();
	const bool usePr = pr && TabPrHasField(TabPrField::Team) && TabPrHasField(TabPrField::Alive) &&
	                   TabPrHasField(TabPrField::Incapacitated);
	if (usePr) {
		for (int i = 1; i <= 32; ++i) {
			PlayerInfo info{};
			if (!EngPlayerInfo(i, &info) || !info.name[0]) continue;
			int team = 0, aliveV = 0, incapV = 0;
			if (!TabPrRead(pr, TabPrField::Team, i, &team)) return false;
			if (team != 2) continue;
			if (!TabPrRead(pr, TabPrField::Alive, i, &aliveV)) return false;
			if (!TabPrRead(pr, TabPrField::Incapacitated, i, &incapV)) return false;
			uint8_t hanging = 0;
			void* e = EntGet(i);
			if (e && EntReadable(e)) {
				if (!LastMusicReadField(e, g_offHanging, &hanging, sizeof(hanging))) hanging = 0;
			}
			++*total;
			const bool living = aliveV != 0;
			const bool up = living && incapV == 0 && hanging == 0;
			if (living) ++*alive;
			if (up) ++*standing;
			if (i == local) {
				*selfAlive = living;
				*selfStanding = up;
			}
		}
		return true;
	}
	if (g_offTeam < 0 || g_offTeam > 0x4000 || g_offLifeState < 0 || g_offLifeState > 0x4000 ||
	    g_offIsIncapacitated < 0 || g_offIsIncapacitated > 0x4000)
		return false;
	for (int i = 1; i <= 32; ++i) {
		void* e = EntGet(i);
		if (!e) continue;
		PlayerInfo info{};
		if (!EngPlayerInfo(i, &info) || !info.name[0]) continue;
		int team = 0;
		if (!LastMusicReadField(e, g_offTeam, &team, sizeof(team))) return false;
		if (team != 2) continue;
		uint8_t life = 0, incap = 0, hanging = 0;
		if (!LastMusicReadField(e, g_offLifeState, &life, sizeof(life)) ||
		    !LastMusicReadField(e, g_offIsIncapacitated, &incap, sizeof(incap)) ||
		    !LastMusicReadField(e, g_offHanging, &hanging, sizeof(hanging)))
			return false;
		++*total;
		const bool living = life == 0;
		const bool up = living && !incap && !hanging;
		if (living) ++*alive;
		if (up) ++*standing;
		if (i == local) {
			*selfAlive = living;
			*selfStanding = up;
		}
	}
	return true;
}
void LastMusicPaintPump() {
	const bool feature = g_optLastMusic && SkeetoFeaturesOn();
	const bool menu = LastMusicMenuActive();
	static bool wantedBefore = false, conditionBefore = false;
	static bool swapDeferred = false;
	static DWORD sampleAt = 0, settleUntil = 0;
	static int stateBefore = -2, pendingMode = -1;
	static unsigned seenStart = 0;
	const bool wanted = feature || menu;
	if (!wanted && !wantedBefore) {
		g_lastMusicNoticeUntil = 0;
		return;
	}
	const DWORD now = GetTickCount();
	SkeetoLastMusicConfigure(wanted, g_lastMusicVolume);
	if (wanted != wantedBefore) {
		sampleAt = 0;
		settleUntil = now + 500;
		conditionBefore = false;
		pendingMode = -1;
		g_lastMusicRoundFailed = false;
		wantedBefore = wanted;
	}
	g_lastMusicEventWanted.store(feature, std::memory_order_release);
	const bool reset = g_lastMusicReset.exchange(false, std::memory_order_acq_rel);
	const bool inGame = feature && g_ready.load(std::memory_order_acquire) &&
	                    g_paintInGame.load(std::memory_order_relaxed) &&
	                    !g_paintLoading.load(std::memory_order_relaxed);
	if (reset || !inGame) {
		swapDeferred = false;
		SkeetoLastMusicSetActive(false);
		g_lastMusicNoticeUntil = 0;
		conditionBefore = false;
		pendingMode = -1;
		sampleAt = 0;
		settleUntil = now + 1000;
		if (!inGame) g_lastMusicRoundFailed = false;
	}
	const unsigned started = SkeetoLastMusicStartedGeneration();
	if (started != seenStart) {
		seenStart = started;
		if (started && inGame && !reset && g_lastMusicNotice) {
			g_lastMusicNoticeBorn = SkeetoAnimationMs();
			g_lastMusicNoticeUntil = now + 5000;
		}
	}
	if (!g_lastMusicNotice || (g_lastMusicNoticeUntil && (LONG)(now - g_lastMusicNoticeUntil) >= 0))
		g_lastMusicNoticeUntil = 0;
	SkeetoLastMusicResourcePump(!g_paintLoading.load(std::memory_order_relaxed));
	const int state = SkeetoLastMusicState();
	if (menu && state != stateBefore) {
		stateBefore = state;
		MenuMarkDirty();
	}
	// A handoff can arrive before or after the first partial roster.
	// Infected bots also emit these events. Defer at most once per decision,
	// including its confirmation sample, so repeated swaps cannot starve it.
	if (g_lastMusicSwap.exchange(false, std::memory_order_acq_rel) && inGame && !reset && !swapDeferred) {
		swapDeferred = true;
		pendingMode = -1;
		sampleAt = now + 1000;
	}
	if (!inGame || (LONG)(now - settleUntil) < 0 || (sampleAt && (LONG)(now - sampleAt) < 0)) return;
	sampleAt = now + 1000;
	int total = 0, alive = 0, standing = 0;
	bool selfAlive = false, selfStanding = false;
	const bool valid = LastMusicRoster(&total, &alive, &standing, &selfAlive, &selfStanding);
	if (!valid) {
		swapDeferred = false;
		pendingMode = -1;
		return;
	}
	const bool failed = g_lastMusicRoundFailed.load(std::memory_order_acquire);
	const bool condition = LastMusicShouldPlay(g_lastMusicMode, total, alive, standing, selfAlive, selfStanding, failed);
	// Confirm both edges, including when the replacement event is late or missing.
	if (condition != conditionBefore && pendingMode != g_lastMusicMode &&
	    !(g_lastMusicMode == 0 && failed && condition)) {
		pendingMode = g_lastMusicMode;
		sampleAt = now + 350;
		return;
	}
	swapDeferred = false;
	pendingMode = -1;
	if (condition && !conditionBefore)
		SkeetoLastMusicSetActive(true);
	else if (!condition && g_lastMusicAutoStop)
		SkeetoLastMusicSetActive(false);
	conditionBefore = condition;
}
