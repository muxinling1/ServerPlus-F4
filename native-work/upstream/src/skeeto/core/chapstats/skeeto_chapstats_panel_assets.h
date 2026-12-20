#pragma once

#include <cstdint>

struct ChapStatsPanelFonts;

// The runtime calls the warmup and binding entry points from its existing Paint paths.
void ChapStatsResetPanelWarmup();
void ChapStatsWarmAfterFreeze(int rawResolutionScale);
void ChapStatsPrefetchFaces();
const ChapStatsPanelFonts& ChapStatsPanelFontCache();
bool ChapStatsEnsureFonts(int scale, bool allowCreate);
int ChapStatsAvatarOrFace(uint32_t account, int character, bool quiet);
