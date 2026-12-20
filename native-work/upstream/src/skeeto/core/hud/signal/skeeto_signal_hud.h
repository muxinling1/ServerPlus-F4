#pragma once

enum class HudSuite { Off, Signal, DeadPrint, Orbit, Koi };

// Main-thread HUD. Only take over native panels after a successful game paint.
bool SignalHudWanted();
bool SignalHudReplacingStock();
bool SignalHudReplacingWeapon();
bool SignalHudNeedsKillFeed();
bool SignalHudBegin();
void SignalHudPaint();
void SignalHudReset();
