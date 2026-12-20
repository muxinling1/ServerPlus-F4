#pragma once

extern bool g_optFinaleRescueHud;
extern bool g_optTankRockNotice;
extern int g_tankRockNoticeMs;
extern bool g_tankRockNoticeHudAbs;
extern int g_tankRockNoticeHudAlign;
extern int g_tankRockNoticeHudOffX;
extern int g_tankRockNoticeHudOffY;
extern int g_tankRockNoticeHudFont;
extern int g_tankRockNoticeHudScale;
extern bool g_optThrowNoticeHud;
extern bool g_throwNoticeHudAbs;
extern int g_throwNoticeHudAlign;
extern int g_throwNoticeHudOffX;
extern int g_throwNoticeHudOffY;
extern bool g_optClientSiSpawnHud;
extern bool g_optClientSiProximityHud;
extern int g_siWarnStyle;
extern bool g_siWarnAbs;
extern int g_siWarnAlign;
extern int g_siWarnOffX;
extern int g_siWarnOffY;
extern int g_siWarnScale;

void NoticeHudOnTankRockDisabled();
void NoticeHudClampTankRockNoticeMs();
void TankRockNoticeClear();
void ClampTankRockNoticeHud();
void TankRockNoticeHudInvalidateFont();
void TankRockNoticeHudResetPos();