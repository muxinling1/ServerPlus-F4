#pragma once

#include <cstdint>

enum {
	kCsCi = 0, kCsSmoker, kCsBoomer, kCsHunter, kCsSpitter, kCsJockey, kCsCharger,
	kCsTank, kCsWitch, kCsHs,
	kCsPinned, kCsIncap, kCsDeath, kCsRevive, kCsDefib, kCsHeal, kCsRescue,
	// Special ops (counted only while the special statistics page is enabled)
	kCsMeleeSi, kCsSkeet, kCsMeleeSkeet, kCsCrownMelee, kCsTongueCut, kCsChargerLevel,
	kCsFfDamage, kCsFfDamageTaken,
	kCsTankDmg, kCsWitchDmg,    // checkpoint damage; scored on dmg page
	kCsStatN
};
// Page kinds (slot order depends on score / special toggles).
enum {
	kCsKindScore = 0,
	kCsKindKills,
	kCsKindDmg,
	kCsKindSi,
	kCsKindTeam,
	kCsKindSpec
};

// Per-type kill bases + team / penalty / special. Headshot applies hs_mul% only to the
// matching kill's base (not revive/special extras). Melee skeet / level do not also
// take the plain melee_si bonus.
struct ChapStatsScoreW {
	int ci, smoker, boomer, hunter, spitter, jockey, charger, witch, tank, hsMul;
	int revive, defib, heal, rescue;
	int pinned, incap, death;
	int meleeSi, skeet, meleeSkeet, crownMelee, tongueCut, chargerLevel;
	// Tank/Witch damage contribution: points per full 100 damage dealt (floor).
	int tankDmgPer100, witchDmgPer100;
	// Friendly-fire caused: points per damage * 100 (50 = 0.50, 25 = 0.25).
	int ffDmgMul;
};
struct ChapStatsRec {
	int userid;
	uint32_t acct;       // player_info_t::friendsID (0 = bot / unknown)
	int ch;              // survivor character 0..7, -1 unknown
	bool bot, survivor, present;
	int st[kCsStatN];
	// Headshots attributed to each kill type (kCsCi..kCsWitch) for base*hs_mul scoring.
	int hsKill[kCsWitch + 1];
	int fitPx;           // font px the fitted name was measured with (0 = stale)
	wchar_t name[32];
	wchar_t display[48];  // unique presentation name; userid remains the record identity
	wchar_t fit[48];
};
constexpr int kCsRecMax = 32;
struct ChapStatsSet {
	ChapStatsRec rec[kCsRecMax];
	int n;
};
struct ChapStatsScoreParts {
	// Fixed-point hundredths: all scoring views and toast deltas share this unit.
	int kills, hs, siKills, siHs, support, penalty, special, dmg, total;
};

struct ChapStatsScoreCategories {
	bool kills, si, damage, team, special;
};

// Owned by the chapter model. Event/Paint callers serialize access as before.
ChapStatsSet& ChapStatsLiveRecords();
ChapStatsSet& ChapStatsFrozenRecords();
ChapStatsRec* ChapStatsFindLiveRecord(int userid);
ChapStatsRec* ChapStatsAllocateLiveRecord(int userid);
void ChapStatsSetClear(ChapStatsSet& records);
bool ChapStatsRecAny(const ChapStatsRec& record);
void ChapStatsUniqueNames(ChapStatsSet& records);
void ChapStatsInvalidateNameFit();
void ChapStatsFreezeRecords();
void ChapStatsAddDamage(ChapStatsRec& record, int stat, int damage);

struct ChapStatsSnapshotInfo {
	bool valid;
	uint32_t frozenAt;
	char map[64];
	wchar_t campaign[64], chapter[64];
};

const ChapStatsSnapshotInfo& ChapStatsSnapshot();
void ChapStatsSnapshotReset();
void ChapStatsSnapshotRequest();
bool ChapStatsSnapshotPending();
void ChapStatsSnapshotConsumeRequest();
void ChapStatsSnapshotNextRound();
void ChapStatsSnapshotDiscardAttempt();
void ChapStatsSnapshotMarkFrozen(uint32_t now);
void ChapStatsSnapshotSetLocation(const char* map, const wchar_t* campaign, const wchar_t* chapter);
bool ChapStatsSnapshotExpire(uint32_t now);

int ChapStatsKills(const ChapStatsRec& record);
int ChapStatsDmgScoreCents(const ChapStatsRec& record, const ChapStatsScoreW& weights);
ChapStatsScoreParts ChapStatsComputeScore(const ChapStatsRec& record, const ChapStatsScoreW& weights,
	const ChapStatsScoreCategories& categories);
