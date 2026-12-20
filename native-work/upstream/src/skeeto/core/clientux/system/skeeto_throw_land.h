#pragma once
// Throwable landing preview — true TU
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
enum : int {
	kThrowStyleClassic = 0,
	kThrowStyleBeam = 1,
	kThrowStyleHelix = 2,
	kThrowStyleTunnel = 3,
	kThrowStyleCount = 4
};
enum : int { kHazMolotov = 1, kHazBileGround = 2, kHazSpitGround = 3 };
void ThrowLandSettingsResetDefaults();
void ClientUxPaintThrowLand();
// Paint-only confirmed throwable ownership and native throw timer.
int ClientUxLocalThrowableKind(void** localPawn, int* weaponHandle);
bool ClientUxThrowAccepted(int weaponHandle);
