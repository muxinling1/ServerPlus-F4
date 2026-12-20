#pragma once
// Kill feed HUD — true TU API (defs in skeeto_killfeed_mod.cpp).
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

void KillFeedSettingsResetDefaults();
void KillFeedClear();
void KillFeedPaint();
// Newest first. Borrowed strings are only valid during this Paint.
struct KillFeedEntry {
	const wchar_t *attacker, *victim;
	DWORD age;
	int weapon;
	bool local, headshot, infected;
	int victimKind;
	char melee[40];
};
int KillFeedBindVictimPortrait(int kind);
bool KillFeedRecent(int index, DWORD now, KillFeedEntry& out);
void KillFeedOnPlayerDeath(void* ev);
void KillFeedOnWitchKilled(void* ev);
void KillFeedOnGoldEvent(void* ev, const char* name);
void KillFeedMarkChargeBreak(int victimUid, int attackerUid);
void KillFeedMarkHunterHead(int victimUid, int attackerUid);
void KillFeedMarkJockeyHead(int victimUid, int attackerUid);
void KillFeedRecordTick();
void KillFeedResetPos();
void KillFeedNudgeScreen(int dx, int dy);
void ClampKillFeed();
void KillFeedCopyUtf8(wchar_t* dst, int cap, const char* utf8);
