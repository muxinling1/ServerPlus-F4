#include "clientux/system/skeeto_tank_predict.h"
#include "clientux/system/skeeto_tank_predict_externs.h"
#include "bus/skeeto_proxy_bridge.h"
#include "shared/skeeto_trace_types.h"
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

// =============================================================================
static constexpr int kWorldTankPredictMax = 4;
static constexpr int kWorldTankPredictPunchActCap = 8;
static constexpr int kWorldTankPredictThrowActCap = 8;
static constexpr int kWorldTankPredictGestSlots = 7;

// g_offTankEyeAngles / g_offTankAngRotation — defined in skeeto_globals.cpp; bridge externs.

struct WorldTankPredictSlot {
	int ent = 0;
	int lookAtEnt = 0;
	float origin[3]{};
	float anchor[3]{};
	float yawDeg = 0.f;
	bool haveFacing = false;
	bool facingLowConf = false;
	bool punchActive = false;
	int punchSeq = -1;
	float punchLastCycle = 0.f;
	float punchEnd = 0.f;
	float punchDur = 2.f;
	float distSq = 0.f;
	bool valid = false;
	bool gestPrimed = false;
	int gestSeq[kWorldTankPredictGestSlots]{};
	float gestStart[kWorldTankPredictGestSlots]{};
};

static WorldTankPredictSlot g_wtpSlots[kWorldTankPredictMax]{};
int g_wtpSlotCount = 0;
static int g_wtpPunchActs[kWorldTankPredictPunchActCap]{};
static int g_wtpPunchActN = 0;
static int g_wtpThrowActs[kWorldTankPredictThrowActCap]{};
static int g_wtpThrowActN = 0;
static int g_wtpClassLogLeft = 16;

static float g_wtpWindup = 0.5f;
static float g_wtpSwingInterval = 1.5f;
static float g_wtpSwingRange = 0.f;
static float g_wtpSwingArc = 0.f;
static bool g_wtpHaveRange = false;
static bool g_wtpHaveArc = false;
static DWORD g_wtpCvarNextAt = 0;
static bool g_wtpDiagCvarsLogged = false;
static int g_wtpDiagSampleLeft = 8;

bool WorldTankPredictWanted() {
	return g_optWorldTankPredict
		&& (g_optWorldTankPredictTimer || g_optWorldTankPredictFacing
			|| g_optWorldTankPredictRange || g_optWorldTankPredictTarget)
		&& !g_optHideAllWorldHud && !g_optPauseSampling
		&& g_run.load(std::memory_order_relaxed) && SkeetoFeaturesOn();
}

void WorldTankPredictClear() {
	memset(g_wtpSlots, 0, sizeof(g_wtpSlots));
	g_wtpSlotCount = 0;
	memset(g_wtpPunchActs, 0, sizeof(g_wtpPunchActs));
	g_wtpPunchActN = 0;
	memset(g_wtpThrowActs, 0, sizeof(g_wtpThrowActs));
	g_wtpThrowActN = 0;
}

void WorldTankPredictClearPunch(WorldTankPredictSlot& s) {
	s.punchActive = false;
	s.punchSeq = -1;
	s.punchLastCycle = 0.f;
	s.punchEnd = 0.f;
	s.punchDur = 2.f;
}

// Same proven path as ShoveIntervalCvar / NetGraph: CvarFind + CvarReadPair (layout pick).
static float WorldTankPredictReadCvarFloat(const char* name, float lo, float hi, bool* found) {
	if (found) *found = false;
	void* var = CvarFind(name);
	if (!var) return 0.f;
	int n = 0;
	float f = 0.f;
	if (!CvarReadPair(var, &n, &f)) return 0.f;
	if (!(f == f) || f < lo || f > hi) return 0.f;
	if (found) *found = true;
	return f;
}

void WorldTankPredictRefreshCvars(DWORD now) {
	if (g_wtpCvarNextAt && (LONG)(now - g_wtpCvarNextAt) < 0) return;
	g_wtpCvarNextAt = now + 500u;
	bool okW = false, okI = false, okR = false, okA = false;
	// Valve default tank_windup_time is 0 — lo must allow 0.
	const float windup = WorldTankPredictReadCvarFloat("tank_windup_time", 0.f, 5.f, &okW);
	const float interval = WorldTankPredictReadCvarFloat("tank_swing_interval", 0.2f, 10.f, &okI);
	const float range = WorldTankPredictReadCvarFloat("tank_swing_range", 1.f, 512.f, &okR);
	const float arc = WorldTankPredictReadCvarFloat("tank_swing_arc", 1.f, 360.f, &okA);
	g_wtpWindup = okW ? windup : 0.5f;
	g_wtpSwingInterval = okI ? interval : 1.5f;
	g_wtpHaveRange = okR;
	g_wtpHaveArc = okA;
	g_wtpSwingRange = okR ? range : 0.f;
	g_wtpSwingArc = okA ? arc : 0.f;
	if (!g_wtpDiagCvarsLogged) {
		g_wtpDiagCvarsLogged = true;
		Log("world-tank-predict: cvars W=%d/%.2f I=%d/%.2f R=%d/%.1f A=%d/%.1f gestSeqOff=%d",
			okW ? 1 : 0, g_wtpWindup, okI ? 1 : 0, g_wtpSwingInterval,
			okR ? 1 : 0, g_wtpSwingRange, okA ? 1 : 0, g_wtpSwingArc,
			g_offNetGestureSequence);
	}
}

static float WorldTankPredictPunchDuration() {
	float d = g_wtpWindup + g_wtpSwingInterval;
	if (!(d > 0.2f) || d > 12.f) d = 2.f;
	return d;
}

void WorldTankPredictLearnAct(int* cache, int* count, int cap, int act) {
	if (act <= 0 || !cache || !count || *count < 0) return;
	for (int i = 0; i < *count; ++i) {
		if (cache[i] == act) return;
	}
	if (*count >= cap) return;
	cache[(*count)++] = act;
}

bool WorldTankPredictActKnown(const int* cache, int count, int act) {
	if (act <= 0) return false;
	for (int i = 0; i < count; ++i) {
		if (cache[i] == act) return true;
	}
	return false;
}

static int WorldTankPredictActivityOf(void* animating, int seq) {
	if (!g_staggerActivityFn || !animating || seq < 0 || seq > 4096) return 0;
	int activity = 0;
	__try {
		activity = g_staggerActivityFn(animating, seq);
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		g_staggerActivityFn = nullptr;
		return 0;
	}
	return activity > 0 ? activity : 0;
}

bool WorldTankPredictIsPunchSeq(int seq) {
	return seq >= 33 && seq <= 47;
}

bool WorldTankPredictIsThrowSeq(int seq) {
	return seq >= 48 && seq <= 51;
}

// 0=other, 1=punch, 2=throw.
// Stock Visual punch catalog is 33..47. Allow bootstrap by that seq range even when
// GetSequenceActivity returns 0 (resolver missing/hostile on some Tank models).
// Sequences outside 33..47 still require a learned positive activity.
static int WorldTankPredictClassify(void* ent, int seq, int* actOut) {
	if (actOut) *actOut = 0;
	if (!ent || seq < 0 || seq > 4096) return 0;
	StaggerHudResolveActivityFn();
	const int act = WorldTankPredictActivityOf(ent, seq);
	if (actOut) *actOut = act;

	if (WorldTankPredictIsThrowSeq(seq)) {
		if (act > 0) WorldTankPredictLearnAct(g_wtpThrowActs, &g_wtpThrowActN, kWorldTankPredictThrowActCap, act);
		return 2;
	}
	if (act > 0 && WorldTankPredictActKnown(g_wtpThrowActs, g_wtpThrowActN, act))
		return 2;

	if (WorldTankPredictIsPunchSeq(seq)) {
		if (act > 0) WorldTankPredictLearnAct(g_wtpPunchActs, &g_wtpPunchActN, kWorldTankPredictPunchActCap, act);
		return 1;
	}
	if (act > 0 && WorldTankPredictActKnown(g_wtpPunchActs, g_wtpPunchActN, act))
		return 1;
	return 0;
}

bool WorldTankPredictReadYaw(void* ent, float* yawOut, bool* lowConfOut) {
	if (!yawOut || !lowConfOut || !ent) return false;
	*lowConfOut = false;
	float ang[3]{};
	if (g_offTankEyeAngles >= 0 && g_offTankEyeAngles <= 0x3FF0
		&& EntReadBlock(ent, g_offTankEyeAngles, ang, sizeof(ang))) {
		if (ang[1] == ang[1] && ang[1] > -720.f && ang[1] < 720.f) {
			*yawOut = ang[1];
			return true;
		}
	}
	if (g_offTankAngRotation >= 0 && g_offTankAngRotation <= 0x3FF0
		&& EntReadBlock(ent, g_offTankAngRotation, ang, sizeof(ang))) {
		if (ang[1] == ang[1] && ang[1] > -720.f && ang[1] < 720.f) {
			*yawOut = ang[1];
			*lowConfOut = true;
			return true;
		}
	}
	return false;
}

bool WorldTankPredictReadAliveTeam(void* ent, int wantTeam) {
	int team = 0;
	uint8_t life = 1;
	if (!EntRead(ent, g_offTeam, &team) || team != wantTeam) return false;
	if (g_offLifeState >= 0 && g_offLifeState <= 0x4000) {
		if (!EntRead(ent, g_offLifeState, &life) || life != 0) return false;
	} else if (LocalPlayEntIsDead(ent)) {
		return false;
	}
	return true;
}

void WorldTankPredictStartPunch(WorldTankPredictSlot& s, int ent, int seq, int act,
	float punchDur, float curTime, const char* src) {
	s.punchActive = true;
	s.punchSeq = seq;
	s.punchDur = punchDur;
	s.punchEnd = (curTime > 0.f ? curTime : 0.f) + punchDur;
	s.punchLastCycle = 0.f;
	if (g_wtpClassLogLeft > 0) {
		--g_wtpClassLogLeft;
		Log("world-tank-predict: ent=%d punch onset seq=%d act=%d dur=%.2f src=%s",
			ent, seq, act, punchDur, src ? src : "-");
	}
}

// Proven Recv array (same family TongueCut uses). Detects moving punches that stay on
// mainline Idle/Run while the claw gesture lives in m_NetGestureSequence[7].
static int WorldTankPredictScanGestures(void* e, WorldTankPredictSlot& s, int ent,
	float punchDur, float curTime) {
	if (!e || g_offNetGestureSequence < 0 || g_offNetGestureSequence > 0x4000) return 0;
	if (g_offNetGestureStartTime < 0 || g_offNetGestureStartTime > 0x4000) return 0;
	const uint8_t* b = (const uint8_t*)e;
	const int* seqs = (const int*)(b + g_offNetGestureSequence);
	const float* starts = (const float*)(b + g_offNetGestureStartTime);
	if (!PtrCommitted(seqs) || !PtrCommitted(seqs + 6)
		|| !PtrCommitted(starts) || !PtrCommitted(starts + 6))
		return 0;

	int kind = 0; // 0 none, 1 punch onset, 2 throw seen
	for (int i = 0; i < kWorldTankPredictGestSlots; ++i) {
		const int gseq = seqs[i];
		const float gst = starts[i];
		if (!s.gestPrimed) {
			s.gestSeq[i] = gseq;
			s.gestStart[i] = gst;
			continue;
		}
		const int oldSeq = s.gestSeq[i];
		const float oldSt = s.gestStart[i];
		const bool changed = (gseq != oldSeq) || (gst != oldSt);
		s.gestSeq[i] = gseq;
		s.gestStart[i] = gst;
		if (!changed) continue;
		if (WorldTankPredictIsThrowSeq(gseq)) {
			kind = 2;
			if (g_wtpClassLogLeft > 0) {
				--g_wtpClassLogLeft;
				Log("world-tank-predict: ent=%d gest throw slot=%d seq=%d", ent, i, gseq);
			}
			continue;
		}
		if (!WorldTankPredictIsPunchSeq(gseq)) continue;
		// Fresh onset: sequence entered punch catalog or start time restarted.
		const bool freshStart = gst > 0.f && curTime > 0.f
			&& (curTime - gst) >= -0.25f && (curTime - gst) < punchDur + 0.35f;
		if (!freshStart) continue;
		if (kind != 2) kind = 1;
		if (g_optWorldTankPredictTimer) {
			const bool newOnset = !s.punchActive || s.punchSeq != gseq || gst != oldSt
				|| WorldTankPredictIsThrowSeq(oldSeq) || !WorldTankPredictIsPunchSeq(oldSeq);
			if (newOnset)
				WorldTankPredictStartPunch(s, ent, gseq, 0, punchDur, curTime, "net-gesture");
		}
	}
	s.gestPrimed = true;
	return kind;
}

void WorldTankPredictSample(DWORD now) {
	if (!WorldTankPredictWanted() || !g_engine || !EngInGame() || EngDrawingLoading()) {
		WorldTankPredictClear();
		g_wtpDiagCvarsLogged = false;
		g_wtpDiagSampleLeft = 8;
		return;
	}
	if (g_offOrigin < 0 || g_offOrigin > 0x4000 || g_offTeam < 0 || g_offZombieClass < 0) {
		WorldTankPredictClear();
		return;
	}
	StaggerHudResolveActivityFn();
	WorldTankPredictRefreshCvars(now);
	const float punchDur = WorldTankPredictPunchDuration();
	const float curTime = EngClientCurTime();

	float localOrigin[3]{};
	bool haveLocal = false;
	const int localEnt = EngLocal();
	if (localEnt > 0 && localEnt <= 64) {
		void* me = EntGet(localEnt);
		if (EntReadable(me) && EntReadBlock(me, g_offOrigin, localOrigin, sizeof(localOrigin)))
			haveLocal = true;
	}

	WorldTankPredictSlot cand[32]{};
	int candN = 0;
	for (int ent = 1; ent <= 32 && candN < 32; ++ent) {
		if (EntNetDormant(ent)) continue;
		void* e = EntGet(ent);
		if (!EntReadable(e) || !EntLive(e)) continue;
		int zc = 0;
		if (!EntRead(e, g_offZombieClass, &zc) || zc != 8) continue;
		if (!WorldTankPredictReadAliveTeam(e, 3)) continue;

		float origin[3]{};
		if (!EntReadBlock(e, g_offOrigin, origin, sizeof(origin))) continue;

		WorldTankPredictSlot& s = cand[candN];
		s = {};
		s.ent = ent;
		s.origin[0] = origin[0]; s.origin[1] = origin[1]; s.origin[2] = origin[2];
		s.anchor[0] = origin[0]; s.anchor[1] = origin[1]; s.anchor[2] = origin[2];
		float lift = 72.f;
		if (g_offViewOffset >= 0 && g_offViewOffset <= 0x4000) {
			float vo[3]{};
			if (EntReadBlock(e, g_offViewOffset, vo, sizeof(vo)) && vo[2] > 20.f && vo[2] < 140.f)
				lift = vo[2] + 2.f;
		}
		s.anchor[2] += lift;
		if (haveLocal) {
			const float dx = origin[0] - localOrigin[0];
			const float dy = origin[1] - localOrigin[1];
			const float dz = origin[2] - localOrigin[2];
			s.distSq = dx * dx + dy * dy + dz * dz;
		} else {
			s.distSq = (float)candN;
		}

		s.haveFacing = WorldTankPredictReadYaw(e, &s.yawDeg, &s.facingLowConf);

		if (g_optWorldTankPredictTarget && g_offTankLookAtPlayer >= 0 && g_offTankLookAtPlayer <= 0x4000) {
			int rawHandle = 0;
			if (EntRead(e, g_offTankLookAtPlayer, &rawHandle)) {
				const int targetEnt = EntIndexFromHandle(rawHandle);
				if (targetEnt > 0 && targetEnt <= 64) {
					void* target = EntGet(targetEnt);
					if (WorldTankPredictReadAliveTeam(target, 2))
						s.lookAtEnt = targetEnt;
				}
			}
		}

		// Carry previous punch timer + gesture prime across samples for the same ent.
		for (int i = 0; i < g_wtpSlotCount; ++i) {
			if (g_wtpSlots[i].ent == ent) {
				if (g_wtpSlots[i].punchActive) {
					s.punchActive = g_wtpSlots[i].punchActive;
					s.punchSeq = g_wtpSlots[i].punchSeq;
					s.punchLastCycle = g_wtpSlots[i].punchLastCycle;
					s.punchEnd = g_wtpSlots[i].punchEnd;
					s.punchDur = g_wtpSlots[i].punchDur;
				}
				s.gestPrimed = g_wtpSlots[i].gestPrimed;
				memcpy(s.gestSeq, g_wtpSlots[i].gestSeq, sizeof(s.gestSeq));
				memcpy(s.gestStart, g_wtpSlots[i].gestStart, sizeof(s.gestStart));
				break;
			}
		}

		int seq = -1;
		float cycle = 0.f;
		bool haveAnim = false;
		if (g_offAnimSequence >= 0 && g_offAnimSequence <= 0x3FF0
			&& g_offAnimCycle >= 0 && g_offAnimCycle <= 0x3FF0
			&& EntRead(e, g_offAnimSequence, &seq) && EntRead(e, g_offAnimCycle, &cycle)
			&& seq >= 0 && seq <= 4096 && cycle == cycle && cycle >= -0.05f && cycle <= 1.25f) {
			haveAnim = true;
			if (cycle < 0.f) cycle = 0.f;
			if (cycle > 1.f) cycle = 1.f;
		}

		const int gestKind = WorldTankPredictScanGestures(e, s, ent, punchDur, curTime);
		if (gestKind == 2)
			WorldTankPredictClearPunch(s);

		if (haveAnim) {
			int act = 0;
			const int kind = WorldTankPredictClassify(e, seq, &act);
			if (g_wtpDiagSampleLeft > 0) {
				--g_wtpDiagSampleLeft;
				Log("world-tank-predict: sample ent=%d seq=%d act=%d kind=%d punch=%d look=%d gest=%d",
					ent, seq, act, kind, s.punchActive ? 1 : 0, s.lookAtEnt, gestKind);
			}
			if (kind == 2) {
				if (s.punchActive && g_wtpClassLogLeft > 0) {
					--g_wtpClassLogLeft;
					Log("world-tank-predict: ent=%d clear-punch throw seq=%d act=%d", ent, seq, act);
				}
				WorldTankPredictClearPunch(s);
			} else if (kind == 1 && g_optWorldTankPredictTimer) {
				const bool newOnset = !s.punchActive || s.punchSeq != seq
					|| cycle + 0.20f < s.punchLastCycle;
				if (newOnset)
					WorldTankPredictStartPunch(s, ent, seq, act, punchDur, curTime, "mainline");
				s.punchLastCycle = cycle;
			} else if (s.punchActive && curTime > 0.f && curTime >= s.punchEnd) {
				WorldTankPredictClearPunch(s);
			}
		} else if (s.punchActive && curTime > 0.f && curTime >= s.punchEnd) {
			WorldTankPredictClearPunch(s);
		}

		s.valid = true;
		++candN;
	}

	// Keep at most 4 nearest Tanks.
	for (int i = 0; i < candN; ++i) {
		for (int j = i + 1; j < candN; ++j) {
			if (cand[j].distSq < cand[i].distSq) {
				WorldTankPredictSlot tmp = cand[i];
				cand[i] = cand[j];
				cand[j] = tmp;
			}
		}
	}
	g_wtpSlotCount = candN < kWorldTankPredictMax ? candN : kWorldTankPredictMax;
	for (int i = 0; i < g_wtpSlotCount; ++i)
		g_wtpSlots[i] = cand[i];
	for (int i = g_wtpSlotCount; i < kWorldTankPredictMax; ++i)
		g_wtpSlots[i] = {};
}

void WorldTankPredictThickLine(int x0, int y0, int x1, int y1, int thickness) {
	if (thickness < 1) thickness = 1;
	const int dx = x1 - x0, dy = y1 - y0;
	const int adx = dx < 0 ? -dx : dx, ady = dy < 0 ? -dy : dy;
	if (adx >= ady) {
		for (int i = 0; i < thickness; ++i)
			SurfLine(x0, y0 + i - thickness / 2, x1, y1 + i - thickness / 2);
	} else {
		for (int i = 0; i < thickness; ++i)
			SurfLine(x0 + i - thickness / 2, y0, x1 + i - thickness / 2, y1);
	}
}

void WorldTankPredictDrawBar(float sx, float syBot, float remainFrac) {
	// Screen-space minimum size so the bar stays readable like Visual's stopwatch,
	// instead of vanishing into a 1px world stub at mid distance.
	float h = 78.f;
	float w = 12.f;
	const int trackW = (int)(w + 0.5f);
	const int trackH = (int)(h + 0.5f);
	const int x0 = (int)(sx + 0.5f) + 38;
	const int y0 = (int)(syBot + 0.5f) - trackH + 28;
	if (remainFrac < 0.f) remainFrac = 0.f;
	if (remainFrac > 1.f) remainFrac = 1.f;
	int fillH = (int)(trackH * remainFrac + 0.5f);
	if (fillH < 0) fillH = 0;
	if (fillH > trackH) fillH = trackH;
	SurfColor(0, 0, 0, 170);
	SurfFill(x0 - 3, y0 - 3, x0 + trackW + 3, y0 + trackH + 3);
	SurfColor(12, 28, 40, 230);
	SurfFill(x0, y0, x0 + trackW, y0 + trackH);
	if (fillH > 0) {
		const int fillTop = y0 + trackH - fillH;
		SurfColor(70, 220, 255, 250);
		SurfFill(x0, fillTop, x0 + trackW, y0 + trackH);
		SurfColor(210, 250, 255, 230);
		SurfFill(x0, fillTop, x0 + trackW, fillTop + 3);
	}
	SurfColor(90, 210, 245, 160);
	SurfFill(x0 - 3, y0, x0, y0 + trackH);
}


// Thin ground sector (first-draw style): 12-seg outer arc + two side rays,
// 1px SurfLine, z+4, modest alpha. Only when live range+arc and facing exist.
void WorldTankPredictDrawSector(int sw, int sh, const float* origin, float yawDeg,
	float range, float arcDeg) {
	if (!origin || sw < 80 || sh < 80) return;
	if (!(range >= 1.f) || range > 512.f) return;
	if (!(arcDeg >= 1.f) || arcDeg > 360.f) return;
	const float half = arcDeg * 0.5f;
	const float yaw0 = yawDeg - half;
	const float yaw1 = yawDeg + half;
	const float z = origin[2] + 4.f;
	constexpr int kSeg = 12;
	auto pointAt = [&](float yaw, float r, float out[3]) {
		const float rad = yaw * 0.01745329251994329577f;
		out[0] = origin[0] + cosf(rad) * r;
		out[1] = origin[1] + sinf(rad) * r;
		out[2] = z;
	};
	auto thinSeg = [&](const float* a, const float* b) {
		float sx0 = 0.f, sy0 = 0.f, sx1 = 0.f, sy1 = 0.f;
		if (!LocalPlayWorldToScreen(a, &sx0, &sy0, sw, sh)) return;
		if (!LocalPlayWorldToScreen(b, &sx1, &sy1, sw, sh)) return;
		SurfLine((int)(sx0 + 0.5f), (int)(sy0 + 0.5f),
			(int)(sx1 + 0.5f), (int)(sy1 + 0.5f));
	};
	float p0[3]{}, p1[3]{};
	SurfColor(50, 230, 255, 140);
	for (int i = 0; i < kSeg; ++i) {
		const float a0 = yaw0 + (yaw1 - yaw0) * ((float)i / (float)kSeg);
		const float a1 = yaw0 + (yaw1 - yaw0) * ((float)(i + 1) / (float)kSeg);
		pointAt(a0, range, p0);
		pointAt(a1, range, p1);
		thinSeg(p0, p1);
	}
	float center[3] = { origin[0], origin[1], z };
	SurfColor(70, 220, 255, 130);
	pointAt(yaw0, range, p0);
	thinSeg(center, p0);
	pointAt(yaw1, range, p0);
	thinSeg(center, p0);
}

void WorldTankPredictDrawArrow(int sw, int sh, const float* origin, float yawDeg, bool lowConf) {
	const float rad = yawDeg * 0.01745329251994329577f;
	const float fx = cosf(rad), fy = sinf(rad);
	const float len = 48.f;
	float tip[3] = { origin[0] + fx * len, origin[1] + fy * len, origin[2] + 8.f };
	float base[3] = { origin[0], origin[1], origin[2] + 8.f };
	float sx0 = 0.f, sy0 = 0.f, sx1 = 0.f, sy1 = 0.f;
	if (!LocalPlayWorldToScreen(base, &sx0, &sy0, sw, sh)) return;
	if (!LocalPlayWorldToScreen(tip, &sx1, &sy1, sw, sh)) return;
	const int a = lowConf ? 110 : 180;
	SurfColor(70, 210, 255, a);
	SurfLine((int)(sx0 + 0.5f), (int)(sy0 + 0.5f),
		(int)(sx1 + 0.5f), (int)(sy1 + 0.5f));
	const float dx = sx1 - sx0, dy = sy1 - sy0;
	const float L = sqrtf(dx * dx + dy * dy);
	if (L < 4.f) return;
	const float ux = dx / L, uy = dy / L;
	const float px = -uy, py = ux;
	const float back = 7.f, side = 4.f;
	const float ax = sx1 - ux * back + px * side;
	const float ay = sy1 - uy * back + py * side;
	const float bx = sx1 - ux * back - px * side;
	const float by = sy1 - uy * back - py * side;
	SurfLine((int)(sx1 + 0.5f), (int)(sy1 + 0.5f), (int)(ax + 0.5f), (int)(ay + 0.5f));
	SurfLine((int)(sx1 + 0.5f), (int)(sy1 + 0.5f), (int)(bx + 0.5f), (int)(by + 0.5f));
}

void WorldTankPredictDrawTargetLine(int sw, int sh, const float* fromAnchor, int lookAtEnt) {
	if (lookAtEnt < 1 || lookAtEnt > 64 || g_offOrigin < 0) return;
	void* target = EntGet(lookAtEnt);
	if (!WorldTankPredictReadAliveTeam(target, 2)) return;
	float to[3]{};
	if (!EntReadBlock(target, g_offOrigin, to, sizeof(to))) return;
	if (g_offViewOffset >= 0 && g_offViewOffset <= 0x4000) {
		float vo[3]{};
		if (EntReadBlock(target, g_offViewOffset, vo, sizeof(vo)) && vo[2] > 20.f && vo[2] < 120.f)
			to[2] += vo[2] * 0.55f;
		else
			to[2] += 40.f;
	} else {
		to[2] += 40.f;
	}
	float sx0 = 0.f, sy0 = 0.f, sx1 = 0.f, sy1 = 0.f;
	if (!LocalPlayWorldToScreen(fromAnchor, &sx0, &sy0, sw, sh)) return;
	if (!LocalPlayWorldToScreen(to, &sx1, &sy1, sw, sh)) return;
	SurfColor(90, 220, 255, 210);
	WorldTankPredictThickLine((int)(sx0 + 0.5f), (int)(sy0 + 0.5f),
		(int)(sx1 + 0.5f), (int)(sy1 + 0.5f), 2);
}

void WorldTankPredictPaint() {
	if (!WorldTankPredictWanted()) {
		WorldTankPredictClear();
		return;
	}
	if (!g_run.load(std::memory_order_relaxed) || !g_engine || !EngInGame()) return;

	const DWORD now = GetTickCount();
	WorldTankPredictSample(now);
	if (g_wtpSlotCount <= 0) return;
	if (!MenuEnsureSurf()) return;
	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh) || sw < 80 || sh < 80) return;

	const float curTime = EngClientCurTime();
	for (int i = 0; i < g_wtpSlotCount; ++i) {
		const WorldTankPredictSlot& s = g_wtpSlots[i];
		if (!s.valid || s.ent < 1) continue;

		float sx = 0.f, sy = 0.f;
		const bool gotAnchor = LocalPlayWorldToScreen(s.anchor, &sx, &sy, sw, sh);

		if (g_optWorldTankPredictTimer && s.punchActive && gotAnchor && curTime > 0.f) {
			float remain = s.punchEnd - curTime;
			if (remain < 0.f) remain = 0.f;
			float frac = s.punchDur > 0.05f ? (remain / s.punchDur) : 0.f;
			WorldTankPredictDrawBar(sx, sy, frac);
		}

		if (g_optWorldTankPredictFacing && s.haveFacing)
			WorldTankPredictDrawArrow(sw, sh, s.origin, s.yawDeg, s.facingLowConf);

		if (g_optWorldTankPredictRange && s.haveFacing && g_wtpHaveRange && g_wtpHaveArc)
			WorldTankPredictDrawSector(sw, sh, s.origin, s.yawDeg, g_wtpSwingRange, g_wtpSwingArc);

		if (g_optWorldTankPredictTarget && s.lookAtEnt > 0 && gotAnchor)
			WorldTankPredictDrawTargetLine(sw, sh, s.anchor, s.lookAtEnt);
	}
}

#include "settings/skeeto_settings_registry.h"
void TankPredictSettingsResetDefaults() {
	g_optWorldTankPredict = false;
	g_optWorldTankPredictTimer = true;
	g_optWorldTankPredictFacing = true;
	g_optWorldTankPredictRange = true;
	g_optWorldTankPredictTarget = true;
}

static void TankPredictSettingsSave(FILE* f) {
	if (!f) return;
	fprintf(f, "world_tank_predict=%d\n", g_optWorldTankPredict ? 1 : 0);
	fprintf(f, "world_tank_predict_timer=%d\n", g_optWorldTankPredictTimer ? 1 : 0);
	fprintf(f, "world_tank_predict_facing=%d\n", g_optWorldTankPredictFacing ? 1 : 0);
	fprintf(f, "world_tank_predict_range=%d\n", g_optWorldTankPredictRange ? 1 : 0);
	fprintf(f, "world_tank_predict_target=%d\n", g_optWorldTankPredictTarget ? 1 : 0);
}
static void TankPredictSettingsLoad(const char* key, const char* value) {
	if (!key || !value) return;
	int v = 0;
	if (!_stricmp(key, "world_tank_predict") && sscanf(value, "%d", &v) == 1)
		g_optWorldTankPredict = v != 0;
	else if (!_stricmp(key, "world_tank_predict_timer") && sscanf(value, "%d", &v) == 1)
		g_optWorldTankPredictTimer = v != 0;
	else if (!_stricmp(key, "world_tank_predict_facing") && sscanf(value, "%d", &v) == 1)
		g_optWorldTankPredictFacing = v != 0;
	else if (!_stricmp(key, "world_tank_predict_range") && sscanf(value, "%d", &v) == 1)
		g_optWorldTankPredictRange = v != 0;
	else if (!_stricmp(key, "world_tank_predict_target") && sscanf(value, "%d", &v) == 1)
		g_optWorldTankPredictTarget = v != 0;
}
struct TankPredictSettingsReg {
	TankPredictSettingsReg() {
		SkeetoSettingsRegister({ "tank_predict", &TankPredictSettingsSave, &TankPredictSettingsLoad, &TankPredictSettingsResetDefaults });
	}
};
static TankPredictSettingsReg g_tankPredictSettingsReg;
