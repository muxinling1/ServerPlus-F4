#pragma once

// Existing game/Paint-thread services that also serve other runtime modules.
void ChapStatsCancelBattleCapture();
void ChapStatsCapturePendingBattle(bool refreshPlayers);
void ChapStatsDrainPendingDamage();
void ChapStatsWarmPanel();
bool ChapStatsGameUiVisible();
void ChapStatsAvatarPrefetch(bool customHud, bool stockHud);
