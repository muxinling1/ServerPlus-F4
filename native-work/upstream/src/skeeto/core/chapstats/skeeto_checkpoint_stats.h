#pragma once

inline constexpr int kCkptZkN = 9;

bool CkptZombieKillsReady();
bool CkptReadZombieKills(void* entity, int out[kCkptZkN]);
