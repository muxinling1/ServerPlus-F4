#pragma once

#include "settings/skeeto_chapstats_settings.h"
#include <Windows.h>
#include <atomic>

extern bool g_optFf;
extern bool g_optWorldFriendlyFire;
extern bool g_optWorldFriendlyFireDmgNum;
extern bool g_optDamageSourceHud;
extern bool g_optFriendlyFireHud;
extern bool g_optPauseSampling;
extern bool g_optClientDmgNum;
extern int g_damageSourceHudMode;
extern int g_hitDetectLogLeft;
extern int g_offTeam;
extern std::atomic<unsigned> g_feedbackQueueEpoch;

