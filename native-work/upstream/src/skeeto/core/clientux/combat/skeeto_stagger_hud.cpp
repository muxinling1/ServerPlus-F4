#include "clientux/combat/skeeto_stagger_hud.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "clientux/combat/skeeto_stagger_hud_externs.h"
#include "settings/skeeto_settings_registry.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"
#include "bus/helpers/skeeto_memread.h"
#include <Windows.h>
#include <cmath>
#include <cstdio>
#include <cstdint>

// =============================================================================
// SI stagger window HUD. Event-selected single target from player_shoved;
// Paint samples shove activity (621..643) + optional m_staggerTimer.
// Resolver lives in client_runtime (shared with tank predict / auto-reach).
// =============================================================================

static int g_staggerTrackEnt = 0;
static int g_staggerTrackUid = 0;
static int g_staggerTrackZc = 0;
static DWORD g_staggerProbeUntil = 0;
static bool g_staggerAnimSeen = false;
static int g_staggerAnimSequence = -1;
static unsigned long g_staggerHudFont = 0;

bool StaggerHudHasTarget() {
	return g_staggerTrackEnt > 0;
}

void StaggerHudInvalidateFont() {
	g_staggerHudFont = 0;
}

void StaggerHudClear() {
	g_staggerTrackEnt = 0;
	g_staggerTrackUid = 0;
	g_staggerTrackZc = 0;
	g_staggerProbeUntil = 0;
	g_staggerAnimSeen = false;
	g_staggerAnimSequence = -1;
}

static void StaggerHudTrackVictim(void* ev) {
	if (!g_optStaggerHud || !ev || !IsLocalAttacker(ev)) return;
	const int uid = EvInt(ev, "userid");
	const int ent = EngPlayerForUserID(uid);
	if (ent < 1 || ent > 64) return;
	void* e = EntGet(ent);
	if (!EntReadable(e) || g_offTeam < 0 || g_offTeam > 0x4000) return;
	if (*(int*)((uint8_t*)e + g_offTeam) != 3 || LocalPlayEntIsDead(e)) return;

	if (ent != g_staggerTrackEnt) {
		g_staggerAnimSeen = false;
		g_staggerAnimSequence = -1;
	}
	g_staggerTrackEnt = ent;
	g_staggerTrackUid = uid;
	g_staggerTrackZc = (g_offZombieClass >= 0 && g_offZombieClass <= 0x4000)
		? *(int*)((uint8_t*)e + g_offZombieClass) : 0;
	// The timer may arrive one or two snapshots after the event. Probe only this entity briefly.
	g_staggerProbeUntil = GetTickCount() + 900;
}

void StaggerHudOnPlayerShoved(void* ev) {
	StaggerHudTrackVictim(ev);
}

void StaggerHudOnPlayerDeath(void* ev) {
	if (!ev || g_staggerTrackEnt <= 0) return;
	const int uid = EvInt(ev, "userid");
	const int ent = EngPlayerForUserID(uid);
	if ((uid > 0 && uid == g_staggerTrackUid) || (ent > 0 && ent == g_staggerTrackEnt))
		StaggerHudClear();
}

static bool StaggerHudAnimSample(uint8_t* base, int* seqOut, float* remainFracOut) {
	if (!base || !seqOut || !remainFracOut || !g_staggerActivityFn) return false;
	if (g_offAnimSequence < 0 || g_offAnimSequence > 0x3FF0
		|| g_offAnimCycle < 0 || g_offAnimCycle > 0x3FF0) return false;
	const int* seqP = (const int*)(base + g_offAnimSequence);
	const float* cycleP = (const float*)(base + g_offAnimCycle);
	if (!PtrCommitted(seqP) || !PtrCommitted(cycleP)) return false;
	const int seq = *seqP;
	float cycle = *cycleP;
	if (seq < 0 || seq > 4096 || !(cycle == cycle) || cycle < -0.05f || cycle > 1.25f)
		return false;
	int activity = -1;
	__try {
		activity = g_staggerActivityFn(base, seq);
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		g_staggerActivityFn = nullptr;
		Log("staggerhud sequence-activity call fault; disabled");
		return false;
	}
	// L4D2 shared activities 621..643: all four shove directions, melee/bat/chainsaw,
	// wall impacts and seated shove variants. Engine IDs are global, not model sequence IDs.
	if (activity < 621 || activity > 643) return false;
	if (cycle < 0.f) cycle = 0.f;
	if (cycle > 1.f) cycle = 1.f;
	*seqOut = seq;
	*remainFracOut = 1.f - cycle;
	return true;
}

static float StaggerHudRemainingSeconds(uint8_t* base, float remainFrac) {
	// m_staggerTimer stores its end timestamp in the second float. Use it when
	// the recvprop is available, otherwise retain a bounded visual fallback.
	if (base && g_offStaggerTimer >= 0 && g_offStaggerTimer <= 0x3FF8) {
		const float* endTime = (const float*)(base + g_offStaggerTimer + sizeof(float));
		if (PtrCommitted(endTime)) {
			const float now = EngClientCurTime();
			const float remain = *endTime - now;
			if (now > 0.f && remain == remain && remain > 0.f && remain <= 5.f)
				return remain;
		}
	}
	return remainFrac * 2.f;
}

static void StaggerHudDrawHourglass(int cx, int top, int w, int h, float remainFrac, int seconds, int alpha) {
	// Inverted triangle (point down). Sand drains from the wide top toward the
	// tip; the last integer second turns the whole mark red, then it vanishes
	// with the stagger window. Texture-free scanlines only.
	if (w < 8 || h < 10) return;
	if (remainFrac < 0.f) remainFrac = 0.f;
	if (remainFrac > 1.f) remainFrac = 1.f;
	const bool danger = seconds <= 1;
	const int lr = danger ? 255 : 255;
	const int lg = danger ? 72 : 214;
	const int lb = danger ? 58 : 88;
	const int fr = danger ? 255 : 255;
	const int fg = danger ? 70 : 228;
	const int fb = danger ? 70 : 176;
	const int denom = h > 1 ? (h - 1) : 1;
	for (int y = 0; y < h; ++y) {
		int half = (w * (h - 1 - y) + denom) / (2 * denom);
		if (half < 0) half = 0;
		if (half <= 0 && y < h - 1) continue;
		SurfColor(10, 12, 14, alpha * 165 / 255);
		SurfFill(cx - half - 1, top + y, cx + half + 2, top + y + 1);
	}
	const int fillH = (int)((h - 2) * remainFrac + 0.5f);
	const int fillTop = h - 1 - fillH;
	for (int y = fillTop; y < h; ++y) {
		if (y < 1) continue;
		int half = (w * (h - 1 - y) + denom) / (2 * denom) - 1;
		if (half < 1) {
			if (y >= h - 2) {
				SurfColor(fr, fg, fb, alpha);
				SurfFill(cx, top + y, cx + 1, top + y + 1);
			}
			continue;
		}
		SurfColor(fr, fg, fb, alpha);
		SurfFill(cx - half, top + y, cx + half + 1, top + y + 1);
		if (y == fillTop && fillH > 2) {
			SurfColor(danger ? 255 : 255, danger ? 196 : 248, danger ? 196 : 214, alpha);
			SurfFill(cx - half, top + y, cx + half + 1, top + y + 1);
		}
	}
	SurfColor(lr, lg, lb, alpha);
	SurfFill(cx - w / 2, top, cx + w / 2 + 1, top + 2);
	for (int y = 0; y < h; ++y) {
		int half = (w * (h - 1 - y) + denom) / (2 * denom);
		if (half < 0) half = 0;
		SurfFill(cx - half, top + y, cx - half + 1, top + y + 1);
		SurfFill(cx + half, top + y, cx + half + 1, top + y + 1);
	}
	SurfFill(cx, top + h - 1, cx + 1, top + h);
	if (!g_staggerHudFont) return;
	wchar_t countdown[8]{};
	swprintf_s(countdown, 8, L"%d", seconds);
	const int tw = SurfTextWFont(g_staggerHudFont, countdown);
	const int tx = cx - tw / 2;
	const int ty = top + h / 5;
	const COLORREF tc = danger ? RGB(255, 214, 210) : RGB(48, 34, 16);
	SurfTextAt(g_staggerHudFont, tx, ty, tc, countdown);
}

void StaggerHudPaint() {
	if (!g_optStaggerHud || g_staggerTrackEnt < 1 || g_staggerTrackEnt > 64) return;
	if (!g_run.load(std::memory_order_relaxed) || !g_engine || !EngInGame()) return;
	if (!g_staggerActivityFn || g_offAnimSequence < 0 || g_offAnimCycle < 0) return;

	void* e = EntGet(g_staggerTrackEnt);
	if (!EntReadable(e) || g_offTeam < 0 || *(int*)((uint8_t*)e + g_offTeam) != 3
		|| LocalPlayEntIsDead(e)) {
		StaggerHudClear();
		return;
	}
	int animSeq = -1;
	float frac = 0.f;
	if (!StaggerHudAnimSample((uint8_t*)e, &animSeq, &frac)) {
		// Once the shove activity changes, the SI has entered its next actionable animation.
		if (g_staggerAnimSeen || GetTickCount() > g_staggerProbeUntil)
			StaggerHudClear();
		return;
	}
	g_staggerAnimSeen = true;
	g_staggerAnimSequence = animSeq;

	if (!MenuEnsureSurf()) return;
	int sw = 0, sh = 0;
	using SzFn = void(__thiscall*)(void*, int*, int*);
	static SzFn s_getSz = nullptr;
	if (!s_getSz) {
		s_getSz = (SzFn)VGet(g_surf, 35);
		if (!s_getSz || !IsExec((void*)s_getSz)) { s_getSz = nullptr; return; }
	}
	s_getSz(g_surf, &sw, &sh);
	if (sw < 80 || sh < 80 || g_offOrigin < 0 || g_offOrigin > 0x4000) return;

	const float* o = (const float*)((const uint8_t*)e + g_offOrigin);
	if (!PtrCommitted(o)) return;
	float world[3] = { o[0], o[1], o[2] };
	float lift = LocalPlayHeadLift(g_staggerTrackZc);
	if (g_offViewOffset >= 0 && g_offViewOffset <= 0x4000) {
		const float* vo = (const float*)((const uint8_t*)e + g_offViewOffset);
		if (PtrCommitted(vo) && vo[2] > 20.f && vo[2] < 120.f)
			lift = vo[2] + 2.f;
	}
	world[2] += lift;
	float sx = 0.f, sy = 0.f;
	if (!LocalPlayWorldToScreen(world, &sx, &sy, sw, sh)) return;

	const int widgetW = g_staggerHudStyle == 0 ? 10 : 36;
	const int widgetH = g_staggerHudStyle == 0 ? 58 : 46;
	int x0 = 0, y0 = 0;
	if (g_staggerHudStyle == 0) {
		const int sideGap = 34;
		const bool placeRight = (int)sx + sideGap + widgetW <= sw - 4;
		x0 = placeRight ? (int)sx + sideGap : (int)sx - sideGap - widgetW;
		y0 = (int)sy - widgetH / 2 - 10;
	} else {
		// Head-centered, above the SI HP world HUD: bar at sy-14, optional
		// name/value text above the bar. Extra gap keeps the two from touching.
		// Tank/Charger HP uses extra world lift; keep the same classes higher here.
		const int hpBarAbove = 16;
		const int hpName = (g_hudFontTall > 0 ? g_hudFontTall : 16) + 4;
		const int extra = 12;
		const int classExtra = g_staggerTrackZc == 8 ? 22 : (g_staggerTrackZc == 6 ? 10 : 0);
		x0 = (int)(sx + 0.5f) - widgetW / 2;
		y0 = (int)(sy + 0.5f) - hpBarAbove - hpName - extra - classExtra - widgetH;
	}
	if (x0 < -widgetW || y0 < -widgetH || x0 > sw || y0 > sh) return;

	if (g_staggerHudStyle == 0) {
		const int trackX = x0 + 1;
		const int trackY = y0;
		const int trackW = 7;
		const int trackH = widgetH;
		int fillH = (int)(trackH * frac + 0.5f);
		if (fillH < 0) fillH = 0;
		if (fillH > trackH) fillH = trackH;
		SurfColor(0, 0, 0, 165);
		SurfFill(trackX - 2, trackY - 2, trackX + trackW + 2, trackY + trackH + 2);
		SurfColor(36, 39, 30, 220);
		SurfFill(trackX, trackY, trackX + trackW, trackY + trackH);
		if (fillH > 0) {
			const int fillTop = trackY + trackH - fillH;
			SurfColor(255, 205, 48, 248);
			SurfFill(trackX, fillTop, trackX + trackW, trackY + trackH);
			SurfColor(255, 249, 184, 220);
			SurfFill(trackX, fillTop, trackX + trackW, fillTop + 2);
		}
		SurfColor(255, 224, 88, 115);
		SurfFill(trackX - 2, trackY, trackX, trackY + trackH);
		return;
	}

	if (!g_staggerHudFont)
		g_staggerHudFont = SurfAcquireFixedFont<18, 800, 0x010 | 0x080 | 0x200>(); // antialias + drop shadow + outline
	if (!g_staggerHudFont) return;
	int seconds = (int)ceilf(StaggerHudRemainingSeconds((uint8_t*)e, frac));
	if (seconds < 1) seconds = 1;
	if (seconds > 5) seconds = 5;
	StaggerHudDrawHourglass(x0 + widgetW / 2, y0, widgetW, widgetH, frac, seconds, 235);
}

void StaggerHudSettingsResetDefaults() {
	g_optStaggerHud = false;
	g_staggerHudStyle = 0;
}

static void StaggerHudSettingsSave(FILE* f) {
	if (!f) return;
	fprintf(f, "staggerhud=%d\n", g_optStaggerHud ? 1 : 0);
	fprintf(f, "staggerhud_style=%d\n", g_staggerHudStyle);
}
static void StaggerHudSettingsLoad(const char* key, const char* value) {
	if (!key || !value) return;
	int v = 0;
	if (!_stricmp(key, "staggerhud") && sscanf(value, "%d", &v) == 1)
		g_optStaggerHud = v != 0;
	else if (!_stricmp(key, "staggerhud_style") && sscanf(value, "%d", &v) == 1) {
		g_staggerHudStyle = v;
		if (g_staggerHudStyle < 0 || g_staggerHudStyle > 1) g_staggerHudStyle = 0;
	}
}
struct StaggerHudSettingsReg {
	StaggerHudSettingsReg() {
		SkeetoSettingsRegister({ "stagger_hud", &StaggerHudSettingsSave, &StaggerHudSettingsLoad, &StaggerHudSettingsResetDefaults });
	}
};
static StaggerHudSettingsReg g_staggerHudSettingsReg;
