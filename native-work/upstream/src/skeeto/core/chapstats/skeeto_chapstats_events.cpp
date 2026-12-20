#include "chapstats/skeeto_chapstats_events.h"
#include "shared/skeeto_animation_clock.h"

#include "chapstats/skeeto_chapstats_event_state.h"
#include "chapstats/skeeto_chapstats_events_host.h"
#include "chapstats/skeeto_chapstats_model.h"
#include "chapstats/skeeto_chapstats_roster.h"
#include "chapstats/skeeto_checkpoint_stats.h"
#include "settings/skeeto_chapstats_settings.h"
#include "bus/skeeto_host.h"
#include "hud/satellite/skeeto_hud.h"
#include "killfeed/skeeto_killfeed_mod_externs.h"
#include "killfeed/skeeto_killfeed_types.h"

#include <cstring>

static DWORD ChapStatsScoreHudPush(int uid, int before, int after, int kind, int stat, int detail) {
	if (before == after || !ChapStatsScoreHudCaptureWanted(uid)) return 0;
	const DWORD now = SkeetoAnimationMs();
	ChapStatsAppendScoreToast({ after - before, kind, stat, detail, now });
	return now;
}

static void ChapStatsBump(int uid, int stat, int detail = kCsDetailNone) {
	ChapStatsRec* r = ChapStatsRecFor(uid);
	if (!r || stat < 0 || stat >= kCsStatN) return;
	const bool toast = ChapStatsScoreHudCaptureWanted(uid);
	const int before = toast ? ChapStatsScoreTotal(*r) : 0;
	++r->st[stat];
	if (toast) {
		const int kind = (stat == kCsCi) ? kCsToastCommon
			: ((stat >= kCsSmoker && stat <= kCsWitch) ? kCsToastSi
				: (stat == kCsRevive ? kCsToastRevive
					: ((stat == kCsDefib || stat == kCsHeal || stat == kCsRescue) ? kCsToastSupport
						: ((stat == kCsPinned || stat == kCsIncap || stat == kCsDeath) ? kCsToastPenalty
							: kCsToastSpecial))));
		ChapStatsScoreHudPush(uid, before, ChapStatsScoreTotal(*r), kind, stat, detail);
	}
}

void ChapStatsBumpDamage(int uid, int damage) {
	if (damage <= 0) return;
	// Caused FF stays on player_hurt_concise (Paint). m_checkpointSurvivorDamage is not
	// a reliable live substitute for the chapter FF ledger.
	ChapStatsRec* r = ChapStatsRecFor(uid);
	if (!r) return;
	const bool toast = ChapStatsScoreHudCaptureWanted(uid);
	const int before = toast ? ChapStatsScoreTotal(*r) : 0;
	ChapStatsAddDamage(*r, kCsFfDamage, damage);
	if (toast)
		ChapStatsScoreHudPush(uid, before, ChapStatsScoreTotal(*r),
			kCsToastPenalty, kCsFfDamage, kCsDetailNone);
}

void ChapStatsBumpTakenDamage(int uid, int damage) {
	if (damage <= 0) return;
	ChapStatsRec* r = ChapStatsRecFor(uid);
	if (!r) return;
	ChapStatsAddDamage(*r, kCsFfDamageTaken, damage);
}

// AI Tank deaths may arrive as player_death(Tank) and tank_killed: credit once.
static bool ChapStatsTankDup(int tankUid) {
	return tankUid > 0 && ChapStatsTankAlreadyCounted(tankUid, GetTickCount());
}

// Event thread = game thread. Records counters only; O(1) string dispatch.
void ChapStatsOnEvent(const char* n, void* ev) {
	if (!g_chapStatsSettings.enabled || !n || !ev) return;
	switch (n[0]) {
	case 'i':
		if (!strcmp(n, "infected_death")) {
			// Witch also fires infected_death; undo only needed when ledger is unavailable.
			ChapStatsForgetCommonKill();
			const int atk = EvInt(ev, "attacker", 0);
			ChapStatsRec* r = ChapStatsRecFor(atk);
			if (!r) return;
			const bool headshot = EvBool(ev, "headshot", false);
			const bool toast = ChapStatsScoreHudCaptureWanted(atk);
			const int before = toast ? ChapStatsScoreTotal(*r) : 0;
			const bool ckpt = CkptZombieKillsReady();
			if (!ckpt) ++r->st[kCsCi];
			if (headshot) {
				++r->st[kCsHs]; // keep event HS even when kill ledger is checkpoint-backed
				++r->hsKill[kCsCi]; // score breakdown still needs per-type HS
			}
			DWORD toastAt = 0;
			if (toast) {
				// Ledger owns the counter; temp +1 so score toast still has a delta.
				if (ckpt) {
					++r->st[kCsCi];
					if (headshot) ++r->st[kCsHs];
				}
				// Undo must match the exact sample appended to the score HUD.
				toastAt = ChapStatsScoreHudPush(atk, before, ChapStatsScoreTotal(*r),
					headshot ? kCsToastHeadshot : kCsToastCommon, kCsCi, kCsDetailNone);
				if (ckpt) {
					--r->st[kCsCi];
					if (headshot) --r->st[kCsHs];
				}
			}
			// Witch also fires infected_death. Arm undo so witch_killed can strip the
			// CI miscount. Under checkpoint the kill total is ledger-owned (undoCi=false)
			// but event HS / toast still need cleanup.
			if (!ckpt || headshot || toast)
				ChapStatsRememberCommonKill({ atk, headshot, toast, toastAt, true, !ckpt });
		}
		return;
	case 'p':
		if (!strcmp(n, "player_death")) {
			const int vic = EvInt(ev, "userid", 0);
			const int atk = EvInt(ev, "attacker", 0);
			const int kind = KillFeedVicKind(EvStr(ev, "victimname"));
			int stat = -1;
			switch (kind) {
			case kKfVicSmoker: stat = kCsSmoker; break;
			case kKfVicBoomer: stat = kCsBoomer; break;
			case kKfVicHunter: stat = kCsHunter; break;
			case kKfVicSpitter: stat = kCsSpitter; break;
			case kKfVicJockey: stat = kCsJockey; break;
			case kKfVicCharger: stat = kCsCharger; break;
			case kKfVicTank: stat = kCsTank; break;
			default: break;
			}
			if (stat >= 0) {
				if (atk <= 0 || atk == vic) return;
				if (stat == kCsTank && ChapStatsTankDup(vic)) return;
				ChapStatsRec* r = ChapStatsRecFor(atk);
				if (!r) return;
				const bool headshot = EvBool(ev, "headshot", false);
				const bool toast = ChapStatsScoreHudCaptureWanted(atk);
				const int before = toast ? ChapStatsScoreTotal(*r) : 0;
				int killDetail = kCsDetailNone;
				const bool ckpt = CkptZombieKillsReady();
				if (!ckpt) ++r->st[stat];
				if (headshot) {
					++r->st[kCsHs]; // keep event HS even when kill ledger is checkpoint-backed
					if (stat >= kCsCi && stat <= kCsWitch) ++r->hsKill[stat];
				}
				if (g_chapStatsSettings.special && stat >= kCsSmoker && stat <= kCsCharger) {
					const bool melee = EventWeaponIsMelee(ev);
					if (melee) { ++r->st[kCsMeleeSi]; killDetail = kCsDetailMelee; }
					if (stat == kCsHunter || stat == kCsJockey) {
						const int ve = EngPlayerForUserID(vic);
						if (VictimWasAirborne(ve, stat == kCsJockey)) {
							++r->st[melee ? kCsMeleeSkeet : kCsSkeet];
							killDetail = melee ? kCsDetailMeleeSkeet : kCsDetailSkeet;
						}
					} else if (stat == kCsCharger && melee) {
						const int ve = EngPlayerForUserID(vic);
						if (WorldNoticeWasCharging(ve)) {
							++r->st[kCsChargerLevel];
							killDetail = kCsDetailChargerLevel;
						}
					}
				}
				if (toast) {
					if (ckpt) {
						++r->st[stat];
						if (headshot) ++r->st[kCsHs];
					}
					ChapStatsScoreHudPush(atk, before, ChapStatsScoreTotal(*r),
						headshot ? kCsToastHeadshot : kCsToastSi, stat, killDetail);
					if (ckpt) {
						--r->st[stat];
						if (headshot) --r->st[kCsHs];
					}
				}
				return;
			}
			if (kind == kKfVicPlayer && ChapStatsUidIsSurvivor(vic)
				&& !ChapStatsCheckpointHasStat(kCsDeath))
				ChapStatsBump(vic, kCsDeath);
		} else if (!strcmp(n, "player_incapacitated")) {
			const int uid = EvInt(ev, "userid", 0);
			if (ChapStatsUidIsSurvivor(uid)
				&& !ChapStatsCheckpointHasStat(kCsIncap))
				ChapStatsBump(uid, kCsIncap);
		} else if (!strcmp(n, "pounce_stopped")) {
			const int who = EvInt(ev, "userid", 0);
			if (who > 0 && who != EvInt(ev, "victim", 0)) ChapStatsBump(who, kCsRescue, kCsDetailHunter);
		}
		return;
	case 't':
		if (!strcmp(n, "tank_killed")) {
			const int atk = EvInt(ev, "attacker", 0);
			const int tank = EvInt(ev, "userid", 0);
			if (atk <= 0 || atk == tank || ChapStatsTankDup(tank)) return;
			if (!CkptZombieKillsReady())
				ChapStatsBump(atk, kCsTank);
		} else if (!strcmp(n, "tongue_pull_stopped")) {
			const int who = EvInt(ev, "userid", 0);
			const int vic = EvInt(ev, "victim", 0);
			if (who > 0 && who != vic) ChapStatsBump(who, kCsRescue, kCsDetailSmoker);
			if (g_chapStatsSettings.special && who > 0 && EvInt(ev, "release_type", 0) == 4)
				ChapStatsBump(who, kCsTongueCut);
		}
		return;
	case 'l':
		if (!strcmp(n, "lunge_pounce")) ChapStatsBump(EvInt(ev, "victim", 0), kCsPinned, kCsDetailHunter);
		return;
	case 'j':
		if (!strcmp(n, "jockey_ride")) {
			ChapStatsBump(EvInt(ev, "victim", 0), kCsPinned, kCsDetailJockey);
		} else if (!strcmp(n, "jockey_ride_end")) {
			const int who = EvInt(ev, "rescuer", 0);
			if (who > 0 && who != EvInt(ev, "victim", 0)) ChapStatsBump(who, kCsRescue, kCsDetailJockey);
		}
		return;
	case 'c':
		if (!strcmp(n, "choke_start")) {
			// Pulling still allows self-clear; count only the choking phase.
			ChapStatsBump(EvInt(ev, "victim", 0), kCsPinned, kCsDetailSmoker);
		} else if (!strcmp(n, "charger_pummel_start")) {
			// Collision/carry can end with the Charger killed before any pummel.
			ChapStatsBump(EvInt(ev, "victim", 0), kCsPinned, kCsDetailChargerPummel);
		} else if (!strcmp(n, "charger_pummel_end")) {
			const int who = EvInt(ev, "rescuer", 0);
			if (who > 0 && who != EvInt(ev, "victim", 0)) ChapStatsBump(who, kCsRescue, kCsDetailChargerPummel);
		}
		return;
	case 'w':
		if (!strcmp(n, "witch_killed")) {
			const int who = EvInt(ev, "userid", 0);
			const auto& undo = ChapStatsPendingCommonKill();
			if (undo.valid && undo.uid == who) {
				ChapStatsRec* undoRec = ChapStatsRecFor(who);
				if (undoRec) {
					ChapStatsRevertCommonKill(*undoRec, undo);
					Log("chap-ci-undo uid=%d hs=%d toast=%d undoCi=%d", who, undo.hs ? 1 : 0,
						undo.toast ? 1 : 0, undo.undoCi ? 1 : 0);
				} else {
					Log("chap-ci-undo miss uid=%d", who);
				}
				ChapStatsForgetCommonKill();
			} else if (undo.valid) {
				Log("chap-ci-undo miss uid=%d slot=%d valid=%d", who, undo.uid,
					undo.valid ? 1 : 0);
				ChapStatsForgetCommonKill();
			}
			ChapStatsRec* r = ChapStatsRecFor(who);
			if (!r) return;
			const bool toast = ChapStatsScoreHudCaptureWanted(who);
			const int before = toast ? ChapStatsScoreTotal(*r) : 0;
			const bool ckpt = CkptZombieKillsReady();
			if (!ckpt)
				++r->st[kCsWitch];
			bool crownMelee = false;
			// witch_killed has no weapon field. EventWeaponIsMelee falls back
			// to our active weapon, which cannot identify a teammate's weapon.
			if (g_chapStatsSettings.special && who > 0
				&& EngPlayerForUserID(who) == EngLocal() && EventWeaponIsMelee(ev)) {
				++r->st[kCsCrownMelee];
				crownMelee = true;
			}
			if (toast) {
				if (ckpt) ++r->st[kCsWitch];
				ChapStatsScoreHudPush(who, before, ChapStatsScoreTotal(*r),
					crownMelee ? kCsToastSpecial : kCsToastSi, kCsWitch,
					crownMelee ? kCsDetailCrownMelee : kCsDetailNone);
				if (ckpt) --r->st[kCsWitch];
			}
		}
		return;
	case 'r':
		if (!strcmp(n, "revive_success")) {
			const int who = EvInt(ev, "userid", 0);
			if (who > 0 && who != EvInt(ev, "subject", 0)
				&& !ChapStatsCheckpointHasStat(kCsRevive))
				ChapStatsBump(who, kCsRevive);
		} else if (!strcmp(n, "round_start")) {
			// Data-only freeze if Paint has not run yet — never WarmFonts / face
			// bind on the event thread (Surface / material work stays on Paint).
			if (ChapStatsSnapshotPending()) ChapStatsFreezeFromEvent();
			ChapStatsClearScoreToasts();
			ChapStatsSetClear(ChapStatsLiveRecords());
			ChapStatsSnapshotNextRound();
			ChapStatsResetTankDedup(false);
		}
		return;
	case 'd':
		if (!strcmp(n, "defibrillator_used")) ChapStatsBump(EvInt(ev, "userid", 0), kCsDefib);
		return;
	case 'h':
		if (!strcmp(n, "heal_success")) {
			const int who = EvInt(ev, "userid", 0);
			if (who > 0 && who != EvInt(ev, "subject", 0)) ChapStatsBump(who, kCsHeal);
		}
		return;
	case 'm':
		if (!strcmp(n, "map_transition")) ChapStatsSnapshotRequest();
		else if (!strcmp(n, "mission_lost")) {
			// Wipe: this attempt is not settled; the restart's round_start clears it.
			ChapStatsClearScoreToasts();
			ChapStatsSetClear(ChapStatsLiveRecords());
			ChapStatsSnapshotDiscardAttempt();
		}
		return;
	default:
		return;
	}
}
