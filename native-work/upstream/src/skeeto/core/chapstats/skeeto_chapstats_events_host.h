#pragma once

struct ChapStatsRec;

// The runtime owns the resolved checkpoint offsets.
bool ChapStatsCheckpointHasStat(int stat);
bool EventWeaponIsMelee(void* event);

// Freeze cached records without issuing Paint work on the event path.
void ChapStatsFreezeFromEvent();
bool ChapStatsScoreHudCaptureWanted(int uid);
int ChapStatsScoreTotal(const ChapStatsRec& record);
