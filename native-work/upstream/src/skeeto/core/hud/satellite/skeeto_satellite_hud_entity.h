#pragma once

#include <cstdint>

bool TankTargetHudReadInt(void* ent, int offset, int* out);
bool TankTargetHudReadByte(void* ent, int offset, uint8_t* out);
int TankTargetHudTargetIndex(int rawHandle);
void TankTargetHudClampOffsets(bool absolute, int* x, int* y);