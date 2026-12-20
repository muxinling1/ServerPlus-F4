#include "chapstats/skeeto_chapstats_model.h"
#include "clientux/combat/skeeto_damage_events.h"

#include <cstring>
#include <cwchar>

static ChapStatsSet g_csLive{};
static ChapStatsSet g_csSnap{};
static ChapStatsSnapshotInfo g_csSnapshot{};
static bool g_csFreezePending = false;
static bool g_csFrozenThisRound = false;

ChapStatsSet& ChapStatsLiveRecords() { return g_csLive; }
ChapStatsSet& ChapStatsFrozenRecords() { return g_csSnap; }

void ChapStatsSetClear(ChapStatsSet& s) {
	s.n = 0;
}


const ChapStatsSnapshotInfo& ChapStatsSnapshot() { return g_csSnapshot; }

void ChapStatsSnapshotReset() {
	ChapStatsSetClear(g_csSnap);
	g_csSnapshot = {};
	ChapStatsSnapshotNextRound();
}

void ChapStatsSnapshotRequest() {
	// An expired snapshot permits the next map transition even without round_start.
	if (g_csFrozenThisRound && (g_csSnapshot.valid || g_csFreezePending)) return;
	g_csFrozenThisRound = true;
	g_csFreezePending = true;
}

bool ChapStatsSnapshotPending() { return g_csFreezePending; }

void ChapStatsSnapshotConsumeRequest() {
	g_csFreezePending = false;
}

void ChapStatsSnapshotNextRound() {
	g_csFrozenThisRound = false;
	g_csFreezePending = false;
}

void ChapStatsSnapshotDiscardAttempt() {
	g_csFreezePending = false;
	g_csFrozenThisRound = true;
}

void ChapStatsSnapshotMarkFrozen(uint32_t now) {
	g_csSnapshot.valid = true;
	g_csSnapshot.frozenAt = now;
}

void ChapStatsSnapshotSetLocation(const char* map, const wchar_t* campaign, const wchar_t* chapter) {
	strncpy_s(g_csSnapshot.map, map, _TRUNCATE);
	wcsncpy_s(g_csSnapshot.campaign, campaign, _TRUNCATE);
	wcsncpy_s(g_csSnapshot.chapter, chapter, _TRUNCATE);
}

bool ChapStatsSnapshotExpire(uint32_t now) {
	if (!g_csSnapshot.valid || static_cast<int32_t>(now - g_csSnapshot.frozenAt) <= 1500)
		return false;
	g_csSnapshot.valid = false;
	g_csFrozenThisRound = false;
	return true;
}

bool ChapStatsRecAny(const ChapStatsRec& r) {
	for (int i = 0; i < kCsStatN; ++i)
		if (r.st[i]) return true;
	return false;
}

// Keep same-character survivors as separate rows; suffix only identical labels.
// Bounded by the 32 player slots and called on refresh/freeze, never every Paint.
void ChapStatsUniqueNames(ChapStatsSet& s) {
	const int n = (s.n >= 0 && s.n <= kCsRecMax) ? s.n : 0;
	for (int i = 0; i < n; ++i) {
		ChapStatsRec& r = s.rec[i];
		const wchar_t* base = r.name[0] ? r.name : L"?";
		if (!r.survivor) {
			wcsncpy(r.display, base, 47);
			r.display[47] = 0;
			r.fitPx = 0;
			continue;
		}
		int occurrence = 0;
		for (int j = 0; j < i; ++j)
			if (s.rec[j].survivor
				&& !wcscmp(s.rec[j].name[0] ? s.rec[j].name : L"?", base)) ++occurrence;
		if (!occurrence) {
			wcsncpy(r.display, base, 47);
			r.display[47] = 0;
			r.fitPx = 0;
			continue;
		}
		int suffix = occurrence;
		for (;;) {
			swprintf_s(r.display, 48, L"%s (%d)", base, suffix);
			bool collision = false;
			for (int j = 0; j < i; ++j)
				if (s.rec[j].survivor && !wcscmp(s.rec[j].display, r.display)) { collision = true; break; }
			if (!collision) {
				for (int j = i + 1; j < n; ++j)
					if (s.rec[j].survivor
						&& !wcscmp(s.rec[j].name[0] ? s.rec[j].name : L"?", r.display)) { collision = true; break; }
			}
			if (!collision || suffix >= 99) break;
			++suffix;
		}
		r.fitPx = 0;
	}
}

void ChapStatsInvalidateNameFit() {
	for (int i = 0; i < g_csLive.n && i < kCsRecMax; ++i) g_csLive.rec[i].fitPx = 0;
	for (int i = 0; i < g_csSnap.n && i < kCsRecMax; ++i) g_csSnap.rec[i].fitPx = 0;
}

// Slot for a new userid when all 32 are used: only a record with no stats that is
// no longer present may be recycled (never hands old numbers to a newcomer).
static int ChapStatsEvictSlot(ChapStatsSet& s) {
	for (int i = 0; i < s.n; ++i)
		if (!s.rec[i].present && !ChapStatsRecAny(s.rec[i])) return i;
	return -1;
}

ChapStatsRec* ChapStatsFindLiveRecord(int uid) {
	ChapStatsSet& s = g_csLive;
	if (s.n < 0 || s.n > kCsRecMax) s.n = 0;
	for (int i = 0; i < s.n; ++i)
		if (s.rec[i].userid == uid) return &s.rec[i];
	return nullptr;
}

ChapStatsRec* ChapStatsAllocateLiveRecord(int uid) {
	ChapStatsSet& s = g_csLive;
	int slot = s.n < kCsRecMax ? s.n : ChapStatsEvictSlot(s);
	if (slot < 0) return nullptr;
	if (slot == s.n) ++s.n;
	ChapStatsRec& r = s.rec[slot];
	memset(&r, 0, sizeof(r));
	r.userid = uid;
	r.ch = -1;
	r.present = true;
	return &r;
}

void ChapStatsFreezeRecords() {
	// Keep every currently present userid as its own row, including survivors that
	// share a character. Preserve the old takeover behavior only for absent records:
	// their counters may fold into one present same-character row.
	{
		ChapStatsSet out{};
		out.n = 0;
		int slotByCh[8];
		for (int i = 0; i < 8; ++i) slotByCh[i] = -1;
		const int n = (g_csLive.n >= 0 && g_csLive.n <= kCsRecMax) ? g_csLive.n : 0;
		auto mergeSt = [](ChapStatsRec& dst, const ChapStatsRec& src) {
			for (int s = 0; s < kCsStatN; ++s) dst.st[s] += src.st[s];
			for (int s = 0; s <= kCsWitch; ++s) dst.hsKill[s] += src.hsKill[s];
		};
		for (int i = 0; i < n; ++i) {
			const ChapStatsRec& src = g_csLive.rec[i];
			if (!src.present || !src.survivor) continue;
			if (out.n >= kCsRecMax) continue;
			const int slot = out.n++;
			out.rec[slot] = src;
			if (src.ch >= 0 && src.ch < 8 && slotByCh[src.ch] < 0)
				slotByCh[src.ch] = slot;
		}
		for (int i = 0; i < n; ++i) {
			const ChapStatsRec& src = g_csLive.rec[i];
			if (src.present || !src.survivor || src.ch < 0 || src.ch > 7) continue;
			bool any = false;
			for (int s = 0; s < kCsStatN; ++s) if (src.st[s]) { any = true; break; }
			if (!any) continue;
			const int slot = slotByCh[src.ch];
			if (slot < 0) continue; // no present owner of this character — drop (left the squad)
			mergeSt(out.rec[slot], src);
		}
		g_csSnap = out;
		ChapStatsUniqueNames(g_csSnap);
	}
}

void ChapStatsAddDamage(ChapStatsRec& record, int stat, int damage) {
	if (damage > 0x7fffffff - record.st[stat])
		record.st[stat] = 0x7fffffff;
	else
		record.st[stat] += damage;
}

static int ChapStatsKillBasePts(const ChapStatsScoreW& w, int kind) {
	switch (kind) {
	case kCsCi: return w.ci;
	case kCsSmoker: return w.smoker;
	case kCsBoomer: return w.boomer;
	case kCsHunter: return w.hunter;
	case kCsSpitter: return w.spitter;
	case kCsJockey: return w.jockey;
	case kCsCharger: return w.charger;
	case kCsTank: return w.tank;
	case kCsWitch: return w.witch;
	default: return 0;
	}
}

int ChapStatsKills(const ChapStatsRec& r) {
	int k = 0;
	for (int i = kCsCi; i <= kCsTank; ++i) k += r.st[i];
	return k;
}

// Per full 100 damage (floor: 879 Tank with tank_dmg_per_100=1 -> +8).
int ChapStatsDmgScoreCents(const ChapStatsRec& r, const ChapStatsScoreW& w) {
	int tank = r.st[kCsTankDmg];
	int witch = r.st[kCsWitchDmg];
	if (tank < 0) tank = 0;
	if (witch < 0) witch = 0;
	return (tank / 100 * w.tankDmgPer100 + witch / 100 * w.witchDmgPer100) * 100;
}

ChapStatsScoreParts ChapStatsComputeScore(const ChapStatsRec& r, const ChapStatsScoreW& w,
	const ChapStatsScoreCategories& categories) {
	ChapStatsScoreParts p{};
	for (int k = kCsCi; k <= kCsWitch; ++k) {
		const bool si = k >= kCsSmoker && k <= kCsCharger;
		if (!(si ? categories.si : categories.kills)) continue;
		const int base = ChapStatsKillBasePts(w, k);
		p.kills += r.st[k] * base * 100;
		// Keep the fractional bonus: base 1 with hs_mul 125 is 25 cents.
		p.hs += r.hsKill[k] * base * (w.hsMul - 100);
		if (si) {
			p.siKills += r.st[k] * base * 100;
			p.siHs += r.hsKill[k] * base * (w.hsMul - 100);
		}
	}
	if (categories.damage)
		p.dmg = ChapStatsDmgScoreCents(r, w);
	if (categories.team) {
		p.support = (r.st[kCsRevive] * w.revive + r.st[kCsDefib] * w.defib
			+ r.st[kCsHeal] * w.heal + r.st[kCsRescue] * w.rescue) * 100;
		p.penalty = (r.st[kCsPinned] * w.pinned + r.st[kCsIncap] * w.incap + r.st[kCsDeath] * w.death) * 100
			- skeeto_damage::FriendlyFirePenaltyCents(r.st[kCsFfDamage], w.ffDmgMul);
	}
	if (categories.special) {
		// Plain melee SI only: knife skeet / level already pay their own bonus.
		int plainMelee = r.st[kCsMeleeSi] - r.st[kCsMeleeSkeet] - r.st[kCsChargerLevel];
		if (plainMelee < 0) plainMelee = 0;
		p.special = (plainMelee * w.meleeSi + r.st[kCsSkeet] * w.skeet
			+ r.st[kCsMeleeSkeet] * w.meleeSkeet + r.st[kCsCrownMelee] * w.crownMelee
			+ r.st[kCsTongueCut] * w.tongueCut + r.st[kCsChargerLevel] * w.chargerLevel) * 100;
	}
	p.total = p.kills + p.hs + p.support + p.penalty + p.special + p.dmg;
	return p;
}
