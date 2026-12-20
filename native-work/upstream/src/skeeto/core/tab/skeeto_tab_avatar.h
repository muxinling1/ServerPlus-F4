#pragma once

#include <cstdint>

struct PlayerInfo;

// Paint-thread cache shared by TAB, chapter statistics and survivor HUDs.
using TabAvatarAccountSource = int (*)(uint32_t* accounts, int capacity);
// True when the shared prefetch tick was consumed, including unavailable Steam.
bool TabAvatarPrefetch(bool boardEnabled, TabAvatarAccountSource boardAccounts,
	TabAvatarAccountSource hudAccounts = nullptr, bool stockHud = false);
uint32_t TabAvatarPlayerAccount(const PlayerInfo& info);
int TabAvatarStockPlayerTex(int playerIndex);
void TabAvatarClearStockPlayers();
void TabAvatarUploadTick(int budget = 1);
int TabAvatarTex(uint32_t account);
