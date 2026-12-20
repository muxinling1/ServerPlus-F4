#pragma once

void SiPresenceHudRequestReset();
void SiPresenceHudOnCommonDeath(int victim);
void SiPresenceHudPumpReset();
void SiPresenceHudResetSample();
void SiPresenceHudNudgeScreen(int dx, int dy);
struct HudInfectedCounts { int special, tanks, witches; };
HudInfectedCounts SiPresenceHudCounts();
void SiPresenceHudPaint(int page, int bossPage, bool signal);
void BossPresenceHudNudgeScreen(int dx, int dy);
