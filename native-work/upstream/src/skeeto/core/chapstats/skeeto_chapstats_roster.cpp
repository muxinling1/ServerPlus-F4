#include "chapstats/skeeto_chapstats_roster.h"

#include "chapstats/skeeto_checkpoint_stats.h"
#include "clientux/system/skeeto_netvars.h"
#include "chapstats/skeeto_chapstats_model.h"
#include "settings/skeeto_chapstats_settings.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "hud/satellite/skeeto_hud.h"
#include "tab/skeeto_tab_board.h"
#include "platform/skeeto_player_resource.h"
#include "tab/skeeto_tab_board_state.h"
#include "tab/skeeto_tab_input.h"

#include <cstring>
#include <cwchar>

static void ChapStatsFillIdentity(ChapStatsRec& r, int ent, const PlayerInfo& pi) {
	uint32_t acct = 0;
	memcpy(&acct, pi.pad1 + 36, sizeof(acct)); // player_info_t::friendsID
	r.bot = PlayerInfoIsBot(pi);
	r.acct = r.bot ? 0 : acct;
	char tmp[33]{};
	memcpy(tmp, pi.name, 32);
	tmp[32] = 0;
	r.name[0] = 0;
	if (tmp[0] && MultiByteToWideChar(CP_UTF8, 0, tmp, -1, r.name, 32) <= 0)
		MultiByteToWideChar(CP_ACP, 0, tmp, -1, r.name, 32);
	r.name[31] = 0;
	wcsncpy(r.display, r.name[0] ? r.name : L"?", 47);
	r.display[47] = 0;
	r.fitPx = 0;
	void* e = EntGet(ent);
	if (e && EntReadable(e) && HudReadEntityIntOr(e, g_offTeam, 0) == 2)
		r.survivor = true;
}

ChapStatsRec* ChapStatsRecFor(int uid) {
	if (uid <= 0) return nullptr;
	if (ChapStatsRec* r = ChapStatsFindLiveRecord(uid)) return r;
	const int ent = EngPlayerForUserID(uid);
	if (ent <= 0 || ent > 32) return nullptr;
	PlayerInfo pi{};
	if (!EngPlayerInfo(ent, &pi) || pi.userid != uid) return nullptr;
	ChapStatsRec* r = ChapStatsAllocateLiveRecord(uid);
	if (!r) return nullptr;
	ChapStatsFillIdentity(*r, ent, pi);
	ChapStatsUniqueNames(ChapStatsLiveRecords());
	return r;
}

bool ChapStatsUidIsSurvivor(int uid) {
	if (uid <= 0) return false;
	const int ent = EngPlayerForUserID(uid);
	if (ent <= 0 || ent > 32) return false;
	void* e = EntGet(ent);
	return e && EntReadable(e) && HudReadEntityIntOr(e, g_offTeam, 0) == 2;
}

// Paint ~2 Hz: absolute checkpoint ledger for base kills / incap / death / revive / FF caused.
// Special ops and toasts stay on the event path.
void ChapStatsCkptPaintPump() {
	const bool wantChap = g_chapStatsSettings.enabled;
	const bool wantTab = TabBoardEnabled();
	if (!wantChap && !wantTab) return;
	if (!CkptZombieKillsReady()) return;
	if (!g_run.load(std::memory_order_relaxed) || !SkeetoFeaturesOn()
		|| !g_engine || !EngInGame()) return;
	static DWORD s_at = 0;
	const DWORD now = GetTickCount();
	if (s_at && now - s_at < 500u) return;
	s_at = now;

	// All survivor slots: checkpoint RecvProps are on every CTerrorPlayer the client has.
	for (int i = 1; i <= 32; ++i) {
		void* e = EntGet(i);
		if (!EntReadable(e)) continue;
		PlayerInfo pi{};
		if (!EngPlayerInfo(i, &pi) || pi.userid <= 0) continue;
		if (g_offTeam >= 0 && g_offTeam <= 0x4000) {
			const int* team = (const int*)((const uint8_t*)e + g_offTeam);
			if (!PtrCommitted(team) || *team != 2) continue;
		}
		int zk[kCkptZkN]{};
		if (!CkptReadZombieKills(e, zk)) continue;

		if (wantChap) {
			ChapStatsRec* r = ChapStatsRecFor(pi.userid);
			if (r) {
				r->st[kCsCi] = zk[0];
				r->st[kCsSmoker] = zk[1];
				r->st[kCsBoomer] = zk[2];
				r->st[kCsHunter] = zk[3];
				r->st[kCsSpitter] = zk[4];
				r->st[kCsJockey] = zk[5];
				r->st[kCsCharger] = zk[6];
				r->st[kCsWitch] = zk[7];
				r->st[kCsTank] = zk[8];
				ChapStatsApplyCheckpointFields(*r, e);
			}
		}
		if (wantTab) {
			// After a wipe, some clients keep leftover m_checkpointZombieKills.
			// Subtract the first sample for this attempt, and rebase if the engine later drops.
			int uid = pi.userid;
			int ci = zk[0];
			int si = 0;
			for (int k = 1; k < kCkptZkN; ++k) si += zk[k];
			if (PlayerInfoIsBot(pi)) {
				const int hu = TabPrIdleOwner(i, pi.userid);
				if (hu > 0) {
					uid = hu;
					const int he = EngPlayerForUserID(hu);
					void* hs = he > 0 ? EntGet(he) : nullptr;
					int zkH[kCkptZkN]{};
					if (hs && EntReadable(hs) && CkptReadZombieKills(hs, zkH)) {
						int ciH = zkH[0], siH = 0;
						for (int k = 1; k < kCkptZkN; ++k) siH += zkH[k];
						// Prefer the idle human's ledger only when it has counts; keep bot totals otherwise.
						if (ciH > 0 || siH > 0) { ci = ciH; si = siH; }
					} else if (ci <= 0 && si <= 0) {
						continue;
					}
				}
			}
			TabBoardSampleCheckpointKills(uid, ci, si);
		}
	}
}

// Paint thread, bounded 1..32: presence, survivor flag, character and names.
void ChapStatsRefreshPlayers() {
	ChapStatsSet& s = ChapStatsLiveRecords();
	if (s.n < 0 || s.n > kCsRecMax) s.n = 0;
	for (int i = 0; i < s.n; ++i) s.rec[i].present = false;
	if (!g_entlist) return;
	for (int i = 1; i <= 32; ++i) {
		void* e = EntGet(i);
		if (!e || !EntReadable(e)) continue;
		PlayerInfo pi{};
		if (!EngPlayerInfo(i, &pi) || !pi.name[0] || pi.userid <= 0) continue;
		const int team = HudReadEntityIntOr(e, g_offTeam, 0);
		ChapStatsRec* r = nullptr;
		for (int k = 0; k < s.n; ++k)
			if (s.rec[k].userid == pi.userid) { r = &s.rec[k]; break; }
		if (!r) {
			if (team != 2) continue; // only survivors get an empty row
			r = ChapStatsRecFor(pi.userid);
			if (!r) continue;
			// RecFor already filled identity; refresh again so a late friendsID
			// that arrived between EngPlayerForUserID and this pass is kept.
			ChapStatsFillIdentity(*r, i, pi);
		} else {
			uint32_t acct = 0;
			memcpy(&acct, pi.pad1 + 36, sizeof(acct));
			if (!PlayerInfoIsBot(pi) && r->acct && acct && r->acct != acct) {
				// Same userid, different account: never carry numbers over.
				const int uid = r->userid;
				memset(r, 0, sizeof(*r));
				r->userid = uid;
				r->ch = -1;
			}
			ChapStatsFillIdentity(*r, i, pi);
		}
		r->present = true;
		if (team == 2) {
			r->survivor = true;
			const int raw = HudReadEntityIntOr(e, g_offSurvivorCharacter, -1);
			int prop = TeamHudResolveAvatarProp(e, raw, &pi);
			if (prop < 0 || prop > 7) prop = r->ch;
			r->ch = prop;
		}
	}
	ChapStatsUniqueNames(s);
}

static bool CkptReadIntField(void* e, int off, int* out) {
	if (!e || !out || off < 0 || off > 0x4000) return false;
	int* p = (int*)((uint8_t*)e + off);
	if (!PtrCommitted(p)) return false;
	*out = *p;
	return *out >= 0 && *out <= 1000000;
}

void ChapStatsApplyCheckpointFields(ChapStatsRec& record, void* e) {
	int v = 0;
	if (CkptReadIntField(e, g_offCkptHeadshots, &v) && v > record.st[kCsHs])
		record.st[kCsHs] = v;
	if (CkptReadIntField(e, g_offCkptIncaps, &v)) record.st[kCsIncap] = v;
	if (CkptReadIntField(e, g_offCkptDeaths, &v)) record.st[kCsDeath] = v;
	if (CkptReadIntField(e, g_offCkptReviveOther, &v)) record.st[kCsRevive] = v;
	if (CkptReadIntField(e, g_offCheckpointDamageToTank, &v)) record.st[kCsTankDmg] = v;
	if (CkptReadIntField(e, g_offCheckpointDamageToWitch, &v)) record.st[kCsWitchDmg] = v;
}
