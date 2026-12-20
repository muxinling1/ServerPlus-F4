#pragma once

// Call from the existing chapter transition and Paint lifecycle.
void ChapStatsNativeTick(bool snapshotWanted);
bool ChapStatsNativeInSettlePhase(bool loading, bool inGame);
void ChapStatsNativeDisarm();
void ChapStatsNativeRestartSearch();
void ChapStatsNatRelease();
void ChapStatsNativeReleaseIfTracked();
