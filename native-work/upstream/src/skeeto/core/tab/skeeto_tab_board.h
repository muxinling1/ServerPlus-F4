#pragma once

#include <cstdint>

// Called from the game thread at the existing Paint and event boundaries.
void TabBoardDraw(bool preview, bool quiet);
void TabBoardPaint(bool quiet = false);
void TabBoardCountKill(int uid, bool si);
void TabBoardUncountCiKill(int uid);
void TabBoardOnPlayerDeath(void* ev);
int TabAvatarBoardAccounts(uint32_t* accounts, int capacity);
int TabBoardCreditUid(int userId);
void TabBoardRequestGather();
void TabBoardClearCachedRows();
