#pragma once

inline constexpr int kSkeetoParticleManifestLimits[] = {16, 32, 48, 64, 96, 128};
inline constexpr int kSkeetoParticleManifestDefault = 32;

extern bool g_optHitHead;
extern bool g_optFeedbackInterruptSound;
void HitFeedbackSettingsResetDefaults();
