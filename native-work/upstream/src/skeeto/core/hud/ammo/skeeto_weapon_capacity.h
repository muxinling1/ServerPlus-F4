#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

struct ClientClass;
void WeaponCapacityOnClass(ClientClass* cc);
void WeaponCapacityResolve();
void WeaponCapacityReset();
void WeaponCapacityPump(bool wanted);
void WeaponCapacityStop();
int WeaponClipCapacity(void* weapon, int kind, bool display = false);
int WepClipCapResolve(int index, int kind = 0);
inline COLORREF AmmoHudClipColor(int clip, int maxClip, COLORREF healthy = RGB(72, 210, 88)) {
	if (clip < 0) return healthy;
	if (maxClip <= 0) maxClip = clip > 0 ? clip : 1;
	int yellowTh = (maxClip * 20 + 99) / 100;
	int redTh = (maxClip * 10 + 99) / 100;
	if (yellowTh < 1) yellowTh = 1;
	if (redTh < 1) redTh = 1;
	if (clip <= redTh) return RGB(255, 72, 72);
	if (clip <= yellowTh) return RGB(255, 196, 72);
	return healthy;
}
