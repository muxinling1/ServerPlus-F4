#pragma once

struct ChapStatsRec;

// Existing game-thread sampling paths for chapter statistics and the TAB ledger.
void ChapStatsCkptPaintPump();
void ChapStatsRefreshPlayers();
ChapStatsRec* ChapStatsRecFor(int uid);
bool ChapStatsUidIsSurvivor(int uid);

// The runtime owns the resolved checkpoint field offsets.
void ChapStatsApplyCheckpointFields(ChapStatsRec& record, void* entity);
