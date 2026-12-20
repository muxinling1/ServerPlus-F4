#include "hud/world/skeeto_tank_rock_path.h"
#include "hud/world/skeeto_tank_rock_path_math.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/helpers/skeeto_memread.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "shared/skeeto_trace_types.h"
#include <algorithm>
#include <atomic>
#include <cstring>
#include <cstdlib>

namespace {
using namespace tank_rock_path;
constexpr int kMaxRocks = 4, kTrailPoints = 9;
// Keep 75 ms segments near the rock, then use 150 ms chords for a 3 s horizon.
// At most 24 world traces per rock on a new simulation sample.
constexpr int kNearForecastSegments = 8, kFarForecastSegments = 16;
constexpr int kForecastPoints = 1 + kNearForecastSegments + kFarForecastSegments;
constexpr float kNearForecastStep = .075f;
constexpr float kFarForecastStep = .15f;
constexpr DWORD kFreshMs = 220;
constexpr DWORD kSkeetWindowMs = 120;
std::atomic<DWORD> skeetEventAt{0};
std::atomic<bool> skeetReset{false};
constexpr unsigned kWorldMask = kContentsSolid | kContentsWindow | 0x8u /* grate */;
struct Fields {
	int model, effects, parent, thrower, launch, position, velocity, sim;
	bool Valid() const {
		return model > 0 && effects > 0 && parent > 0 && thrower > 0
			&& launch > 0 && position > 0 && velocity > 0 && sim > 0;
	}
};
struct Sample {
	unsigned handle;
	Vec pos, velocity;
	float time;
};
struct Track {
	int index;
	unsigned handle;
	float time;
	DWORD updated;
	Vec trail[kTrailPoints];
	int trailCount;
	Vec predicted[kForecastPoints];
	int predictedCount;
	bool predictedImpact;
};
struct VanishedRock { Vec pos; DWORD at; };
struct State {
	bool active;
	unsigned map;
	DWORD discoverAt, physicsAt;
	int nextIndex;
	int concrete, trunk;
	float gravity;
	ClientClass* rockClass;
	Fields fields;
	Track tracks[kMaxRocks];
	VanishedRock vanished[kMaxRocks];
	unsigned nextVanished;
	DWORD skeetAt;
} state{};

using RefFn = const unsigned*(__thiscall*)(void*);
unsigned EntityHandle(void* ent, int index) {
	auto ref = reinterpret_cast<RefFn>(VGet(ent, 2));
	unsigned h = 0;
	if (!ref || !IsExec(reinterpret_cast<void*>(ref))
		|| !skmem::Copy(&h, ref(ent), sizeof h) || h == ~0u || (h & 0xfffu) != unsigned(index))
		return 0;
	return h;
}

bool RockClass(ClientClass* cls) {
	if (state.rockClass) return cls == state.rockClass && state.fields.Valid();
	// CTankRock inherits this server class; do not match every grenade subtype.
	if (!cls || !cls->table || !cls->table->name
		|| std::strcmp(cls->table->name, "DT_BaseCSGrenadeProjectile") != 0) return false;
	auto* t = cls->table;
	state.rockClass = cls;
	state.fields = {FindOffset(t,"m_nModelIndex"), FindOffset(t,"m_fEffects"), FindOffset(t,"moveparent"),
		FindOffset(t,"m_hThrower"), FindOffset(t,"m_vInitialVelocity"), FindOffset(t,"m_vecOrigin"),
		FindOffset(t,"m_vecVelocity"), FindOffset(t,"m_flSimulationTime")};
	return state.fields.Valid();
}

void RefreshPhysics(DWORD now, bool forecast) {
	if (state.physicsAt && LONG(now - state.physicsAt) < 0) return;
	state.physicsAt = now + 500u;
	if (state.concrete <= 0 || state.trunk <= 0) {
		// Slot 2 is the verified GetModelIndex used by Laser Round.
		void* info = GetIface("engine.dll", "VModelInfoClient004");
		using Fn = int(__thiscall*)(void*, const char*);
		auto fn = info ? reinterpret_cast<Fn>(VGet(info, 2)) : nullptr;
		if (fn && IsExec(reinterpret_cast<void*>(fn))) {
			if (state.concrete <= 0) state.concrete = fn(info, "models/props_debris/concrete_chunk01a.mdl");
			if (state.trunk <= 0) state.trunk = fn(info, "models/props_foliage/tree_trunk.mdl");
		}
	}
	if (!forecast) return;
	int ignored = 0;
	float gravity = 0.f;
	// Source's shared grenade gravity multiplier is 0.4, including released Tank rocks.
	state.gravity = CvarReadPair(CvarFind("sv_gravity"), &ignored, &gravity)
		&& gravity >= 1.f && gravity <= 4000.f ? .4f*gravity : 0.f;
}

bool ReadRock(int index, unsigned expected, Sample& sample) {
	if (!RockClass(EntClientClass(index)) || EntNetDormant(index)) return false;
	void* ent = EntGet(index);
	const auto& f = state.fields;
	short model = 0;
	int effects = 0, thrower = 0, zclass = 0, team = 0;
	unsigned parent = 0;
	Vec launch{};
	if (!EntRead(ent, f.model, &model) || model <= 0
		|| (model != state.concrete && model != state.trunk)
		|| !EntRead(ent, f.effects, &effects) || (effects & 32) // EF_NODRAW
		|| !EntRead(ent, f.parent, &parent) || !EntRead(ent, f.launch, &launch)
		|| !Released(parent, launch) || !EntRead(ent, f.thrower, &thrower))
		return false;
	void* tank = EntFromHandle(thrower);
	if (!tank || EntityHandle(tank, thrower & 0xfff) != unsigned(thrower)
		|| !EntRead(tank, g_offTeam, &team) || team != 3
		|| !EntRead(tank, g_offZombieClass, &zclass) || zclass != 8)
		return false;
	sample.handle = EntityHandle(ent, index);
	return sample.handle && (!expected || expected == sample.handle)
		&& EntRead(ent, f.sim, &sample.time) && sample.time > 0.f && sample.time < 1.0e8f
		&& EntRead(ent, f.position, &sample.pos) && Bounded(sample.pos, 65536.f)
		&& EntRead(ent, f.velocity, &sample.velocity);
}

void Project(Track& track, const Sample& s) {
	const float gravity = state.gravity;
	if (gravity <= 0.f || !VelocityAgrees(track.trail[track.trailCount-1], s.pos,
		s.time - track.time, s.velocity, gravity)) return;
	track.predicted[track.predictedCount++] = s.pos;
	Vec last = s.pos;
	for (int i = 1; i < kForecastPoints; ++i) {
		const float time = i <= kNearForecastSegments ? i * kNearForecastStep
			: kNearForecastSegments * kNearForecastStep + (i - kNearForecastSegments) * kFarForecastStep;
		const Vec next = Forecast(s.pos, s.velocity, gravity, time);
		const float start[]{last.x,last.y,last.z}, end[]{next.x,next.y,next.z};
		TraceResultPod hit{};
		if (!EngTraceLineWorld(start, end, kWorldMask, &hit) || !(hit.fraction >= 0.f && hit.fraction <= 1.f)
			|| hit.startsolid || hit.allsolid) break;
		if (hit.fraction > 0.f)
			track.predicted[track.predictedCount++] = last + (next-last)*hit.fraction;
		if (hit.fraction < 1.f) {
			track.predictedImpact = true;
			break;
		}
		last = next;
	}
}

void Update(Track& track, const Sample& sample, DWORD now, bool forecast = true) {
	if (track.trailCount && sample.time == track.time) return;
	track.predictedCount = 0;
	track.predictedImpact = false;
	if (track.trailCount) {
		if (now - track.updated > kFreshMs
			|| !Continuous(track.trail[track.trailCount-1], sample.pos, sample.time - track.time))
			track.trailCount = 0;
		else if (forecast)
			Project(track, sample);
	}
	if (track.trailCount == kTrailPoints) {
		std::memmove(track.trail, track.trail + 1, sizeof(Vec)*(kTrailPoints-1));
		--track.trailCount;
	}
	track.trail[track.trailCount++] = sample.pos;
	track.time = sample.time;
	track.updated = now;
}

void ResolveRockSkeet(DWORD now) {
	if (!state.skeetAt || now - state.skeetAt < kSkeetWindowMs) return;
	// The retail event contains the killer's userid, but no position or rock ID.
	// Only use a unique, fresh disappearance; do not guess between multiple rocks.
	const VanishedRock* match = nullptr;
	for (const auto& rock : state.vanished) {
		if (!rock.at) continue;
		const LONG delta = LONG(rock.at - state.skeetAt);
		if (delta < -LONG(kSkeetWindowMs) || delta > LONG(kSkeetWindowMs)) continue;
		if (match) { match = nullptr; break; }
		match = &rock;
	}
	if (match) {
		const float position[]{match->pos.x, match->pos.y, match->pos.z};
		WorldNoticeSetRockSkeet(position);
	} else WorldNoticeSetRockSkeet(nullptr);
	for (auto& rock : state.vanished) rock = {};
	state.skeetAt = 0;
}

struct ScreenStroke {
	int x0, y0, x1, y1;
};

bool ProjectStroke(Vec from, Vec to, int width, int height, ScreenStroke& out) {
	const float a[]{from.x,from.y,from.z}, b[]{to.x,to.y,to.z};
	float x0, y0, x1, y1;
	if (!LocalPlayWorldToScreen(a, &x0, &y0, width, height)
		|| !LocalPlayWorldToScreen(b, &x1, &y1, width, height)) return false;
	out = {int(x0+.5f), int(y0+.5f), int(x1+.5f), int(y1+.5f)};
	return true;
}

void DrawStroke(const ScreenStroke& s, int halfWidth) {
	const bool offsetY = std::abs(s.x1-s.x0) >= std::abs(s.y1-s.y0);
	for (int i = -halfWidth; i <= halfWidth; ++i) {
		const int dx = offsetY ? 0 : i, dy = offsetY ? i : 0;
		SurfLine(s.x0+dx, s.y0+dy, s.x1+dx, s.y1+dy);
	}
}

template <size_t N>
void DrawRockPath(const Vec (&points)[N], int count, int width, int height, bool estimate, bool endsAtImpact = false) {
	ScreenStroke strokes[N-1];
	int visible = 0, nearVisible = 0;
	for (int i = 1; i < count; ++i) {
		const Vec from = points[i-1], to = points[i];
		const bool dash = estimate && !(endsAtImpact && i == count - 1);
		if (!ProjectStroke(from, dash ? from+(to-from)*.68f : to, width, height, strokes[visible]))
			continue;
		++visible;
		if (!estimate || i <= kNearForecastSegments) ++nearVisible;
	}
	if (!visible) return;
	// A dark 1 px outline keeps the 3 px core readable against sky and shadows.
	// Solid and dashed remain distinguishable without relying on hue.
	SurfColor(26, 19, 12, 245);
	for (int i = 0; i < visible; ++i) DrawStroke(strokes[i], i < nearVisible ? 2 : 1);
	if (estimate) SurfColor(255, 239, 158, 255);
	else SurfColor(255, 154, 72, 255);
	for (int i = 0; i < visible; ++i) DrawStroke(strokes[i], i < nearVisible ? 1 : 0);
}
}

void TankRockSkeetQueue() {
	if (g_optWorldRockSkeet)
		skeetEventAt.store(GetTickCount(), std::memory_order_release);
}

void TankRockSkeetClear() {
	skeetEventAt.store(0, std::memory_order_relaxed);
	skeetReset.store(true, std::memory_order_release);
}

void TankRockPathPump(bool worldVisible, unsigned mapEpoch) {
	// Paint owns both snapshots and drawing. No hooks, worker or network writes.
	const bool forecast = TankRockPathEnabled();
	const bool skeet = g_optWorldRockSkeet;
	if ((!forecast && !skeet) || !worldVisible || !g_entlist) {
		if (state.active) state = {};
		if (skeet) skeetEventAt.store(0, std::memory_order_relaxed);
		return;
	}
	if (!state.active || state.map != mapEpoch) {
		state = {};
		state.active = true;
		state.map = mapEpoch;
		state.nextIndex = 1;
	}
	const DWORD now = GetTickCount();
	if (skeetReset.exchange(false, std::memory_order_acq_rel)) {
		for (auto& rock : state.vanished) rock = {};
		state.skeetAt = 0;
	}
	if (skeet) {
		const DWORD pending = skeetEventAt.exchange(0, std::memory_order_acq_rel);
		if (pending && now - pending <= kFreshMs) state.skeetAt = pending;
	}
	if (state.discoverAt && LONG(now-state.discoverAt) < 0) return;
	state.discoverAt = now + 25u;
	RefreshPhysics(now, forecast);
	if (state.concrete <= 0 && state.trunk <= 0) {
		if (skeet) ResolveRockSkeet(now);
		return;
	}
	for (auto& t : state.tracks) {
		if (!t.index) continue;
		Sample sample{};
		if (!ReadRock(t.index, t.handle, sample)) {
			// A dormant projectile is still present; leaving PVS is not a break.
			if (skeet && t.trailCount && now - t.updated <= kSkeetWindowMs && !EntGet(t.index))
				state.vanished[state.nextVanished++ % kMaxRocks] = {t.trail[t.trailCount - 1], now};
			t = {};
		} else Update(t, sample, now, forecast);
	}
	const int highest = (std::min)(EntHighestIndex(), 2047);
	if (state.nextIndex > highest) state.nextIndex = 1;
	// A bounded rolling sweep finds projectiles that are already in flight on
	// enable/PVS entry. At most 128 indices per pump; never a per-frame full sweep.
	const int end = (std::min)(highest+1, state.nextIndex+128);
	for (; state.nextIndex < end; ++state.nextIndex) {
		Track* free = nullptr;
		for (auto& t : state.tracks) {
			if (t.index == state.nextIndex) { free = nullptr; break; }
			if (!t.index && !free) free = &t;
		}
		if (!free) continue;
		Sample sample{};
		if (!ReadRock(state.nextIndex, 0, sample)) continue;
		free->index = state.nextIndex;
		free->handle = sample.handle;
		Update(*free, sample, now, forecast);
	}
	if (skeet) ResolveRockSkeet(now);
}

void TankRockPathPaint() {
	if (!TankRockPathEnabled() || !state.active) return;
	const DWORD now = GetTickCount();
	int width = 0, height = 0;
	for (const auto& t : state.tracks) {
		if (t.trailCount < 2 || now-t.updated > kFreshMs) continue;
		if (!width && (!MenuEnsureSurf() || !SurfGetScreenSize(&width,&height))) return;
		DrawRockPath(t.trail, t.trailCount, width, height, false);
		DrawRockPath(t.predicted, t.predictedCount, width, height, true, t.predictedImpact);
	}
}
