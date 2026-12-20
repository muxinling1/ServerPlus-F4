#include "clientux/system/skeeto_throw_land.h"
#include "shared/skeeto_animation_clock.h"
#include "clientux/system/skeeto_throw_land_externs.h"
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
// Client UX — throwable landing preview (molotov / pipe / bile).
// Pure client draw. miuwiki_projectilepredict 1.25 (Miuwiki / TogawaSakiko):
// analytic arcs, swept hulls, fractional impacts and bottle/pipe touch rules.
// Server SDKCalls and beam entities are not used; all traces stay on Paint.
// =============================================================================
enum : unsigned {
	kContentsGrate = 0x8,
	kMaskThrowLand = 0x0200420B, // reference plugin's projectile solid mask
	kMaskThrowSpawn = kContentsSolid | kContentsMoveable | kContentsMonster | kContentsWindow | kContentsGrate,
};

int ClientUxLocalThrowableKind(void** localPawn, int* weaponHandle) {
	// 0=none 1=molotov 2=pipe 3=bile (different combat-entity touch rule).
	// Cache by weapon handle — never EntIndexOf (that scans the whole entlist every paint).
	static int s_lastHandle = 0;
	static int s_lastKind = 0;
	static unsigned s_epoch = 0;
	*localPawn = nullptr;
	*weaponHandle = 0;
	// Reuse this Paint's pawn snapshot; a dead/spectating pawn can still retain
	// an active-weapon handle for a short time after death.
	if (g_dbgLifeState.load(std::memory_order_relaxed) != 0) return 0;
	const unsigned epoch = SiDamageEpoch();
	if (s_epoch != epoch) {
		s_epoch = epoch;
		s_lastHandle = 0;
		s_lastKind = 0;
	}
	int local = EngLocal();
	if (local <= 0) return 0;
	void* me = EntGet(local);
	int h = 0;
	if (!EntRead(me, g_offActiveWeapon, &h)) return 0;
	*localPawn = me;
	*weaponHandle = h;
	if (h == s_lastHandle) return s_lastKind;
	if (h == -1 || h == 0) {
		s_lastHandle = h;
		s_lastKind = 0;
		return 0;
	}
	const int idx = EntIndexFromHandle(h);
	if (idx <= 0) return 0;
	void* wep = EntGet(idx);
	if (!EntReadable(wep)) return 0;
	const char* cn = EntNetClassName(idx);
	if (!cn || !cn[0]) return 0;
	// A newly received handle can precede its client entity/class. Cache only
	// a resolved classification; otherwise the same handle would stay "none".
	s_lastHandle = h;
	s_lastKind = 0;
	if (strstr(cn, "Molotov"))
		s_lastKind = 1;
	else if (strstr(cn, "PipeBomb") || strstr(cn, "Pipebomb"))
		s_lastKind = 2;
	else if (strstr(cn, "VomitJar") || strstr(cn, "Vomitjar"))
		s_lastKind = 3;
	return s_lastKind;
}

// Paint only while an armed preview exists: one serial-checked lookup and one
// guarded float read. Native BeginThrow (client.dll 102313f0) sets this timer;
// holster (10230fa0) clears it. Mouse release alone does not prove a throw.
// x86 client.dll SHA256 c0a8e1e88f7312db11bcfd4b0ec574d224a34b2d9a615d6088b28335eeb4af1f.
bool ClientUxThrowAccepted(int weaponHandle) {
	if (g_offThrowTime < 0) return false;
	void* weapon = EntFromHandle(weaponHandle);
	float throwTime = 0.f;
	return g_handleLookupState == 1 && weapon
		&& EntRead(weapon, g_offThrowTime, &throwTime) && throwTime > 0.f;
}

float ClientUxSvGravity() {
	void* cv = CvarFind("sv_gravity");
	if (!cv) return 800.f;
	int n = 0; float f = 0.f;
	if (!CvarReadPair(cv, &n, &f)) return 800.f;
	if (f >= -4000.f && f <= 4000.f) return f;
	if (n >= -4000 && n <= 4000) return (float)n;
	return 800.f;
}

static constexpr int kThrowPathMax = 128;
static constexpr DWORD kThrowLingerMs = 4000;
static constexpr float kThrowGravityScale = 0.4f;
static constexpr float kThrowStepSec = 0.016666f;
static constexpr float kThrowHullSize = 1.25f;
static constexpr int kThrowBatchSteps = 6;
static constexpr int kThrowSegmentSteps = 200;
static constexpr int kThrowMaxSegments = 12;
static constexpr unsigned kThrowTraceBudget = 192;
static constexpr unsigned kThrowCandidateBudget = 4096;

// IHandleEntity::GetRefEHandle is already used by EntIndexOf / handle lookup.
// No player-slot fallback scan: static props have no matching client-list entry.
int ClientUxThrowEntityIndex(void* ent) {
	if (!ent) return 0;
	using Fn = const unsigned long*(__thiscall*)(void*);
	auto fn = (Fn)VGet(ent, 2);
	if (!fn || !IsExec((void*)fn)) return 0;
	unsigned long handle = 0;
	if (!skmem::Copy(&handle, fn(ent), sizeof(handle))) return 0;
	const int idx = (int)(handle & 0xFFF);
	return (idx > 0 && idx < 2048 && EntGet(idx) == ent) ? idx : 0;
}

enum : unsigned {
	kThrowEntityPlayer = 1,
	kThrowEntityCombat = 2,
	kThrowEntityBreakable = 4,
	kThrowEntityIgnore = 8,
};

struct ClientUxThrowFilter {
	struct Entry { void* ent = nullptr; int index = 0; unsigned flags = 0; };
	void* skip = nullptr;
	void* ignore = nullptr;
	bool projectile = false;
	bool limited = false;
	unsigned candidates = 0;
	// One simulation owns this fixed direct-mapped cache. Repeated hulls reuse
	// class/collision-group reads; no cache survives entity or map lifetimes.
	Entry cache[32]{};

	const Entry& Describe(void* ent) {
		Entry& entry = cache[((uintptr_t)ent >> 4) & 31];
		if (entry.ent == ent) return entry;
		entry = { ent, ClientUxThrowEntityIndex(ent), 0 };
		if (!entry.index) return entry;
		const char* cn = EntNetClassName(entry.index);
		if (cn) {
			if (!strcmp(cn, "CTerrorPlayer") || !strcmp(cn, "CBasePlayer") || !strcmp(cn, "CCSPlayer"))
				entry.flags |= kThrowEntityPlayer | kThrowEntityCombat;
			else if (IsCommonInfectedClass(cn))
				entry.flags |= kThrowEntityCombat;
			if (!strcmp(cn, "CBreakable") || !strcmp(cn, "CBreakableSurface"))
				entry.flags |= kThrowEntityBreakable;
			if (!strcmp(cn, "CGrenadeLauncher_Projectile")
				|| !strcmp(cn, "CFuncPlayerInfectedClip") || !strcmp(cn, "CFuncPlayerGhostInfectedClip")
				|| !strcmp(cn, "CEnvPhysicsBlocker") || !strcmp(cn, "CEnvPlayerBlocker")
				|| !strcmp(cn, "CFuncClipVPhysics"))
				entry.flags |= kThrowEntityIgnore;
		}
		if (!(entry.flags & kThrowEntityPlayer) && g_offThrowCollisionGroup >= 0) {
			int group = 0;
			if (EntRead(ent, g_offThrowCollisionGroup, &group) && (group == 1 || group == 12 || group == 20))
				entry.flags |= kThrowEntityIgnore; // debris / vehicle clip / infected clip
		}
		return entry;
	}

	virtual bool ShouldHitEntity(void* ent, int) {
		++candidates;
		if (ent == skip || (ignore && ent == ignore)) return false;
		if (!projectile) return true; // spawn hull uses ordinary MASK_SOLID
		if (candidates > kThrowCandidateBudget) {
			limited = true;
			return true; // caller discards this hull result and stops the simulation
		}
		return !(Describe(ent).flags & kThrowEntityIgnore);
	}
	virtual int GetTraceType() const { return 0; }
};

// Paint-only, one validated IEngineTrace entry per prediction. A hull is one
// synchronous engine call; budgets include spawn, coarse/fine and escape hulls.
struct ClientUxThrowTrace {
	using Fn = void(__thiscall*)(void*, const TraceRayPod*, unsigned, ClientUxThrowFilter*, void*);
	Fn fn = nullptr;
	ClientUxThrowFilter filter{};
	unsigned traces = 0;

	bool Hull(const float* start, const float* end, float radius, float extraZ,
		unsigned mask, TraceResultPod& result) {
		if (traces >= kThrowTraceBudget || filter.limited) return false;
		++traces;
		TraceRayPod ray{};
		ray.start = { start[0], start[1], start[2], 0.f };
		ray.delta = { end[0] - start[0], end[1] - start[1], end[2] - start[2], 0.f };
		ray.extents = { radius, radius, radius + extraZ, 0.f };
		ray.isSwept = ray.delta.x || ray.delta.y || ray.delta.z;
		ray.isRay = false;
		// Keep the verified oversized output buffer used by EngTraceLine: the
		// engine may write beyond the 84-byte prefix, notably on listen hosts.
		alignas(16) unsigned char raw[512]{};
		fn(g_trace, &ray, mask, &filter, raw);
		if (filter.limited) return false;
		memcpy(&result, raw, sizeof(result));
		return true;
	}
};

void ClientUxThrowClipVelocity(const float* input, const float* normal,
	float elasticity, float* output) {
	// CBaseEntity::PhysicsClipVelocity, overbounce=2, STOP_EPSILON=0.1.
	const float backoff = 2.f * (input[0] * normal[0] + input[1] * normal[1] + input[2] * normal[2]);
	for (int i = 0; i < 3; ++i) {
		const float clipped = input[i] - normal[i] * backoff;
		output[i] = fabsf(clipped) < 0.1f ? 0.f : clipped * elasticity;
	}
	if (output[2] > 150.f) output[2] = 150.f;
}


bool ClientUxPredictThrowLand(int kind, void* thrower, const float* eye,
	const float* ang, const float* playerVel, float* outLand,
	float path[][3], int* pathN, float* outFlightSec) {
	// Input belongs to this Paint snapshot; do not resample view/velocity here.
	*pathN = 0;
	*outFlightSec = 0.f;
	ClientUxThrowTrace trace{};
	trace.fn = (ClientUxThrowTrace::Fn)VGet(g_trace, 5);
	if (!trace.fn || !IsExec((void*)trace.fn)) return false;
	trace.filter.skip = thrower;
	g_throwPredictDiag.simulations.fetch_add(1, std::memory_order_relaxed);
	const DWORD probeUntil = g_renderProbeUntil.load(std::memory_order_relaxed);
	const bool timed = probeUntil && (LONG)(probeUntil - GetTickCount()) > 0 && g_renderProbeQpcFreq > 0;
	LARGE_INTEGER begin{};
	if (timed) QueryPerformanceCounter(&begin);
	auto finish = [&](bool landed, bool limited = false) {
		g_throwPredictDiag.lastTraces.store(trace.traces, std::memory_order_relaxed);
		if (trace.traces > g_throwPredictDiag.maxTraces.load(std::memory_order_relaxed))
			g_throwPredictDiag.maxTraces.store(trace.traces, std::memory_order_relaxed);
		g_throwPredictDiag.lastCandidates.store(trace.filter.candidates, std::memory_order_relaxed);
		if (limited) g_throwPredictDiag.limited.fetch_add(1, std::memory_order_relaxed);
		if (timed) {
			LARGE_INTEGER end{};
			QueryPerformanceCounter(&end);
			const unsigned us = (unsigned)((end.QuadPart - begin.QuadPart) * 1000000LL / g_renderProbeQpcFreq);
			if (us > g_throwPredictDiag.probeMaxUs.load(std::memory_order_relaxed))
				g_throwPredictDiag.probeMaxUs.store(us, std::memory_order_relaxed);
		}
		return landed;
	};
	auto pushPath = [&](const float* p) {
		if (*pathN >= kThrowPathMax) return false;
		memcpy(path[(*pathN)++], p, sizeof(float) * 3);
		return true;
	};

	float forward[3]{};
	AngleVectors(ang[0], ang[1], forward);
	float spawnEnd[3]{}, pos[3]{}, vel[3]{};
	for (int i = 0; i < 3; ++i) {
		spawnEnd[i] = eye[i] + forward[i] * 16.f;
		vel[i] = forward[i] * 750.f + playerVel[i];
	}
	TraceResultPod spawn{};
	if (!trace.Hull(eye, spawnEnd, 2.f, 0.f, kMaskThrowSpawn, spawn)) return finish(false, true);
	if (spawn.startsolid || spawn.allsolid) return finish(false);
	memcpy(pos, spawn.endpos, sizeof(pos));
	pushPath(pos);
	trace.filter.projectile = true;
	const float gravity = ClientUxSvGravity() * kThrowGravityScale;
	const bool bottle = kind != 2;
	float flightAcc = 0.f;
	void* lastHit = nullptr;
	auto landedAt = [&](const float* p) {
		memcpy(outLand, p, sizeof(float) * 3);
		*outFlightSec = flightAcc;
		return finish(true);
	};

	for (int segment = 0; segment < kThrowMaxSegments; ++segment) {
		// Exact constant-gravity points, rather than accumulating Euler error.
		auto pointAt = [&](int step, float* point) {
			const float t = (float)step * kThrowStepSec;
			point[0] = pos[0] + vel[0] * t;
			point[1] = pos[1] + vel[1] * t;
			point[2] = pos[2] + vel[2] * t - 0.5f * gravity * t * t;
		};
		int step = 0, fineUntil = 0;
		bool bounced = false;
		while (step < kThrowSegmentSteps) {
			float from[3]{}, to[3]{};
			pointAt(step, from);
			if (step >= fineUntil && step + kThrowBatchSteps <= kThrowSegmentSteps) {
				pointAt(step + kThrowBatchSteps, to);
				const float batchTime = (float)kThrowBatchSteps * kThrowStepSec;
				// Conservative Z envelope contains the whole parabola: no missed
				// obstacle can be hidden between the batch's endpoints.
				const float extraZ = fabsf(gravity) * batchTime * batchTime * 0.125f + 0.03125f;
				TraceResultPod coarse{};
				trace.filter.ignore = nullptr;
				if (!trace.Hull(from, to, kThrowHullSize, extraZ, kMaskThrowLand, coarse)) return finish(false, true);
				if (coarse.fraction >= 1.f && !coarse.startsolid && !coarse.allsolid) {
					step += kThrowBatchSteps;
					if (!pushPath(to)) return finish(false, true);
					continue;
				}
				fineUntil = step + kThrowBatchSteps;
			}
			pointAt(step + 1, to);
			TraceResultPod hit{};
			trace.filter.ignore = step == 0 ? lastHit : nullptr;
			if (!trace.Hull(from, to, kThrowHullSize, 0.f, kMaskThrowLand, hit)) return finish(false, true);
			if (hit.fraction >= 1.f && !hit.startsolid && !hit.allsolid) {
				++step;
				if ((step % kThrowBatchSteps == 0 || step == kThrowSegmentSteps) && !pushPath(to))
					return finish(false, true);
				continue;
			}

			const float impactTime = ((float)step + hit.fraction) * kThrowStepSec;
			flightAcc += impactTime;
			float impactVel[3] = { vel[0], vel[1], vel[2] - gravity * impactTime };
			if (!pushPath(hit.endpos)) return finish(false, true);
			const auto entity = trace.filter.Describe(hit.ent);
			float normal[3] = { hit.planeNormal[0], hit.planeNormal[1], hit.planeNormal[2] };
			bool dampen = false;
			if (bottle) {
				if (!(entity.flags & kThrowEntityBreakable)) {
					if (entity.flags & kThrowEntityCombat) {
						if (kind == 3) return landedAt(hit.endpos); // bile breaks on combat entities
					} else if (normal[2] > 0.f) {
						return landedAt(hit.endpos);
					} else {
						dampen = true; // wall / ceiling: lose speed, then keep falling
					}
				}
			}
			const float normal2 = normal[0] * normal[0] + normal[1] * normal[1] + normal[2] * normal[2];
			if (normal2 < 0.01f) {
				const float speed2 = impactVel[0] * impactVel[0] + impactVel[1] * impactVel[1] + impactVel[2] * impactVel[2];
				if (speed2 > 1.f) {
					const float inv = -1.f / sqrtf(speed2);
					for (int i = 0; i < 3; ++i) normal[i] = impactVel[i] * inv;
				} else {
					normal[0] = normal[1] = 0.f; normal[2] = 1.f;
				}
			}
			float beforeClip[3] = { impactVel[0], impactVel[1], impactVel[2] };
			if (dampen) {
				beforeClip[0] *= 0.5f; beforeClip[1] *= 0.5f; beforeClip[2] = -10.f;
			}
			const float elasticity = (entity.flags & kThrowEntityPlayer) ? 0.45f * 0.3f : 0.45f;
			float reflected[3]{};
			ClientUxThrowClipVelocity(beforeClip, normal, elasticity, reflected);
			auto reflectedSpeed2 = [&]() {
				return reflected[0] * reflected[0] + reflected[1] * reflected[1] + reflected[2] * reflected[2];
			};
			float speed2 = reflectedSpeed2();
			if (dampen && normal[2] < -0.7f
				&& reflected[0] * normal[0] + reflected[1] * normal[1] + reflected[2] * normal[2] < 0.f) {
				for (int contact = 1; contact < 8 && speed2 >= 900.f; ++contact) {
					const float nextClip[3] = { reflected[0] * 0.5f, reflected[1] * 0.5f, -10.f };
					ClientUxThrowClipVelocity(nextClip, normal, elasticity, reflected);
					speed2 = reflectedSpeed2();
				}
			}
			const bool settleAndFall = dampen && normal[2] <= 0.7f && speed2 < 900.f;
			if (settleAndFall) reflected[0] = reflected[1] = reflected[2] = 0.f;
			if (kind == 2 && normal[2] > 0.7f && speed2 < 900.f) return landedAt(hit.endpos);
			if (!settleAndFall && reflectedSpeed2() < 1.f) return landedAt(hit.endpos);

			bool clear = false;
			float push = 0.03125f;
			trace.filter.ignore = nullptr;
			for (int attempt = 0; attempt < 7; ++attempt, push *= 2.f) {
				for (int i = 0; i < 3; ++i) pos[i] = hit.endpos[i] + normal[i] * push;
				TraceResultPod escape{};
				if (!trace.Hull(pos, pos, kThrowHullSize, 0.f, kMaskThrowLand, escape)) return finish(false, true);
				if (!escape.startsolid && !escape.allsolid) { clear = true; break; }
			}
			if (!clear) return finish(false, true);
			memcpy(vel, reflected, sizeof(vel));
			lastHit = entity.index > 0 ? hit.ent : nullptr;
			bounced = true;
			break;
		}
		// No impact within the reference plugin's time horizon: draw the known
		// arc only. Neither a horizon nor a work limit is a landing point.
		if (!bounced) return finish(false, true);
	}
	return finish(false, true);
}

// Paint-only visual geometry. Project each cached physical point once. No engine
// traces, entity queries, allocations, textures or particles belong to a style.
// Per frame: <=127 screen segments; beam <=635 lines, helix <=96 samples,
// tunnel <=16 twelve-edge rings. Temporary screen geometry dies with this call.
void ClientUxDrawStyledThrowPath(const float path[][3], int pathN,
	bool locked, int sw, int sh, DWORD now) {
	struct Segment { float x, y, tx, ty, nx, ny, length, start; bool gap; };
	Segment segments[kThrowPathMax - 1]{};
	int count = 0;
	float total = 0.f, x0 = 0.f, y0 = 0.f;
	bool gap = true;
	bool have0 = LocalPlayWorldToScreen(path[0], &x0, &y0, sw, sh);
	for (int i = 1; i < pathN; ++i) {
		float x1 = 0.f, y1 = 0.f;
		const bool have1 = LocalPlayWorldToScreen(path[i], &x1, &y1, sw, sh);
		if (have0 && have1) {
			const float dx = x1 - x0, dy = y1 - y0;
			const float length = sqrtf(dx * dx + dy * dy);
			if (length >= 0.5f) {
				const float tx = dx / length, ty = dy / length;
				segments[count++] = { x0, y0, tx, ty, -ty, tx, length, total, gap };
				total += length;
				gap = false;
			}
		} else {
			gap = true; // never join separate visible portions across a failed projection
		}
		x0 = x1; y0 = y1; have0 = have1;
	}
	if (!count) return;
	const float scale = (float)sh / 1080.f;
	auto screenLine = [](float ax, float ay, float bx, float by) {
		SurfLine((int)(ax + 0.5f), (int)(ay + 0.5f), (int)(bx + 0.5f), (int)(by + 0.5f));
	};
	auto centerline = [&]() {
		for (int i = 0; i < count; ++i) {
			const Segment& s = segments[i];
			screenLine(s.x, s.y, s.x + s.tx * s.length, s.y + s.ty * s.length);
		}
	};
	if (g_throwLandStyle == kThrowStyleBeam) {
		// Two narrow halo layers and a white core, rather than a flat thick stroke.
		for (int layer = 2; layer >= 1; --layer) {
			SurfColor(55, layer == 2 ? 120 : 205, 255, layer == 2 ? 55 : 140);
			const float offset = (float)layer * scale;
			for (int i = 0; i < count; ++i) {
				const Segment& s = segments[i];
				for (int side = -1; side <= 1; side += 2) {
					const float ox = s.nx * offset * (float)side, oy = s.ny * offset * (float)side;
					screenLine(s.x + ox, s.y + oy, s.x + s.tx * s.length + ox, s.y + s.ty * s.length + oy);
				}
			}
		}
		SurfColor(225, 250, 255, locked ? 190 : 240);
		centerline();
		return;
	}
	SurfColor(g_throwLandStyle == kThrowStyleTunnel ? 70 : 90,
		g_throwLandStyle == kThrowStyleTunnel ? 210 : 170, 200, 100);
	centerline(); // the exact trajectory remains readable underneath the decoration
	if (g_throwLandStyle == kThrowStyleHelix) {
		const float spacing = total / 95.f > 8.f * scale ? total / 95.f : 8.f * scale;
		const float phase = (float)(now % 1800u) * (6.2831853f / 1800.f);
		float next = 0.f;
		float previous[2][2]{};
		bool havePrevious = false;
		int samples = 0;
		for (int i = 0; i < count && samples < 96; ++i) {
			const Segment& s = segments[i];
			if (s.gap) { havePrevious = false; next = s.start; }
			while (next <= s.start + s.length && samples < 96) {
				const float offset = next - s.start;
				const float x = s.x + s.tx * offset, y = s.y + s.ty * offset;
				const float angle = next * (6.2831853f / (64.f * scale)) - phase;
				const float sine = sinf(angle), cosine = cosf(angle);
				const float radius = 7.f * scale;
				const float ox = radius * (s.nx * sine + s.tx * cosine * 0.3f);
				const float oy = radius * (s.ny * sine + s.ty * cosine * 0.3f);
				const float current[2][2] = { { x + ox, y + oy }, { x - ox, y - oy } };
				if (havePrevious) {
					SurfColor(65, 225, 255, cosine >= 0.f ? 235 : 100);
					screenLine(previous[0][0], previous[0][1], current[0][0], current[0][1]);
					SurfColor(205, 120, 255, cosine < 0.f ? 235 : 100);
					screenLine(previous[1][0], previous[1][1], current[1][0], current[1][1]);
				}
				if ((samples & 7) == 0) {
					SurfColor(135, 175, 230, 55);
					screenLine(current[0][0], current[0][1], current[1][0], current[1][1]);
				}
				memcpy(previous, current, sizeof(previous));
				havePrevious = true;
				++samples;
				next += spacing;
			}
		}
		return;
	}
	// Elliptical cross-sections with shaded rear halves give the tunnel depth.
	// These are screen-space HUD rings, not a projectile collision radius.
	static constexpr float circle[13][2] = {
		{1.f,0.f},{0.8660254f,0.5f},{0.5f,0.8660254f},{0.f,1.f},
		{-0.5f,0.8660254f},{-0.8660254f,0.5f},{-1.f,0.f},
		{-0.8660254f,-0.5f},{-0.5f,-0.8660254f},{0.f,-1.f},
		{0.5f,-0.8660254f},{0.8660254f,-0.5f},{1.f,0.f},
	};
	const float spacing = total / 17.f > 36.f * scale ? total / 17.f : 36.f * scale;
	float next = spacing * 0.5f;
	float previousRails[2][2]{};
	bool haveRails = false;
	int rings = 0;
	for (int i = 0; i < count && rings < 16; ++i) {
		const Segment& s = segments[i];
		if (s.gap) { haveRails = false; next = s.start + spacing * 0.5f; }
		while (next <= s.start + s.length && rings < 16) {
			const float offset = next - s.start;
			const float x = s.x + s.tx * offset, y = s.y + s.ty * offset;
			const float radius = 10.f * scale;
			float points[13][2]{};
			for (int vertex = 0; vertex < 13; ++vertex) {
				points[vertex][0] = x + radius * (s.nx * circle[vertex][0] + s.tx * circle[vertex][1] * 0.35f);
				points[vertex][1] = y + radius * (s.ny * circle[vertex][0] + s.ty * circle[vertex][1] * 0.35f);
			}
			for (int edge = 0; edge < 12; ++edge) {
				SurfColor(85, 245, 175, edge < 6 ? 195 : 65);
				screenLine(points[edge][0], points[edge][1], points[edge + 1][0], points[edge + 1][1]);
			}
			if (haveRails) {
				SurfColor(65, 210, 145, 95);
				screenLine(previousRails[0][0], previousRails[0][1], points[0][0], points[0][1]);
				screenLine(previousRails[1][0], previousRails[1][1], points[6][0], points[6][1]);
			}
			memcpy(previousRails[0], points[0], sizeof(previousRails[0]));
			memcpy(previousRails[1], points[6], sizeof(previousRails[1]));
			haveRails = true;
			++rings;
			next += spacing;
		}
	}
}

void ClientUxDrawThrowOverlay(const float land[3], const float path[][3], int pathN,
	bool locked, int sw, int sh, DWORD now, bool haveLand = true) {
	if (pathN >= 2 && g_throwLandStyle != kThrowStyleClassic) {
		ClientUxDrawStyledThrowPath(path, pathN, locked, sw, sh, now);
	} else if (pathN >= 2) {
		float sx0 = 0.f, sy0 = 0.f;
		bool have0 = LocalPlayWorldToScreen(path[0], &sx0, &sy0, sw, sh);
		SurfColor(locked ? 120 : 90, locked ? 210 : 190, 255, locked ? 190 : 210);
		for (int i = 1; i < pathN; ++i) {
			float sx1 = 0.f, sy1 = 0.f;
			const bool have1 = LocalPlayWorldToScreen(path[i], &sx1, &sy1, sw, sh);
			if (have0 && have1)
				SurfLine((int)(sx0 + 0.5f), (int)(sy0 + 0.5f), (int)(sx1 + 0.5f), (int)(sy1 + 0.5f));
			sx0 = sx1; sy0 = sy1; have0 = have1;
		}
	}
	if (!haveLand) return;
	float sx = 0.f, sy = 0.f;
	if (!LocalPlayWorldToScreen(land, &sx, &sy, sw, sh)) return;
	const int cx = (int)(sx + 0.5f);
	const int cy = (int)(sy + 0.5f);
	if (cx < -20 || cy < -20 || cx > sw + 20 || cy > sh + 20) return;
	const int r = locked ? 9 : 7;
	SurfColor(0, 0, 0, 160);
	SurfFill(cx - r - 1, cy - 1, cx + r + 1, cy + 2);
	SurfFill(cx - 1, cy - r - 1, cx + 2, cy + r + 1);
	SurfColor(255, locked ? 180 : 220, locked ? 40 : 60, 230);
	SurfFill(cx - r, cy, cx + r, cy + 1);
	SurfFill(cx, cy - r, cx + 1, cy + r);
	SurfColor(255, locked ? 40 : 80, locked ? 40 : 60, 220);
	SurfFill(cx - 2, cy - 2, cx + 3, cy + 3);
}

void ClientUxPaintThrowLand() {
	if (IdleSwapHudQuietActive()) return;
	if (!g_optClientThrowLand) return;
	if (!g_run.load(std::memory_order_relaxed) || !SkeetoFeaturesOn()) return;
	if (!g_paintInGame.load(std::memory_order_relaxed)) return;
	if (g_menuVisible && !g_menuParked) return;
	if (!g_trace || !g_entlist) return;
	const DWORD quietUntil = g_spawnQuietUntil.load(std::memory_order_relaxed);
	if (quietUntil && (LONG)(GetTickCount() - quietUntil) < 0) return;

	// Paint owns the fixed preview and linger snapshots. Only a selected live
	// throwable samples launch inputs or predicts. Release and linger draw the
	// last snapshot; they never trace. No launch-input sampling during linger.
	static DWORD s_lastSimAt = 0;
	static float s_land[3]{};
	static float s_path[kThrowPathMax][3]{};
	static int s_pathN = 0;
	static bool s_have = false;
	static bool s_haveLand = false;
	static unsigned s_epoch = 0;
	static int s_simWeaponHandle = 0;
	static float s_simEye[3]{}, s_simAng[3]{}, s_simVel[3]{};
	static bool s_simInputValid = false;
	static float s_lockLand[3]{};
	static float s_lockPath[kThrowPathMax][3]{};
	static int s_lockPathN = 0;
	static bool s_lockHave = false;
	static DWORD s_lockUntil = 0;
	static bool s_prevLmb = false;
	static bool s_heldThrow = false;
	static int s_throwWepKind = 0;
	static float s_landFlightSec = 0.f;

	const DWORD now = GetTickCount();
	const unsigned epoch = SiDamageEpoch();
	if (g_throwLandReset.exchange(false, std::memory_order_relaxed) || s_epoch != epoch) {
		s_epoch = epoch;
		s_have = s_haveLand = s_lockHave = s_prevLmb = s_heldThrow = s_simInputValid = false;
		s_pathN = s_lockPathN = s_simWeaponHandle = s_throwWepKind = 0;
		s_lockUntil = 0;
		s_landFlightSec = 0.f;
	}
	if (s_lockHave && (LONG)(now - s_lockUntil) >= 0) {
		s_lockHave = false;
		s_lockPathN = 0;
	}
	auto drawLocked = [&]() {
		if (g_throwLandOnAttack || g_optHideAllWorldHud || !MenuEnsureSurf()) return;
		int sw = 0, sh = 0;
		if (SurfGetScreenSize(&sw, &sh))
			ClientUxDrawThrowOverlay(s_lockLand, s_lockPath, s_lockPathN, true, sw, sh, SkeetoAnimationMs());
	};
	auto commitLockFromPreview = [&]() {
		if (!s_have || !s_haveLand || now - s_lastSimAt > 300u || s_lockHave) return;
		memcpy(s_lockLand, s_land, sizeof(s_lockLand));
		s_lockPathN = s_pathN;
		memcpy(s_lockPath, s_path, sizeof(s_path[0]) * s_pathN);
		s_lockHave = true;
		s_lockUntil = now + kThrowLingerMs;
		Log("throw-lock (native throw) pathN=%d", s_lockPathN);
		if (HazHudThrowNotifyWanted() && s_throwWepKind > 0)
			HazHudOnThrow(s_throwWepKind, s_lockLand, s_landFlightSec);
	};

	void* me = nullptr;
	int weaponHandle = 0;
	const int kind = ClientUxLocalThrowableKind(&me, &weaponHandle);
	if (s_heldThrow && me && ClientUxThrowAccepted(s_simWeaponHandle)) {
		commitLockFromPreview();
		s_heldThrow = false;
		s_throwWepKind = 0;
	}
	if (s_heldThrow && now - s_lastSimAt > 300u) {
		s_heldThrow = false;
		s_throwWepKind = 0;
	}
	if (kind < 1) {
		// A holster without the old weapon's native throw timer cancels the
		// armed preview, including a swap and mouse release in the same Paint.
		s_have = s_haveLand = s_simInputValid = s_prevLmb = s_heldThrow = false;
		s_pathN = s_simWeaponHandle = s_throwWepKind = 0;
		if (s_lockHave) drawLocked();
		return;
	}
	if (weaponHandle != s_simWeaponHandle) {
		// A newly selected throwable owns a fresh preview, not the previous
		// weapon's held input or four-second linger, even if its type is identical.
		s_have = s_haveLand = s_simInputValid = s_prevLmb = s_heldThrow = s_lockHave = false;
		s_lockPathN = s_pathN = s_throwWepKind = 0;
	}
	const bool lmb = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
	const bool released = !lmb && s_prevLmb;
	s_prevLmb = lmb;
	if (lmb && !s_lockHave) {
		s_heldThrow = true;
		s_throwWepKind = kind == 1 ? kHazMolotov : (kind == 3 ? kHazBileGround : 0);
	}
	if (released || (s_heldThrow && !lmb)) {
		// Wait for native acceptance on the next Paint without resimulating.
		if (s_lockHave) drawLocked();
		return;
	}
	if (s_lockHave) { drawLocked(); return; }
	if (g_throwLandOnAttack && !lmb) {
		s_have = s_haveLand = s_simInputValid = false;
		s_pathN = 0;
		return;
	}

	float ang[3]{};
	EngGetViewAngles(ang);
	float curEye[3]{}, viewOffset[3]{}, curVel[3]{};
	const bool haveEye = EntReadBlock(me, g_offOrigin, curEye, sizeof(curEye))
		&& EntReadBlock(me, g_offViewOffset, viewOffset, sizeof(viewOffset));
	const bool haveVel = EntReadBlock(me, g_offAbsVelocity, curVel, sizeof(curVel));
	if (!haveEye || !haveVel) {
		s_have = s_haveLand = s_simInputValid = false;
		return;
	}
	for (int i = 0; i < 3; ++i) curEye[i] += viewOffset[i];

	auto refreshPreview = [&]() {
		// Preserve the existing listen-host hitch gate; do not add work to a
		// frame already delayed by loading/physics. Old snapshots expire at 300 ms.
		if (g_paintLastDtMs.load(std::memory_order_relaxed) >= 60u) return;
		auto angleDelta = [](float a, float b) {
			float d = fabsf(a - b);
			return d > 180.f ? 360.f - d : d;
		};
		const float eyeD2 = (curEye[0] - s_simEye[0]) * (curEye[0] - s_simEye[0])
			+ (curEye[1] - s_simEye[1]) * (curEye[1] - s_simEye[1])
			+ (curEye[2] - s_simEye[2]) * (curEye[2] - s_simEye[2]);
		const float velD2 = (curVel[0] - s_simVel[0]) * (curVel[0] - s_simVel[0])
			+ (curVel[1] - s_simVel[1]) * (curVel[1] - s_simVel[1])
			+ (curVel[2] - s_simVel[2]) * (curVel[2] - s_simVel[2]);
		const bool inputMoved = !s_simInputValid || weaponHandle != s_simWeaponHandle
			|| angleDelta(ang[1], s_simAng[1]) >= 0.35f
			|| fabsf(ang[0] - s_simAng[0]) >= 0.35f || eyeD2 >= 1.f || velD2 >= 4.f;
		// Explicit rates refresh even stable aim; only the default retains the
		// adaptive cadence. Round up so a selected rate is an upper bound.
		const DWORD gap = g_throwLandHz ? (1000u + g_throwLandHz - 1u) / g_throwLandHz
			: (inputMoved ? 50u : 150u);
		if (s_simInputValid && now - s_lastSimAt < gap) return;
		// Use the owned fixed buffer directly; a failed prediction invalidates
		// the previous marker instead of retaining or translating it.
		s_haveLand = ClientUxPredictThrowLand(kind, me, curEye, ang, curVel,
			s_land, s_path, &s_pathN, &s_landFlightSec);
		s_have = s_pathN >= 2;
		s_simWeaponHandle = weaponHandle;
		s_lastSimAt = now;
		memcpy(s_simAng, ang, sizeof(s_simAng));
		memcpy(s_simVel, curVel, sizeof(s_simVel));
		memcpy(s_simEye, curEye, sizeof(s_simEye));
		s_simInputValid = true; // partial/failed attempts are throttled too
	};
	refreshPreview();
	if (!s_have || now - s_lastSimAt > 300u || g_optHideAllWorldHud) return;
	if (!MenuEnsureSurf()) return;
	int sw = 0, sh = 0;
	if (SurfGetScreenSize(&sw, &sh))
		ClientUxDrawThrowOverlay(s_land, s_path, s_pathN, false, sw, sh, SkeetoAnimationMs(), s_haveLand);
}

#include "settings/skeeto_settings_registry.h"
void ThrowLandSettingsResetDefaults() {
	g_optClientThrowLand = false;
	g_throwLandOnAttack = true;
	g_throwLandStyle = kThrowStyleBeam;
	g_throwLandHz = 0;
	g_throwLandReset.store(true, std::memory_order_relaxed);
}

static void ThrowLandSettingsSave(FILE* f) {
	if (!f) return;
	fprintf(f, "client_throw_land=%d\n", g_optClientThrowLand ? 1 : 0);
	fprintf(f, "client_throw_land_style=%d\n", g_throwLandStyle);
	fprintf(f, "client_throw_land_hz=%d\n", g_throwLandHz);
	fprintf(f, "client_throw_land_on_attack=%d\n", g_throwLandOnAttack ? 1 : 0);
}
static void ThrowLandSettingsLoad(const char* key, const char* value) {
	if (!key || !value) return;
	int v = 0;
	if (!_stricmp(key, "client_throw_land") && sscanf(value, "%d", &v) == 1)
		g_optClientThrowLand = v != 0;
	else if (!_stricmp(key, "client_throw_land_style") && sscanf(value, "%d", &v) == 1)
		g_throwLandStyle = v >= 0 && v < kThrowStyleCount ? v : kThrowStyleBeam;
	else if (!_stricmp(key, "client_throw_land_hz") && sscanf(value, "%d", &v) == 1)
		g_throwLandHz = v >= 10 && v <= 60 ? v : 0;
	else if (!_stricmp(key, "client_throw_land_on_attack") && sscanf(value, "%d", &v) == 1)
		g_throwLandOnAttack = v != 0;
}
struct ThrowLandSettingsReg {
	ThrowLandSettingsReg() {
		SkeetoSettingsRegister({ "throw_land", &ThrowLandSettingsSave, &ThrowLandSettingsLoad });
	}
};
static ThrowLandSettingsReg g_throwLandSettingsReg;
