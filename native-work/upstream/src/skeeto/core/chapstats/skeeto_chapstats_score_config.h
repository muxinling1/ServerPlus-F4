#pragma once

struct ChapStatsScoreW;

// The host loads on its existing settings and console paths.
bool ChapStatsScoreLoad();
const ChapStatsScoreW& ChapStatsScoreWeights();
