#pragma once
#include <atomic>
struct ThrowPredictDiag {
	std::atomic_uint simulations{0}, lastTraces{0}, maxTraces{0}, lastCandidates{0};
	std::atomic_uint limited{0}, probeMaxUs{0};
};
extern bool g_optClientThrowLand;
extern bool g_throwLandOnAttack;
extern int g_throwLandStyle;
extern int g_throwLandHz;
extern std::atomic_bool g_throwLandReset;
extern int g_offThrowTime;
extern int g_offAbsVelocity;
extern int g_offThrowCollisionGroup;
extern bool g_optHideAllWorldHud;
extern ThrowPredictDiag g_throwPredictDiag;
