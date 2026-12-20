#pragma once
// Glow-state outline kinds + Client Perf Preset group ids (table lives with ApplyForce).

enum GlowStateCvarKind : int {
	kGlowInfectedVomit = 0,
	kGlowItemNear,
	kGlowSurvivorVomit,
	kGlowItemFar,
	kGlowSurvivorCritical,
	kGlowStateCvarCount
};

enum { kClientPerfGroupCount = 5 };

enum ClientPerfGroup : unsigned char {
	kClientPerfParticles = 0,
	kClientPerfBones,
	kClientPerfRender,
	kClientPerfSound,
	kClientPerfListenNet,
};
