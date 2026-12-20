#include "hud/ammo/skeeto_weapon_capacity.h"
#include "shared/skeeto_animation_clock.h"
#include "clientux/system/skeeto_screenfade.h"
#include "clientux/system/skeeto_netvars.h"
#include "clientux/system/skeeto_screenfade_externs.h"
#include "bus/skeeto_proxy_bridge.h"
#include "hud/satellite/skeeto_hud.h"
#include "bus/skeeto_host.h"
#include "bus/helpers/skeeto_memread.h"
#include "shared/skeeto_runtime.h"
#include "shared/skeeto_ui_text.h"
#include <Windows.h>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdint>

bool ClientUxWeaponLowAmmoExcluded(const char* cn) {
	if (!cn || !cn[0]) return true;
	if (strstr(cn, "minigun") || strstr(cn, "Minigun") || strstr(cn, "mounted"))
		return true;
	if (strstr(cn, "chainsaw") || strstr(cn, "Chainsaw"))
		return true;
	if (strstr(cn, "grenade_launcher") || strstr(cn, "GrenadeLauncher"))
		return true;
	return false;
}

struct ClientUxScreenFade {
	bool active = false;
	int kind = 0; // 1=low-health red, 2=heal green
	DWORD startMs = 0;
	DWORD durationMs = 0;
	int r = 0, g = 0, b = 0;
	int alpha0 = 0;
};

static ClientUxScreenFade g_clientUxFade{};
static bool g_clientUxHealthArmed39 = true;
static bool g_clientUxHealthArmedIncap72 = true;
static bool g_clientUxHealthHadSample = false;
static bool g_clientUxHealthWasIncap = false;
static DWORD g_clientUxHealthSampleAt = 0;

void ClientUxClearScreenFade() {
	g_clientUxFade = {};
}

void ClientUxScreenFadeTrigger(int kind, int r, int g, int b, int alpha, DWORD durationMs) {
	if (alpha < 1 || durationMs < 1) return;
	g_clientUxFade.active = true;
	g_clientUxFade.kind = kind;
	g_clientUxFade.startMs = SkeetoAnimationMs();
	g_clientUxFade.durationMs = durationMs;
	g_clientUxFade.r = r;
	g_clientUxFade.g = g;
	g_clientUxFade.b = b;
	g_clientUxFade.alpha0 = alpha;
}

void ClientUxResetHealthCueArms() {
	g_clientUxHealthArmed39 = true;
	g_clientUxHealthArmedIncap72 = true;
	g_clientUxHealthHadSample = false;
	g_clientUxHealthWasIncap = false;
	g_clientUxHealthSampleAt = 0;
}

void ClientUxClearScreenFadeKind(int kind) {
	if (g_clientUxFade.active && g_clientUxFade.kind == kind)
		g_clientUxFade = {};
}

bool ClientUxScreenFadePending() {
	return g_clientUxFade.active
		&& ((g_clientUxFade.kind == 1 && g_optClientLowHealthCue)
			|| (g_clientUxFade.kind == 2 && g_optClientHealFade)
			|| (g_clientUxFade.kind == 3 && g_optParry && g_optParryWhiteFlash));
}

bool ClientUxLocalHealthCueEligible(void* e) {
	if (!EntReadable(e)) return false;
	if (g_offObserverMode >= 0 && g_offObserverMode <= 0x4000) {
		int* po = (int*)((uint8_t*)e + g_offObserverMode);
		if (PtrCommitted(po) && *po != 0) return false;
	}
	if (g_offLifeState >= 0 && g_offLifeState <= 0x4000) {
		const uint8_t life = *(uint8_t*)((uint8_t*)e + g_offLifeState);
		if (life != 0) return false;
	}
	if (g_offTeam >= 0 && g_offTeam <= 0x4000) {
		int* pt = (int*)((uint8_t*)e + g_offTeam);
		if (PtrCommitted(pt) && *pt != 2) return false;
	}
	return true;
}

void ClientUxHealthCueOnIdleSwap() {
	g_clientUxFade.active = false;
	g_clientUxHealthHadSample = false;
	// Do not re-arm the 39% threshold: idle takeover is not healing; re-arming retriggers red screen.
}

void ClientUxPaintScreenFade() {
	if (!g_clientUxFade.active) return;
	if ((g_clientUxFade.kind == 1 && !g_optClientLowHealthCue)
		|| (g_clientUxFade.kind == 2 && !g_optClientHealFade)
		|| (g_clientUxFade.kind == 3 && (!g_optParry || !g_optParryWhiteFlash))
		|| (g_clientUxFade.kind != 1 && g_clientUxFade.kind != 2 && g_clientUxFade.kind != 3)) {
		g_clientUxFade = {};
		return;
	}

	if (!SkeetoFeaturesOn() || !MenuEnsureSurf()) return;
	const DWORD now = SkeetoAnimationMs();
	const DWORD elapsed = now - g_clientUxFade.startMs;
	if (elapsed >= g_clientUxFade.durationMs) {
		g_clientUxFade.active = false;
		return;
	}
	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh) || sw < 1 || sh < 1) return;
	// Parry holds full white for its own duration. Low-health and heal cues fade out.
	int alpha = g_clientUxFade.alpha0;
	if (g_clientUxFade.kind != 3)
		alpha = (int)((long long)g_clientUxFade.alpha0
			* (long long)(g_clientUxFade.durationMs - elapsed) / (long long)g_clientUxFade.durationMs);
	if (alpha < 1) return;
	SurfColor(g_clientUxFade.r, g_clientUxFade.g, g_clientUxFade.b, alpha);
	SurfFill(0, 0, sw, sh);
}

bool ClientUxReadLocalHealth(int* hpOut, int* tempHpOut, int* maxHpOut, bool* incapOut) {
	if (hpOut) *hpOut = 0;
	if (tempHpOut) *tempHpOut = 0;
	if (maxHpOut) *maxHpOut = 100;
	if (incapOut) *incapOut = false;
	if (!g_engine || !EngInGame()) return false;
	const int local = EngLocal();
	if (local <= 0) return false;
	void* e = EntGet(local);
	if (!EntReadable(e)) return false;
	int hp = 0, maxHp = 100;
	bool incap = false;
	if (g_offHealth >= 0 && g_offHealth <= 0x4000) {
		int* ph = (int*)((uint8_t*)e + g_offHealth);
		if (PtrCommitted(ph)) hp = *ph;
	}
	if (g_offMaxHealth >= 0 && g_offMaxHealth <= 0x4000) {
		int* pm = (int*)((uint8_t*)e + g_offMaxHealth);
		if (PtrCommitted(pm) && *pm > 0 && *pm <= 1000) maxHp = *pm;
	}
	const int tempHp = ClientReadTempHealth(e, hp);
	if (g_offIsIncapacitated >= 0 && g_offIsIncapacitated <= 0x4000) {
		unsigned char* pi = (unsigned char*)((uint8_t*)e + g_offIsIncapacitated);
		if (PtrCommitted(pi)) incap = (*pi != 0);
	}
	if (hpOut) *hpOut = hp;
	if (tempHpOut) *tempHpOut = tempHp;
	if (maxHpOut) *maxHpOut = maxHp;
	if (incapOut) *incapOut = incap;
	return true;
}

int ClientUxHealthPct(int hp, int tempHp, int maxHp, bool incap) {
	const int total = hp + tempHp;
	int cap = incap ? 300 : (maxHp > 0 ? maxHp : 100);
	if (cap < 1) cap = 100;
	if (total <= 0) return 0;
	return total * 100 / cap;
}

void ClientUxHealthCuePaintTick() {
	if (!g_optClientLowHealthCue || !SkeetoFeaturesOn()) return;
	if (!g_engine || !EngInGame() || EngDrawingLoading()) return;
	const DWORD now = GetTickCount();
	// Threshold/fade state does not need monitor-refresh-rate sampling. 50 ms is
	// far below the visual cue duration while avoiding repeated entity/property
	// reads at 144–240 Hz.
	if (g_clientUxHealthSampleAt && now - g_clientUxHealthSampleAt < 50u) return;
	g_clientUxHealthSampleAt = now;
	const int local = EngLocal();
	if (local <= 0) return;
	void* e = EntGet(local);
	if (!ClientUxLocalHealthCueEligible(e)) return;
	int hp = 0, tempHp = 0, maxHp = 100;
	bool incap = false;
	if (!ClientUxReadLocalHealth(&hp, &tempHp, &maxHp, &incap)) return;
	if (hp <= 0 && tempHp <= 0 && !incap) return;
	const bool justRevived = g_clientUxHealthHadSample && g_clientUxHealthWasIncap && !incap;
	g_clientUxHealthHadSample = true;
	g_clientUxHealthWasIncap = incap;
	// A teammate revive normally returns the survivor at 30 HP. This is a state
	// transition, not fresh damage crossing 39%, so keep the standing cue disarmed.
	if (justRevived)
		g_clientUxHealthArmed39 = false;
	const int total = hp + tempHp;
	if (incap) {
		if (total > 72) g_clientUxHealthArmedIncap72 = true;
		if (total <= 72 && g_clientUxHealthArmedIncap72) {
			g_clientUxHealthArmedIncap72 = false;
			ClientUxScreenFadeTrigger(1, 255, 0, 0, 96, 1000);
		}
		return;
	}
	const int pct = ClientUxHealthPct(hp, tempHp, maxHp, false);
	if (pct > 41)
		g_clientUxHealthArmed39 = true;
	if (pct <= 39 && g_clientUxHealthArmed39) {
		g_clientUxHealthArmed39 = false;
		ClientUxScreenFadeTrigger(1, 255, 0, 0, 96, 1000);
	}
}

void ClientUxOnHealFadeEvent(void* ev) {
	if (!g_optClientHealFade || !SkeetoFeaturesOn() || !ev) return;
	const int uid = EvInt(ev, "userid");
	if (g_localUserId > 0 && uid > 0 && uid != g_localUserId) return;
	ClientUxScreenFadeTrigger(2, 0, 255, 0, 35, 500);
}

const char* ClientUxDryfireSoundForKind(int kind) {
	switch (kind) {
	case TW_Pistol:
	case TW_Magnum:
		return "emsc/dryfire_pistol.mp3";
	case TW_Smg:
	case TW_SmgS:
	case TW_Mp5:
		return "emsc/dryfire_smg.mp3";
	default:
		if (TeamHudIsGun(kind)) return "emsc/dryfire_rifle.mp3";
		return nullptr;
	}
}

void ClientUxPlayGamesound(const char* path) {
	if (!path || !path[0] || !SkeetoFeaturesOn()) return;
	static DWORD s_lastAt = 0;
	const DWORD now = GetTickCount();
	if (s_lastAt && now - s_lastAt < 30) return;
	s_lastAt = now;
	// Full scale here. The category hook applies the ammo-cue slider once.
	const float vol = 1.f;
	if (EngEmitLocalSfxBus(path, vol, SfxEmitBus::ClientUx)) return;
	UnlockOverlayCommand();
	char cmd[96]{};
	snprintf(cmd, sizeof(cmd), "playgamesound %s", path);
	EngClientCmd(cmd);
}

struct ClientUxDelayedSfx {
	DWORD playAt = 0;
	int kind = 0; // 1=shell impact, 2=reload clank
	char path[128]{};
};
static ClientUxDelayedSfx g_clientUxDelayedSfx[12]{};
static int g_clientUxDelayedSfxN = 0;

void ClientUxPlayGamesoundUnthrottled(const char* path, float vol) {
	if (!path || !path[0] || !SkeetoFeaturesOn()) return;
	if (vol < 0.f) vol = g_optSfxVol > 0 ? (float)g_optSfxVol / 100.f : 1.f;
	if (vol < 0.f) vol = 0.f;
	if (vol > 1.f) vol = 1.f;
	if (EngEmitLocalSfxBus(path, vol, SfxEmitBus::ClientUx)) return;
	UnlockOverlayCommand();
	char cmd[160]{};
	snprintf(cmd, sizeof(cmd), "playgamesound %s", path);
	EngClientCmd(cmd);
}

void ClientUxQueueDelayedSfx(int kind, const char* path, float delaySec) {
	if (!path || !path[0] || delaySec < 0.f || g_clientUxDelayedSfxN >= 12) return;
	auto& e = g_clientUxDelayedSfx[g_clientUxDelayedSfxN++];
	e.playAt = GetTickCount() + (DWORD)(delaySec * 1000.f + 0.5f);
	e.kind = kind;
	strncpy(e.path, path, 127);
	e.path[127] = 0;
}

void ClientUxClearDelayedSfx() {
	g_clientUxDelayedSfxN = 0;
}

void ClientUxClearDelayedSfxKind(int kind) {
	int w = 0;
	for (int r = 0; r < g_clientUxDelayedSfxN; ++r) {
		if (g_clientUxDelayedSfx[r].kind == kind) continue;
		if (w != r) g_clientUxDelayedSfx[w] = g_clientUxDelayedSfx[r];
		++w;
	}
	g_clientUxDelayedSfxN = w;
}

bool ClientUxDelayedSfxPending() {
	return g_clientUxDelayedSfxN > 0;
}

void ClientUxPumpDelayedSfx() {
	if (g_clientUxDelayedSfxN <= 0) return;
	const DWORD now = GetTickCount();
	int w = 0;
	for (int r = 0; r < g_clientUxDelayedSfxN; ++r) {
		const bool enabled = (g_clientUxDelayedSfx[r].kind == 1 && g_optClientShellImpact)
			|| (g_clientUxDelayedSfx[r].kind == 2 && g_optClientClankReload);
		if (!enabled) continue;
		if (now >= g_clientUxDelayedSfx[r].playAt) {
			const float vol = g_clientUxDelayedSfx[r].kind == 2 ? 1.f : -1.f;
			ClientUxPlayGamesoundUnthrottled(g_clientUxDelayedSfx[r].path, vol);
		} else {
			if (w != r) g_clientUxDelayedSfx[w] = g_clientUxDelayedSfx[r];
			++w;
		}
	}
	g_clientUxDelayedSfxN = w;
}

int ClientUxRandIndex(int count) {
	if (count <= 1) return 1;
	return (int)((GetTickCount() / 17) % (unsigned)count) + 1;
}

void ClientUxQueueSisShell(int shellKind, float delaySec) {
	const int idx = ClientUxRandIndex(5);
	char path[64]{};
	switch (shellKind) {
	case 0: snprintf(path, sizeof(path), "sis/pistol_shell%d.mp3", idx); break;
	case 1: snprintf(path, sizeof(path), "sis/shell%d.mp3", idx); break;
	case 2: snprintf(path, sizeof(path), "sis/shotgun_shell%d.mp3", idx); break;
	default: return;
	}
	ClientUxQueueDelayedSfx(1, path, delaySec);
}

bool ClientUxShellImpactParamsForKind(int kind, int* shellKindOut, float* delayOut) {
	if (!TeamHudIsGun(kind)) return false;
	if (kind == TW_Saw || kind == TW_GL) return false;
	int shellKind = 1;
	float delay = 0.4f;
	switch (kind) {
	case TW_Pistol:
	case TW_Magnum:
	case TW_Smg:
	case TW_SmgS:
	case TW_Mp5:
		shellKind = 0;
		break;
	case TW_Pump:
	case TW_Chrome:
		shellKind = 2;
		delay = 0.75f;
		break;
	case TW_Auto:
	case TW_Spas:
		shellKind = 2;
		break;
	case TW_Scout:
	case TW_Awp:
		delay = 1.f;
		break;
	default:
		break;
	}
	if (shellKindOut) *shellKindOut = shellKind;
	if (delayOut) *delayOut = delay;
	return true;
}

void ClientUxQueueClankMag(const char* subPath, const char* base, int count, float delaySec) {
	if (!subPath || !base || count <= 0) return;
	const int idx = ClientUxRandIndex(count);
	char path[128]{};
	snprintf(path, sizeof(path), "weapons/spent_mags/%s/%s%d.wav", subPath, base, idx);
	ClientUxQueueDelayedSfx(2, path, delaySec);
}

void ClientUxOnWeaponReloadClank(void* ev) {
	if (!g_optClientClankReload || !SkeetoFeaturesOn() || !ev) return;
	const int uid = EvInt(ev, "userid");
	if (g_localUserId > 0 && uid > 0 && uid != g_localUserId) return;
	if (!g_engine || !EngInGame()) return;
	const int local = EngLocal();
	if (local <= 0) return;
	void* me = EntGet(local);
	if (!EntReadable(me) || g_offActiveWeapon < 0 || g_offActiveWeapon > 0x4000) return;
	const int h = *(int*)((uint8_t*)me + g_offActiveWeapon);
	if (h == -1 || h == 0) return;
	const int wepIdx = EntIndexFromHandle(h);
	if (wepIdx <= 0) return;
	if (!EntNetworkable(wepIdx) || !EntReadable(EntGet(wepIdx))) return;
	const char* cn = EntNetClassName(wepIdx);
	const int kind = TeamHudWepKindCorrected(wepIdx, cn);
	switch (kind) {
	case TW_Pistol:
		ClientUxQueueClankMag("handguns", "generic_mag", 8, 0.5f);
		break;
	case TW_Magnum:
		ClientUxQueueClankMag("handguns", "deagle_mag", 5, 0.5f);
		break;
	case TW_Smg:
		ClientUxQueueClankMag("sub_machineguns", "uzi_mag", 5, 0.5f);
		break;
	case TW_SmgS:
		ClientUxQueueClankMag("sub_machineguns", "mac_mag", 5, 0.54f);
		break;
	case TW_Mp5:
		ClientUxQueueClankMag("sub_machineguns", "mp5_mag", 5, 1.3f);
		break;
	case TW_Ak:
		ClientUxQueueClankMag("assault_rifles", "ak_mag", 5, 0.5f);
		break;
	case TW_M16:
		ClientUxQueueClankMag("assault_rifles", "m16_mag", 5, 0.5f);
		break;
	case TW_Scar:
		ClientUxQueueClankMag("assault_rifles", "scar_mag", 5, 0.6f);
		break;
	case TW_Sg:
		ClientUxQueueClankMag("assault_rifles", "sg552_mag", 5, 0.5f);
		break;
	case TW_Hunt:
		ClientUxQueueClankMag("sniper_rifles", "mini14_mag", 5, 1.f);
		break;
	case TW_Mil:
		ClientUxQueueClankMag("sniper_rifles", "g3sg_mag", 5, 1.4f);
		break;
	case TW_Scout:
		ClientUxQueueClankMag("sniper_rifles", "scout_mag", 5, 0.7f);
		break;
	case TW_Awp:
		ClientUxQueueClankMag("sniper_rifles", "awp_mag", 5, 0.8f);
		break;
	case TW_GL:
		ClientUxQueueClankMag("grenade_launcher", "m79_shell", 4, 0.8f);
		break;
	case TW_M60:
		ClientUxQueueClankMag("light_machinegun", "m60_box", 5, 0.9f);
		break;
	default:
		break;
	}
}


void ClientUxPlayLowAmmoClick() {
	if (!SkeetoFeaturesOn() || !g_optClientLowAmmoSound) return;
	ClientUxPlayGamesound("lasc/click.mp3");
}

static bool ClientUxLowAmmoShouldClick(int wepIdx, int clipAfterShot) {
	if (wepIdx <= 0 || clipAfterShot <= 0) return false;
	const int maxClip = WepClipCapResolve(wepIdx);
	if (maxClip <= 0) return false;
	int lowCap = (maxClip * 20 + 99) / 100;
	if (lowCap < 3) lowCap = 3;
	return clipAfterShot <= lowCap;
}

bool ClientUxWeaponInReload(int wepIdx) {
	if (wepIdx <= 0 || g_offInReload < 0 || g_offInReload > 0x4000) return false;
	void* wep = EntGet(wepIdx);
	if (!EntReadable(wep)) return false;
	uint8_t* b = (uint8_t*)wep;
	if (!PtrCommitted(b + g_offInReload)) return false;
	return (*(unsigned char*)(b + g_offInReload) != 0);
}

static const char* GunFeelFallbackSample() {
	return "weapons/rifle/gunfire/rifle_fire_1.wav";
}

static void GunFeelEmitLayer(const char* sample) {
	if (!sample || !sample[0] || g_gunFeelGain <= 0) return;
	static const int kPitch[] = { 168, 45, 78, 210 };
	const int preset = g_gunFeelPreset >= 0 && g_gunFeelPreset <= 3 ? g_gunFeelPreset : 0;
	float vol = g_gunFeelGain / 100.f;
	if (vol > 1.f) vol = 1.f;
	if (g_optGunReverb) vol *= 0.75f;
	EngEmitLocalSfxBus(sample, vol, SfxEmitBus::ClientUx, kPitch[preset]);
	if (preset == 2) {
		strncpy(g_gunFeelTail, sample, sizeof(g_gunFeelTail) - 1);
		g_gunFeelTail[sizeof(g_gunFeelTail) - 1] = 0;
		g_gunFeelTailPitch = 58;
		g_gunFeelTailVol = vol * 0.55f;
		g_gunFeelTailAt = GetTickCount() + 90;
	}
}

static void GunFeelPump() {
	if (!g_optGunFeel || g_optClientDspLock || g_optPauseSampling || !SkeetoFeaturesOn()
		|| !EngInGame() || EngDrawingLoading()) {
		GunFeelStop();
		return;
	}
	const DWORD now = GetTickCount();
	if (g_gunFeelTailAt && (LONG)(now - g_gunFeelTailAt) >= 0) {
		char tail[160]{};
		strncpy(tail, g_gunFeelTail, sizeof(tail) - 1);
		const int pitch = g_gunFeelTailPitch;
		const float vol = g_gunFeelTailVol;
		g_gunFeelTailAt = 0;
		g_gunFeelTail[0] = 0;
		if (tail[0] && vol > 0.f)
			EngEmitLocalSfxBus(tail, vol, SfxEmitBus::ClientUx, pitch);
	}
	if (!g_gunFeelWaitUntil) return;
	char noted[160]{};
	DWORD at = 0;
	if (GunFeelCopyNoted(noted, (int)sizeof(noted), &at)
		&& (LONG)(at - g_gunFeelWaitSince) >= 0
		&& (LONG)(now - at) <= 120) {
		g_gunFeelWaitUntil = 0;
		GunFeelEmitLayer(noted);
		return;
	}
	if ((LONG)(now - g_gunFeelWaitUntil) >= 0) {
		g_gunFeelWaitUntil = 0;
		GunFeelEmitLayer(GunFeelFallbackSample());
	}
}

static void GunFeelOnLocalShot() {
	if (!g_optGunFeel || g_optClientDspLock || g_optPauseSampling || g_gunFeelGain <= 0) return;
	if (!SkeetoFeaturesOn() || !EngInGame() || EngDrawingLoading()) return;
	char noted[160]{};
	DWORD at = 0;
	const DWORD now = GetTickCount();
	if (GunFeelCopyNoted(noted, (int)sizeof(noted), &at) && (LONG)(now - at) >= 0 && (LONG)(now - at) <= 120) {
		g_gunFeelWaitUntil = 0;
		GunFeelEmitLayer(noted);
		return;
	}
	g_gunFeelWaitSince = now;
	g_gunFeelWaitUntil = now + 120;
}

bool ClientUxIsShotgunKind(int kind) {
	return kind == TW_Pump || kind == TW_Chrome || kind == TW_Auto || kind == TW_Spas;
}

void ClientUxLowAmmoPaintTick() {
	if ((!g_optClientLowAmmoSound && !g_optClientEmptyMagSound && !g_optClientShellImpact && !g_optGunReverb && !g_optGunFeel)
		|| !SkeetoFeaturesOn()) return;
	if (!g_engine || !EngInGame() || EngDrawingLoading()) return;
	if (g_optGunFeel) GunFeelPump();
	// Clip state changes on the game simulation cadence, not at a 160–360 Hz
	// display cadence. Keep this non-visual detector comfortably above the game
	// tick/weapon fire rate while avoiding repeated entity/class/ammo reads on
	// adjacent Paints. A long pause (loading, hitch, disable/re-enable) establishes
	// a fresh baseline so accumulated changes cannot produce a false click/shell.
	static DWORD s_lastSampleAt = 0;
	static int s_lastWep = 0;
	static int s_lastClip = -1;
	static bool s_reloadSuppress = false;
	const DWORD now = GetTickCount();
	if (s_lastSampleAt) {
		const DWORD elapsed = now - s_lastSampleAt;
		if (elapsed < 8u)
			return;
		if (elapsed > 250u) {
			s_lastWep = 0;
			s_lastClip = -1;
			s_reloadSuppress = false;
		}
	}
	s_lastSampleAt = now;
	const int local = EngLocal();
	if (local <= 0) return;
	void* me = EntGet(local);
	if (!EntReadable(me)) return;
	if (g_offActiveWeapon < 0 || g_offActiveWeapon > 0x4000) return;
	const int h = *(int*)((uint8_t*)me + g_offActiveWeapon);
	if (h == -1 || h == 0) return;
	const int wepIdx = EntIndexFromHandle(h);
	if (wepIdx <= 0) return;
	if (!EntNetworkable(wepIdx) || !EntReadable(EntGet(wepIdx))) return;
	const char* cn = EntNetClassName(wepIdx);
	if (ClientUxWeaponLowAmmoExcluded(cn)) return;
	const int kind = TeamHudWepKindCorrected(wepIdx, cn);
	if (!TeamHudIsGun(kind)) return;
	int clip = -1;
	TeamHudReadGunAmmo(me, wepIdx, kind, &clip, nullptr);
	if (clip < 0) return;

	if (wepIdx != s_lastWep) {
		s_lastWep = wepIdx;
		s_lastClip = clip;
		s_reloadSuppress = false;
		return;
	}

	const bool reloading = ClientUxWeaponInReload(wepIdx);
	const bool shotgun = ClientUxIsShotgunKind(kind);
	if (reloading && !shotgun)
		s_reloadSuppress = true;

	if (s_lastClip >= 0 && clip < s_lastClip) {
		const int drop = s_lastClip - clip;
		// Magazine reload can zero the clip first. Shotguns only add shells, and
		// their reload bit can remain set on the shot which interrupts reloading.
		const bool reloadLike = drop > 1 || (!shotgun && (reloading || s_reloadSuppress));
		if (!reloadLike && drop == 1) {
			if (g_optClientEmptyMagSound && clip == 0) {
				const char* snd = ClientUxDryfireSoundForKind(kind);
				if (snd) ClientUxPlayGamesound(snd);
			} else if (g_optClientLowAmmoSound && ClientUxLowAmmoShouldClick(wepIdx, clip)) {
				ClientUxPlayLowAmmoClick();
			}
			if (g_optClientShellImpact) {
				int shellKind = 0;
				float shellDelay = 0.4f;
				if (ClientUxShellImpactParamsForKind(kind, &shellKind, &shellDelay))
					ClientUxQueueSisShell(shellKind, shellDelay);
			}
			if (g_optGunReverb) SkeetoOnLocalShotReverb();
			if (g_optGunFeel) GunFeelOnLocalShot();
		} else if (drop > 1 || reloading) {
			s_reloadSuppress = true;
		}
	}

	if (s_reloadSuppress && clip > s_lastClip)
		s_reloadSuppress = false;
	if (s_reloadSuppress && !reloading && clip > 0 && s_lastClip <= 0)
		s_reloadSuppress = false;

	s_lastClip = clip;
}

#include "settings/skeeto_settings_registry.h"
void ScreenFadeSettingsResetDefaults() {
	g_optClientLowAmmoSound = false;
	g_optClientLowHealthCue = false;
	g_optClientHealFade = false;
	g_optClientEmptyMagSound = false;
	g_optClientShellImpact = false;
	g_optClientClankReload = false;
	g_optGunFeel = false;
	g_gunFeelPreset = 0;
	g_gunFeelGain = 55;
}

static void ScreenFadeSettingsSave(FILE* f) {
	if (!f) return;
	fprintf(f, "client_heal_fade=%d\n", g_optClientHealFade ? 1 : 0);
	fprintf(f, "client_low_ammo_sound=%d\n", g_optClientLowAmmoSound ? 1 : 0);
	fprintf(f, "client_low_health_cue=%d\n", g_optClientLowHealthCue ? 1 : 0);
	fprintf(f, "client_empty_mag_sound=%d\n", g_optClientEmptyMagSound ? 1 : 0);
	fprintf(f, "client_shell_impact=%d\n", g_optClientShellImpact ? 1 : 0);
	fprintf(f, "client_clank_reload=%d\n", g_optClientClankReload ? 1 : 0);
	fprintf(f, "gun_feel=%d\n", g_optGunFeel ? 1 : 0);
	fprintf(f, "gun_feel_preset=%d\n", g_gunFeelPreset);
	fprintf(f, "gun_feel_gain=%d\n", g_gunFeelGain);
}
static void ScreenFadeSettingsLoad(const char* key, const char* value) {
	if (!key || !value) return;
	int v = 0;
	if (!_stricmp(key, "client_heal_fade") && sscanf(value, "%d", &v) == 1)
		g_optClientHealFade = v != 0;
	else if (!_stricmp(key, "client_low_ammo_sound") && sscanf(value, "%d", &v) == 1)
		g_optClientLowAmmoSound = v != 0;
	else if (!_stricmp(key, "client_low_health_cue") && sscanf(value, "%d", &v) == 1)
		g_optClientLowHealthCue = v != 0;
	else if (!_stricmp(key, "client_empty_mag_sound") && sscanf(value, "%d", &v) == 1)
		g_optClientEmptyMagSound = v != 0;
	else if (!_stricmp(key, "client_shell_impact") && sscanf(value, "%d", &v) == 1)
		g_optClientShellImpact = v != 0;
	else if (!_stricmp(key, "client_clank_reload") && sscanf(value, "%d", &v) == 1)
		g_optClientClankReload = v != 0;
	else if (!_stricmp(key, "gun_feel") && sscanf(value, "%d", &v) == 1)
		g_optGunFeel = v != 0;
	else if (!_stricmp(key, "gun_feel_preset") && sscanf(value, "%d", &v) == 1)
		g_gunFeelPreset = v >= 0 && v <= 3 ? v : 0;
	else if (!_stricmp(key, "gun_feel_gain") && sscanf(value, "%d", &v) == 1)
		g_gunFeelGain = v < 0 ? 0 : (v > 100 ? 100 : v);
}
struct ScreenFadeSettingsReg {
	ScreenFadeSettingsReg() {
		SkeetoSettingsRegister({ "screenfade", &ScreenFadeSettingsSave, &ScreenFadeSettingsLoad, &ScreenFadeSettingsResetDefaults });
	}
};
static ScreenFadeSettingsReg g_screenFadeSettingsReg;
