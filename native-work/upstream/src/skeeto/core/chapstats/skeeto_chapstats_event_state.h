#pragma once

#include <cstdint>

struct ChapStatsRec;

inline constexpr uint32_t kCsScoreToastLifeMs = 2800;

// The event path stores only the scored stat and its cause; Paint formats the label.
struct ChapStatsScoreToast { int delta, kind, stat, detail; uint32_t born; };
struct ChapStatsCommonKillUndo { int uid; bool hs, toast; uint32_t toastAt; bool valid, undoCi; };

// Called with a positive Tank userid by the host event handler.
bool ChapStatsTankAlreadyCounted(int tankUid, uint32_t now);
// round_start clears userids while retaining the cursor.
void ChapStatsResetTankDedup(bool resetCursor);

const ChapStatsCommonKillUndo& ChapStatsPendingCommonKill();
void ChapStatsRememberCommonKill(const ChapStatsCommonKillUndo& undo);
void ChapStatsForgetCommonKill();
void ChapStatsRevertCommonKill(ChapStatsRec& record, const ChapStatsCommonKillUndo& undo);

void ChapStatsClearScoreToasts();
void ChapStatsAppendScoreToast(const ChapStatsScoreToast& toast);
void ChapStatsExpireScoreToasts(uint32_t now);
int ChapStatsScoreToastCount();
// Paint reads a row within the current toast count.
const ChapStatsScoreToast& ChapStatsScoreToastFromNewest(int row);
