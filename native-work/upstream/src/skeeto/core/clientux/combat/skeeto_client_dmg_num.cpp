#include "clientux/combat/skeeto_client_dmg_num.h"
#include "shared/skeeto_animation_clock.h"

#include "clientux/combat/skeeto_client_dmg_num_externs.h"
#include "settings/skeeto_client_visual_settings.h"
#include "clientux/combat/skeeto_damage_events.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "bus/skeeto_host.h"
#include "shared/skeeto_runtime.h"
#include "shared/skeeto_ui_text.h"
#include "bus/helpers/skeeto_memread.h"
#include "clientux/combat/skeeto_damage_kill_hud.h"
#include "clientux/system/skeeto_netvars.h"

#include <cmath>
#include <cstring>

// =============================================================================
// Client / world friendly-fire floating damage numbers. Settings in visual_settings.
// =============================================================================

static constexpr int kDmgMax = 24;
static constexpr int kDmgSiMax = 20;
static constexpr int kDmgFriendlyFireMax = 4;
static constexpr DWORD kDmgLifeMs = 860;

struct DmgNumSlot {
	int ent;
	int dmg;
	float x, y, z;
	float lift;
	float ang;
	DWORD born;
	unsigned char pal;
	bool friendlyFire;
	bool terminalSiDamage;
	unsigned siGeneration;
};
static DmgNumSlot g_dmg[kDmgMax]{};
static int g_dmgN = 0;
static int g_dmgPalLast = -1;

struct SiDamageDeath {
	unsigned epoch = 0, generation = 0;
	bool valid = false, received = false, applied = false;
};
static SiDamageDeath g_siDamageDeath[65]{};

static unsigned long g_dmgFont = 0;
static int g_dmgFontTall = 0;
static unsigned long g_dmgCritFont = 0;
static int g_dmgCritFontTall = 0;
static unsigned long g_dmgFriendlyFireFont = 0;
static int g_dmgFriendlyFireFontTall = 0;

static const unsigned char kDmgPal[][3] = {
	{255, 64, 64},
	{255, 220, 48},
	{255, 150, 40},
	{90, 255, 100},
	{50, 230, 255},
	{255, 90, 200},
	{200, 110, 255},
	{255, 255, 255},
	{40, 255, 190},
	{255, 90, 130},
};
static constexpr int kDmgPalN = (int)(sizeof(kDmgPal) / sizeof(kDmgPal[0]));

void ClientDmgNumInvalidateFonts() {
	g_dmgFont = 0;
	g_dmgFontTall = 0;
	g_dmgCritFont = 0;
	g_dmgCritFontTall = 0;
	g_dmgFriendlyFireFont = 0;
	g_dmgFriendlyFireFontTall = 0;
}

void ClientDmgNumOnSizeChanged() { ClientDmgNumInvalidateFonts(); }

bool ClientDmgNumHasActiveSlots() { return g_dmgN > 0; }

static SiDamageDeath& ClientUxDmgDeathFor(int ent, unsigned generation) {
	SiDamageDeath& death = g_siDamageDeath[ent];
	const unsigned epoch = SiDamageEpoch();
	if (!death.valid || death.epoch != epoch || death.generation != generation)
		death = SiDamageDeath{epoch, generation, true, false, false};
	return death;
}

void ClientUxDmgConfirmDeath(int ent) {
	const unsigned generation = SiDamageGeneration(ent);
	SiDamageDeath& death = ClientUxDmgDeathFor(ent, generation);
	death.received = true;
	if (death.applied)
		return;
	const DWORD now = SkeetoAnimationMs();
	int latest = -1;
	DWORD age = kDmgLifeMs;
	for (int i = 0; i < g_dmgN; ++i) {
		const auto& slot = g_dmg[i];
		const DWORD slotAge = now - slot.born;
		if (!slot.friendlyFire && slot.ent == ent && slot.siGeneration == generation
			&& slot.terminalSiDamage && slotAge < age) {
			latest = i;
			age = slotAge;
		}
	}
	if (latest >= 0) {
		if (g_dmg[latest].dmg < 9999)
			++g_dmg[latest].dmg;
		death.applied = true;
	}
}

void ClientUxDmgReset() {
	g_dmgN = 0;
	memset(g_dmg, 0, sizeof(g_dmg));
}

void ClientUxDmgClearKind(bool friendlyFire) {
	int w = 0;
	for (int i = 0; i < g_dmgN; ++i)
		if (g_dmg[i].friendlyFire != friendlyFire)
			g_dmg[w++] = g_dmg[i];
	for (int i = w; i < g_dmgN; ++i)
		g_dmg[i] = {};
	g_dmgN = w;
}

static bool ClientUxDmgIsSiOrTank(void* e) {
	if (!e)
		return false;
	if (g_offTeam >= 0 && g_offTeam <= 0x4000) {
		if (*(int*)((uint8_t*)e + g_offTeam) != 3)
			return false;
	}
	if (g_offZombieClass >= 0 && g_offZombieClass <= 0x4000) {
		const int zc = *(int*)((uint8_t*)e + g_offZombieClass);
		if (zc == 7)
			return false;
		if (zc < 1 || zc > 8)
			return false;
	}
	return true;
}

static float ClientUxDmgPickAng(int ent, int siCount) {
	const DWORD now = GetTickCount();
	const unsigned h = now * 1664525u + (unsigned)ent * 1013904223u + (unsigned)siCount * 747796405u;
	float ang = (float)(h & 1023) * (6.2831853f / 1024.f);
	const float up = 4.712389f;
	float d = ang - up;
	while (d > 3.1415927f)
		d -= 6.2831853f;
	while (d < -3.1415927f)
		d += 6.2831853f;
	if (d > -0.72f && d < 0.72f)
		ang = up + (d >= 0.f ? 0.72f : -0.72f);
	return ang;
}

static void ClientUxDmgPush(int ent, int dmg, const float* pos, float lift, bool friendlyFire,
	bool terminalSiDamage, unsigned siGeneration) {
	if ((friendlyFire ? !g_optWorldFriendlyFireDmgNum : !g_optClientDmgNum) || dmg < 1 || dmg > 9999 || !pos)
		return;
	const DWORD now = SkeetoAnimationMs();
	for (int i = 0; i < g_dmgN; ++i) {
		if (g_dmg[i].ent == ent && g_dmg[i].friendlyFire == friendlyFire
			&& (friendlyFire || g_dmg[i].siGeneration == siGeneration) && now - g_dmg[i].born < kDmgMergeMs) {
			g_dmg[i].dmg += dmg;
			g_dmg[i].terminalSiDamage = g_dmg[i].terminalSiDamage || terminalSiDamage;
			if (g_dmg[i].dmg > 9999)
				g_dmg[i].dmg = 9999;
			g_dmg[i].x = pos[0];
			g_dmg[i].y = pos[1];
			g_dmg[i].z = pos[2];
			g_dmg[i].lift = lift;
			return;
		}
	}
	int categoryCount = 0, oldestSameCategory = -1;
	DWORD oldestAge = 0;
	int siCount = 0;
	for (int i = 0; i < g_dmgN; ++i) {
		if (!g_dmg[i].friendlyFire)
			++siCount;
		if (g_dmg[i].friendlyFire != friendlyFire)
			continue;
		++categoryCount;
		const DWORD age = now - g_dmg[i].born;
		if (oldestSameCategory < 0 || age > oldestAge) {
			oldestSameCategory = i;
			oldestAge = age;
		}
	}
	const int categoryLimit = friendlyFire ? kDmgFriendlyFireMax : kDmgSiMax;
	if (categoryCount >= categoryLimit && oldestSameCategory >= 0) {
		memmove(g_dmg + oldestSameCategory, g_dmg + oldestSameCategory + 1,
			(size_t)(g_dmgN - oldestSameCategory - 1) * sizeof(DmgNumSlot));
		--g_dmgN;
		if (!friendlyFire)
			--siCount;
	}
	if (g_dmgN >= kDmgMax)
		return;
	g_dmg[g_dmgN].ent = ent;
	g_dmg[g_dmgN].dmg = dmg;
	g_dmg[g_dmgN].x = pos[0];
	g_dmg[g_dmgN].y = pos[1];
	g_dmg[g_dmgN].z = pos[2];
	g_dmg[g_dmgN].lift = lift;
	g_dmg[g_dmgN].ang = friendlyFire ? 4.712389f : ClientUxDmgPickAng(ent, siCount);
	g_dmg[g_dmgN].born = now;
	g_dmg[g_dmgN].friendlyFire = friendlyFire;
	g_dmg[g_dmgN].terminalSiDamage = terminalSiDamage;
	g_dmg[g_dmgN].siGeneration = siGeneration;
	int pick = 0;
	if (!friendlyFire) {
		pick = (int)((now * 1664525u + (DWORD)ent * 17u + (DWORD)siCount * 31u) % (unsigned)kDmgPalN);
		if (pick == g_dmgPalLast)
			pick = (pick + 1 + (int)(now & 3)) % kDmgPalN;
		g_dmgPalLast = pick;
	}
	g_dmg[g_dmgN].pal = (unsigned char)pick;
	++g_dmgN;
}

static bool ClientUxDmgReadHead(int ent, void* known, float* out, float* liftOut) {
	if (!out || ent <= 0)
		return false;
	void* e = known ? known : EntGet(ent);
	if (!e || g_offOrigin < 0 || g_offOrigin > 0x4000)
		return false;
	float* o = (float*)((uint8_t*)e + g_offOrigin);
	out[0] = o[0];
	out[1] = o[1];
	out[2] = o[2];
	int zc = 0;
	if (g_offZombieClass >= 0 && g_offZombieClass <= 0x4000)
		zc = *(int*)((uint8_t*)e + g_offZombieClass);
	float lift = LocalPlayHeadLift(zc);
	if (g_offViewOffset >= 0 && g_offViewOffset <= 0x4000) {
		float* vo = (float*)((uint8_t*)e + g_offViewOffset);
		if (vo[2] > 20.f && vo[2] < 120.f)
			lift = vo[2] + 2.f;
	}
	if (liftOut)
		*liftOut = lift;
	return true;
}

void ClientUxDmgOnSi(void* ent, int objectId, int dmg, int remainingHp, int serverHitgroup) {
	if ((!g_optClientDmgNum && !DamageKillHudNeedsSpecialDamage()) || dmg < 1)
		return;
	if (ent && !ClientUxDmgIsSiOrTank(ent))
		return;
	float p[3]{};
	float lift = 0.f;
	if (!ClientUxDmgReadHead(objectId, ent, p, &lift))
		return;
	const float anchor[] = {p[0], p[1], p[2] + lift * .78f};
	DamageKillHudOnSpecialDamage(objectId, ent, anchor, dmg, remainingHp, false, serverHitgroup);
	if (!g_optClientDmgNum) return;
	const unsigned generation = SiDamageGeneration(objectId);
	const bool terminal = remainingHp >= 0 && remainingHp <= 1;
	if (terminal) {
		SiDamageDeath& death = ClientUxDmgDeathFor(objectId, generation);
		if (serverHitgroup >= 0) death.applied = true;
		if (!death.applied && (remainingHp == 0 || death.received)) {
			if (dmg < 9999)
				++dmg;
			death.applied = true;
		}
	}
	ClientUxDmgPush(objectId, dmg, p, lift, false, terminal, generation);
}

void ClientUxDmgOnFriendlyFire(int victimEnt, int dmg) {
	if (!g_optWorldFriendlyFireDmgNum || dmg < 1)
		return;
	float p[3]{};
	float lift = 0.f;
	if (!ClientUxDmgReadHead(victimEnt, nullptr, p, &lift))
		return;
	ClientUxDmgPush(victimEnt, dmg, p, lift, true, false, 0);
}

void ClientUxDmgOnWitchEnt(int entIdx, const float* pos, int dmg, int serverHitgroup) {
	if (dmg < 1 || !pos)
		return;
	if (DamageKillHudNeedsSpecialDamage() && entIdx > 0) {
		const float anchor[] = {pos[0], pos[1], pos[2] + 48.f};
		DamageKillHudOnSpecialDamage(entIdx, EntGet(entIdx), anchor, dmg, -1, true, serverHitgroup);
	}
	// Witch entity indices are not player slots and can exceed the SI generation table.
	if (g_optClientDmgNum) ClientUxDmgPush(entIdx, dmg, pos, 56.f, false, false, 0);
}

void SurfEnsureDmgFont() {
	const int want = ClientDmgNumFontPx();
	if (g_dmgFont && g_dmgFontTall == want)
		return;
	if (!g_surf || SurfUiFontsHeld())
		return;
	static int s_attemptEpoch = 0;
	static int s_attemptSize = 0;
	const int epoch = SurfUiFontEpoch();
	if (!g_dmgFont && s_attemptEpoch == epoch && s_attemptSize == want)
		return;
	s_attemptEpoch = epoch;
	s_attemptSize = want;
	const int flags = kFontFlagAntiAlias | kFontFlagDropShadow | kFontFlagOutline;
	const unsigned long created = SurfMakeGameFontRaw(want, 800, flags);
	if (created) {
		g_dmgFont = created;
		g_dmgFontTall = want;
	}
}

void SurfEnsureDmgCritFont() {
	const int want = ClientDmgNumCritFontPx();
	if (g_dmgCritFont && g_dmgCritFontTall == want)
		return;
	if (!g_surf || SurfUiFontsHeld())
		return;
	static int s_attemptEpoch = 0;
	static int s_attemptSize = 0;
	const int epoch = SurfUiFontEpoch();
	if (!g_dmgCritFont && s_attemptEpoch == epoch && s_attemptSize == want)
		return;
	s_attemptEpoch = epoch;
	s_attemptSize = want;
	const int flags = kFontFlagAntiAlias | kFontFlagDropShadow | kFontFlagOutline;
	const unsigned long created = SurfMakeGameFontRaw(want, 800, flags);
	if (created) {
		g_dmgCritFont = created;
		g_dmgCritFontTall = want;
	}
}

void SurfEnsureFriendlyFireDmgFont() {
	const int basePx = g_dmgFontTall > 0 ? g_dmgFontTall : ClientDmgNumFontPx();
	const int fontPx = skeeto_damage::FriendlyFireDamageFontPx(basePx);
	if (fontPx <= 0)
		return;
	if (g_dmgFriendlyFireFont && g_dmgFriendlyFireFontTall == fontPx)
		return;
	if (!g_surf || SurfUiFontsHeld())
		return;
	static int s_attemptEpoch = 0;
	static int s_attemptSize = 0;
	const int epoch = SurfUiFontEpoch();
	if (!g_dmgFriendlyFireFont && s_attemptEpoch == epoch && s_attemptSize == fontPx)
		return;
	s_attemptEpoch = epoch;
	s_attemptSize = fontPx;
	const int flags = kFontFlagAntiAlias | kFontFlagDropShadow | kFontFlagOutline;
	const unsigned long created = SurfMakeGameFontRaw(fontPx, 800, flags);
	if (created) {
		g_dmgFriendlyFireFont = created;
		g_dmgFriendlyFireFontTall = fontPx;
	}
}

void ClientUxPaintDmgNums() {
	if (!g_optClientDmgNum && !g_optWorldFriendlyFireDmgNum) {
		if (g_dmgN)
			ClientUxDmgReset();
		return;
	}
	if (!g_run.load(std::memory_order_relaxed) || !SkeetoFeaturesOn())
		return;
	if (!g_engine || !EngInGame())
		return;
	if (!MenuEnsureSurf())
		return;
	if (g_dmgN <= 0)
		return;
	SurfEnsureDmgFont();
	if (!g_dmgFont) {
		SurfEnsureHudFont();
		if (!g_hudFont)
			return;
	}

	int sw = 0, sh = 0;
	using SzFn = void(__thiscall*)(void*, int*, int*);
	static SzFn s_getSz = nullptr;
	if (!s_getSz) {
		s_getSz = (SzFn)VGet(g_surf, 35);
		if (!s_getSz || !IsExec((void*)s_getSz)) {
			s_getSz = nullptr;
			return;
		}
	}
	s_getSz(g_surf, &sw, &sh);
	if (sw < 80 || sh < 80)
		return;

	const DWORD now = SkeetoAnimationMs();
	int w = 0;
	for (int i = 0; i < g_dmgN; ++i) {
		if ((g_dmg[i].friendlyFire ? !g_optWorldFriendlyFireDmgNum : !g_optClientDmgNum)
			|| now - g_dmg[i].born >= kDmgLifeMs)
			continue;
		if (g_dmg[i].ent > 0 && g_offOrigin >= 0 && g_offOrigin <= 0x4000) {
			void* e = EntGet(g_dmg[i].ent);
			if (e) {
				float* o = (float*)((uint8_t*)e + g_offOrigin);
				g_dmg[i].x = o[0];
				g_dmg[i].y = o[1];
				g_dmg[i].z = o[2];
			}
		}
		g_dmg[w++] = g_dmg[i];
	}
	g_dmgN = w;
	if (g_dmgN <= 0)
		return;
	bool hasFriendlyFire = false;
	for (int i = 0; i < g_dmgN; ++i)
		hasFriendlyFire = hasFriendlyFire || g_dmg[i].friendlyFire;
	if (hasFriendlyFire)
		SurfEnsureFriendlyFireDmgFont();

	const unsigned long font = g_dmgFont ? g_dmgFont : g_hudFont;
	using FontFn = void(__thiscall*)(void*, unsigned long);
	using ColFn = void(__thiscall*)(void*, int, int, int, int);
	using PosFn = void(__thiscall*)(void*, int, int);
	using PrintFn = void(__thiscall*)(void*, const wchar_t*, int, int);
	auto setFont = (FontFn)VGet(g_surf, 17);
	auto setCol = (ColFn)VGet(g_surf, 19);
	auto setPos = (PosFn)VGet(g_surf, 20);
	auto print = (PrintFn)VGet(g_surf, 22);
	if (!setFont || !setCol || !setPos || !print)
		return;
	setFont(g_surf, font);

	for (int i = 0; i < g_dmgN; ++i) {
		const bool friendlyFire = g_dmg[i].friendlyFire;
		if (friendlyFire && !g_dmgFriendlyFireFont)
			continue;
		const float t = (float)(now - g_dmg[i].born) / (float)kDmgLifeMs;
		int a = 255;
		if (t > 0.55f) {
			a = (int)(255.f * (1.f - (t - 0.55f) / 0.45f));
			if (a < 0)
				a = 0;
		}
		if (a < 18)
			continue;

		float feet[3] = {g_dmg[i].x, g_dmg[i].y, g_dmg[i].z};
		float head[3] = {g_dmg[i].x, g_dmg[i].y, g_dmg[i].z + g_dmg[i].lift};
		float fsx = 0.f, fsy = 0.f, hsx = 0.f, hsy = 0.f;
		const bool gotF = LocalPlayWorldToScreen(feet, &fsx, &fsy, sw, sh);
		const bool gotH = LocalPlayWorldToScreen(head, &hsx, &hsy, sw, sh);
		if (!gotF && !gotH)
			continue;
		if (!gotF) {
			fsx = hsx;
			fsy = hsy + 36.f;
		}
		if (!gotH) {
			hsx = fsx;
			hsy = fsy - 36.f;
		}

		const float cx = (fsx + hsx) * 0.5f;
		const float cy = (fsy + hsy) * 0.5f;
		float bh = fsy - hsy;
		if (bh < 28.f)
			bh = 28.f;
		float bw = bh * 0.42f;
		if (bw < 22.f)
			bw = 22.f;
		const int critTier = friendlyFire ? 0 : ClientDmgCritTier(g_dmg[i].dmg);
		const bool isCrit = critTier > 0;
		if (isCrit)
			SurfEnsureDmgCritFont();
		const skeeto_damage::FriendlyFireDamageTier ffTier = friendlyFire
			? skeeto_damage::FriendlyFireDamageTierFor(g_dmg[i].dmg)
			: skeeto_damage::kFriendlyFireDamageNone;

		const float ang = g_dmg[i].ang;
		const float rx = bw * 0.5f + 20.f;
		const float ry = bh * 0.5f + 14.f;
		const float floatY = isCrit ? (-18.f * t) : (-10.f * t);
		float sx = friendlyFire ? hsx : cx + cosf(ang) * rx;
		float sy = friendlyFire ? hsy - 30.f - 20.f * t : cy + sinf(ang) * ry + floatY;
		if (!friendlyFire) {
			switch (g_dmgNumMotion) {
			case DmgNumMotion::Rise: {
				const float point[] = { head[0], head[1], head[2] + 24.f * t };
				float riseX = 0.f, riseY = 0.f;
				if (LocalPlayWorldToScreen(point, &riseX, &riseY, sw, sh)) {
					sx = hsx;
					sy = riseY - 16.f;
				}
				break;
			}
			case DmgNumMotion::Drift:
				sx = hsx;
				sy = hsy - 16.f - sh * .037f * t;
				break;
			case DmgNumMotion::Still:
				sx = hsx;
				sy = hsy - 16.f;
				break;
			default:
				break;
			}
		}
		if (isCrit && g_dmgNumMotion != DmgNumMotion::Still) {
			const DWORD age = now - g_dmg[i].born;
			if (age < 120u) {
				const float punch = 1.f - (float)age / 120.f;
				sy -= 6.f * punch;
			}
		}

		wchar_t txt[16]{};
		if (friendlyFire && ffTier == skeeto_damage::kFriendlyFireDamageHeavy)
			swprintf_s(txt, 16, L"-%d!!!", g_dmg[i].dmg);
		else if (friendlyFire)
			swprintf_s(txt, 16, L"-%d!", g_dmg[i].dmg);
		else if (critTier == 2)
			swprintf_s(txt, 16, L"%d!!!", g_dmg[i].dmg);
		else if (isCrit)
			swprintf_s(txt, 16, L"%d!", g_dmg[i].dmg);
		else
			swprintf_s(txt, 16, L"%d", g_dmg[i].dmg);
		const int len = (int)wcslen(txt);
		const unsigned long useFont = friendlyFire && g_dmgFriendlyFireFont
			? g_dmgFriendlyFireFont
			: ((isCrit && g_dmgCritFont) ? g_dmgCritFont : font);
		const int th = friendlyFire
			? (g_dmgFriendlyFireFontTall > 0 ? g_dmgFriendlyFireFontTall
											   : skeeto_damage::FriendlyFireDamageFontPx(g_dmgFontTall > 0 ? g_dmgFontTall : 24))
			: (isCrit ? (g_dmgCritFontTall > 0 ? g_dmgCritFontTall : ClientDmgNumCritFontPx())
					  : (g_dmgFontTall > 0 ? g_dmgFontTall : ClientDmgNumFontPx()));
		const int tw = len * (th * 3 / 5);
		int tx = (int)(sx + 0.5f) - tw / 2;
		int ty = (int)(sy + 0.5f);

		const bool diagonal = !friendlyFire && g_dmgNumMotion == DmgNumMotion::Drift;
		const bool left = cosf(ang) < 0.f;
		if (g_optClientInfectedHp && g_hpTrackEnt == g_dmg[i].ent && g_hpTrackUntil && GetTickCount() <= g_hpTrackUntil) {
			const int barW = 78;
			const int barH = 7;
			const int barX0 = (int)(hsx - barW * 0.5f);
			const int barY0 = (int)(hsy - 14.f);
			const int labH = (g_hudFontTall > 0 ? g_hudFontTall : 12) + 4;
			const int avoidL = barX0 - 6;
			const int avoidR = barX0 + barW + 6;
			const int avoidT = barY0 - labH - 4;
			const int avoidB = barY0 + barH + 4;
			if (diagonal || (tx + tw > avoidL && tx < avoidR && ty + th > avoidT && ty < avoidB)) {
				if (diagonal ? left : cx < hsx)
					tx = avoidL - tw - 2;
				else
					tx = avoidR + 2;
			}
		}

		if (diagonal) {
			const float travel = sh * (.018f + .12f * t * (2.f - t));
			tx += (left ? -1 : 1) * static_cast<int>(travel);
		}

		setFont(g_surf, useFont);
		if (friendlyFire) {
			const bool heavy = ffTier == skeeto_damage::kFriendlyFireDamageHeavy;
			setCol(g_surf, 0, 0, 0, a);
			setPos(g_surf, tx + 2, ty + 2);
			print(g_surf, txt, len, 0);
			setCol(g_surf, 255, heavy ? 64 : 220, heavy ? 64 : 48, a);
			setPos(g_surf, tx, ty);
			print(g_surf, txt, len, 0);
		} else if (isCrit) {
			setCol(g_surf, 255, 120, 120, a);
			setPos(g_surf, tx + 1, ty);
			print(g_surf, txt, len, 0);
			setPos(g_surf, tx - 1, ty);
			print(g_surf, txt, len, 0);
			setPos(g_surf, tx, ty + 1);
			print(g_surf, txt, len, 0);
			setPos(g_surf, tx, ty - 1);
			print(g_surf, txt, len, 0);
			setCol(g_surf, 255, critTier == 2 ? 64 : 220, critTier == 2 ? 64 : 48, a);
			setPos(g_surf, tx, ty);
			print(g_surf, txt, len, 0);
		} else {
			const int pi = (g_dmg[i].pal < (unsigned char)kDmgPalN) ? (int)g_dmg[i].pal : 0;
			const int fr = kDmgPal[pi][0];
			const int fg = kDmgPal[pi][1];
			const int fb = kDmgPal[pi][2];
			setCol(g_surf, 0, 0, 0, a);
			setPos(g_surf, tx + 1, ty + 1);
			print(g_surf, txt, len, 0);
			setCol(g_surf, fr, fg, fb, a);
			setPos(g_surf, tx, ty);
			print(g_surf, txt, len, 0);
		}
	}
}
