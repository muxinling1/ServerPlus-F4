#pragma once
#include <cmath>

namespace tank_rock_path {
struct Vec { float x, y, z; };
inline Vec operator+(Vec a, Vec b) { return {a.x+b.x, a.y+b.y, a.z+b.z}; }
inline Vec operator-(Vec a, Vec b) { return {a.x-b.x, a.y-b.y, a.z-b.z}; }
inline Vec operator*(Vec a, float f) { return {a.x*f, a.y*f, a.z*f}; }
inline float LengthSq(Vec a) { return a.x*a.x + a.y*a.y + a.z*a.z; }
inline bool Bounded(Vec a, float limit) {
	return std::fabs(a.x) <= limit && std::fabs(a.y) <= limit && std::fabs(a.z) <= limit;
}

inline bool Released(unsigned parent, Vec launch) {
	return (parent == 0 || parent == ~0u) && Bounded(launch, 6000.f) && LengthSq(launch) >= 16.f;
}

inline bool Continuous(Vec from, Vec to, float dt) {
	return dt > 0.f && dt <= .24f && LengthSq(to-from) <= (6000.f*dt+4.f)*(6000.f*dt+4.f);
}

// A rebounding rock may abruptly change velocity. Do not connect a pre-impact
// sample to a guessed post-impact arc. A later consistent pair can recover.
inline bool VelocityAgrees(Vec from, Vec to, float dt, Vec velocity, float gravity) {
	if (!Continuous(from, to, dt) || !Bounded(velocity, 6000.f) || LengthSq(velocity) < 16.f)
		return false;
	Vec expected = velocity*dt;
	expected.z += .5f*gravity*dt*dt;
	const float tolerance = 3.f + std::sqrt(LengthSq(expected))*.15f;
	return LengthSq((to-from)-expected) <= tolerance*tolerance;
}

inline Vec Forecast(Vec origin, Vec velocity, float gravity, float t) {
	Vec pos = origin + velocity*t;
	pos.z -= .5f*gravity*t*t;
	return pos;
}
}
