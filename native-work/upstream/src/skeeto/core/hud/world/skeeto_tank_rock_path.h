#pragma once

bool TankRockPathEnabled();
void TankRockPathSetEnabled(bool enabled);
void TankRockPathPump(bool worldVisible, unsigned mapEpoch);
void TankRockPathPaint();
extern bool g_optWorldRockSkeet;
void TankRockSkeetQueue();
void TankRockSkeetClear();
void WorldNoticeSetRockSkeet(const float* world);
