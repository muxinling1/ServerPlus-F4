#include "clientux/system/skeeto_reload_progress.h"
#include "bus/skeeto_host.h"
#include "bus/helpers/skeeto_engine_helpers.h"
extern int g_offNextPrimaryAttack;
extern int g_offInReload;
extern int g_offActiveWeapon;
#include <cstring>

static void* LocalActiveWeaponEnt() {
	if (g_offActiveWeapon < 0 || g_offActiveWeapon > 0x4000) return nullptr;
	const int local = EngLocal();
	if (local <= 0) return nullptr;
	void* me = EntGet(local);
	if (!EntReadable(me)) return nullptr;
	const int h = *(int*)((uint8_t*)me + g_offActiveWeapon);
	if (h == -1 || h == 0) return nullptr;
	const int idx = EntIndexFromHandle(h);
	if (idx <= 0) return nullptr;
	void* wep = EntGet(idx);
	return EntReadable(wep) ? wep : nullptr;
}

bool ReloadProgressSample(bool* reloadOut, float* reloadFracOut, float* fireRemainOut) {
	if (!reloadOut || !reloadFracOut) return false;
	*reloadOut = false;
	*reloadFracOut = 0.f;
	if (fireRemainOut) *fireRemainOut = 0.f;
	if (g_offNextPrimaryAttack < 0 || g_offNextPrimaryAttack > 0x4000) return false;
	void* wep = LocalActiveWeaponEnt();
	if (!wep) return false;
	uint8_t* b = (uint8_t*)wep;
	if (!PtrCommitted(b + g_offNextPrimaryAttack)) return false;
	const float next = *(float*)(b + g_offNextPrimaryAttack);
	const float now = EngClientCurTime();
	float rem = next - now;
	if (rem < 0.f) rem = 0.f;
	if (rem > 5.f) rem = 5.f;
	if (fireRemainOut) *fireRemainOut = rem;

	bool reloading = false;
	if (g_offInReload >= 0 && g_offInReload <= 0x4000 && PtrCommitted(b + g_offInReload))
		reloading = (*(unsigned char*)(b + g_offInReload) != 0);
	*reloadOut = reloading;

	static bool s_wasReload = false;
	static float s_reloadPeak = 0.f;
	if (reloading) {
		if (!s_wasReload || rem > s_reloadPeak)
			s_reloadPeak = rem > 0.05f ? rem : 0.05f;
		s_wasReload = true;
		*reloadFracOut = 1.f - (rem / s_reloadPeak);
		if (*reloadFracOut < 0.f) *reloadFracOut = 0.f;
		if (*reloadFracOut > 1.f) *reloadFracOut = 1.f;
	} else {
		s_wasReload = false;
		s_reloadPeak = 0.f;
	}
	// Skip tiny auto-fire gaps so spray doesn't keep the ring lit every frame.
	return reloading || rem > 0.18f;
}

static bool FireGateHudSample(bool* reloadOut, float* fireRemainOut, float* reloadFracOut) {
	return ReloadProgressSample(reloadOut, reloadFracOut, fireRemainOut);
}
