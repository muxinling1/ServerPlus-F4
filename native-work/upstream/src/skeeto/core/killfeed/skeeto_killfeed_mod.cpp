#include "killfeed/skeeto_killfeed_mod.h"
#include "shared/skeeto_animation_clock.h"
#include "hud/signal/skeeto_signal_hud.h"
#include "killfeed/skeeto_killfeed_mod_externs.h"
#include "killfeed/skeeto_killfeed_cs2.h"
#include "killfeed/skeeto_killfeed_types.h"
#include "settings/skeeto_settings_registry.h"
#include "bus/skeeto_proxy_bridge.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "bus/skeeto_host.h"
#include "bus/helpers/skeeto_memread.h"
#include "shared/skeeto_runtime.h"
#include "shared/skeeto_ui_text.h"
#include "hud/satellite/skeeto_hud.h"
#include "hud/team/skeeto_team_hud_icons.h"
#include "hud/skeeto_infected_portrait.h"
#include "platform/skeeto_vgui_panel.h"
#include "menu/shell/skeeto_menu_pages.h"
#include <Windows.h>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdint>

// KillFeed: player_death / witch_killed only. No Trace, no entity-table walk.
static constexpr int kKillFeedMax = 5;
static constexpr DWORD kKillFeedLifeMs = 5200;
static constexpr DWORD kKillFeedInMs = 180;
static constexpr DWORD kKillFeedOutMs = 260;
static constexpr DWORD kKillFeedCs2HoldLocalMs = 7500;
static constexpr DWORD kKillFeedCs2HoldOtherMs = 5000;
static constexpr DWORD kKillFeedCs2OutMs = 1000;
static constexpr int kKfPistol = 0, kKfSmg = 1, kKfRifle = 2, kKfShot = 3, kKfSniper = 4,
	kKfM60 = 5, kKfGl = 6, kKfMelee = 7, kKfSaw = 8, kKfFire = 9, kKfBlast = 10,
	kKfShove = 11, kKfSi = 12, kKfWitchAtk = 13, kKfCi = 14, kKfWorld = 15,
	kKfFall = 16, kKfUnknown = 17,
	kKfShotPump = 18, kKfShotAuto = 19; // silhouette variants of shotgun
struct KillFeedRow {
	wchar_t atk[20];
	wchar_t vic[20];
	char wepKey[32];
	int witchWeaponUid; // resolve absent witch_killed weapon once on Paint
	int wep;
	int vicKind;
	int atkUid;
	int vicUid;
	int atkTeam;
	int vicTeam;
	int atkSlot;
	int streakOrdinal;
	unsigned streakId;
	bool hs;
	bool melee;
	bool fire;
	bool blast;
	bool localAtk;
	bool localVic;
	bool envOnly;
	bool chargeBreak;
	bool hunterAirshot;
	bool jockeyAirshot;
	DWORD chargeBorn;
	DWORD born;
	unsigned seq;
	float y;
};
static KillFeedRow g_killFeed[kKillFeedMax]{};
static int g_killFeedN = 0;
static unsigned g_killFeedSeq = 0;
static int g_killFeedLogLeft = 8;
static int g_killFeedLastWitch = 0;
static DWORD g_killFeedLastWitchAt = 0;
struct KillFeedStreak {
	int uid;
	int count;
	unsigned id;
	DWORD lastKill;
	DWORD comicBorn;
	DWORD stoppedAt;
	bool stopped;
};
static KillFeedStreak g_kfStreaks[65]{};
static unsigned g_kfNextStreakId = 0;
struct KillFeedGoldMark {
	int victimUid;
	int attackerUid;
	DWORD born;
};
static KillFeedGoldMark g_kfCharges[8]{};
static KillFeedGoldMark g_kfHunterHeads[8]{};
static KillFeedGoldMark g_kfJockeyHeads[8]{};
static int g_kfNextCharge = 0;
static int g_kfNextHunter = 0;
static int g_kfNextJockey = 0;

static bool KillFeedStyleCs2() { return g_optKillFeedStyle == 1; }

static void KillFeedClearCs2State() {
	memset(g_kfStreaks, 0, sizeof(g_kfStreaks));
	g_kfNextStreakId = 0;
	memset(g_kfCharges, 0, sizeof(g_kfCharges));
	memset(g_kfHunterHeads, 0, sizeof(g_kfHunterHeads));
	memset(g_kfJockeyHeads, 0, sizeof(g_kfJockeyHeads));
	g_kfNextCharge = g_kfNextHunter = g_kfNextJockey = 0;
}

void KillFeedClear() {
	memset(g_killFeed, 0, sizeof(g_killFeed));
	g_killFeedN = 0;
	g_killFeedLastWitch = 0;
	g_killFeedLastWitchAt = 0;
	KillFeedClearCs2State();
}

void KillFeedResetPos() {
	g_killFeedAbs = false;
	g_killFeedAlign = 2;
	g_killFeedOffX = 0;
	g_killFeedOffY = 0;
}

void KillFeedNudgeScreen(int dx, int dy) {
	HudNudgeAbs(&g_killFeedAbs, &g_killFeedOffX, &g_killFeedOffY, g_killFeedAlign, dx, dy);
}

struct KillFeedCvarPin {
	const char* name;
	void* var;
	float snap;
	bool have;
};
static KillFeedCvarPin g_kfCvarDmg{};
static KillFeedCvarPin g_kfCvarThreats{};
static KillFeedCvarPin g_kfCvarBots{};
static bool g_kfCvarsPinned = false;
static int g_kfRecordLogLeft = 4;

static bool KillFeedHideVanillaWanted() {
	return (g_optKillFeed || SignalHudNeedsKillFeed()) && !HudCustomHidden()
		&& g_run.load(std::memory_order_relaxed) && SkeetoFeaturesOn();
}

static void KillFeedPinCvar(KillFeedCvarPin* p, const char* name, float want) {
	if (!p || !name || !name[0]) return;
	p->name = name;
	if (!p->var) p->var = CvarFind(name);
	if (!p->var) return;
	if (!p->have) {
		float f = want;
		if (CvarReadPair(p->var, nullptr, &f))
			p->snap = f;
		else
			p->snap = want;
		p->have = true;
	}
	float cur = want;
	if (!CvarReadPair(p->var, nullptr, &cur) || cur != want) {
		char buf[32]{};
		snprintf(buf, sizeof(buf), "%g", (double)want);
		CvarWriteValue(name, buf);
	}
}

static void KillFeedUnpinCvar(KillFeedCvarPin* p) {
	if (!p || !p->var || !p->have) {
		if (p) p->have = false;
		return;
	}
	if (p->name && p->name[0]) {
		char buf[32]{};
		snprintf(buf, sizeof(buf), "%g", (double)p->snap);
		CvarWriteValue(p->name, buf);
	}
	p->have = false;
}

static bool KillFeedIsDmgRecord(const char* n, const char* cls) {
	if (n && n[0] && strstr(n, "PZDamageRecord"))
		return true;
	if (cls && cls[0] && strstr(cls, "PZDamageRecord"))
		return true;
	return false;
}

static void KillFeedRecordConsider(unsigned int p) {
	if (!p) return;
	if (KillFeedIsDmgRecord(HudVguiName(p), HudVguiClass(p)))
		HudVguiBagAdd(&g_hvDmgRecord, p);
}

static void KillFeedRecordSearchOnce() {
	if (!HudVguiSearchContextOk()) return;
	const unsigned int client = HudVguiEnginePanel(kPanelClientDll);
	if (!client) return;
	HudVguiVisitViewportLeaves(client, KillFeedRecordConsider);
	if (g_hvDmgRecord.n > 0 && g_kfRecordLogLeft > 0) {
		--g_kfRecordLogLeft;
		Log("killfeed: pz-record n=%d name=%s class=%s",
			g_hvDmgRecord.n,
			HudVguiName(g_hvDmgRecord.pan[0]),
			HudVguiClass(g_hvDmgRecord.pan[0]));
	}
}

static void KillFeedRecordApply(bool hide) {
	HudVguiApplyBag(&g_hvDmgRecord, hide);
}

void KillFeedRecordTick() {
	if (!g_optKillFeed && g_killFeedN && !SignalHudNeedsKillFeed()) KillFeedClear();
	const bool want = KillFeedHideVanillaWanted();
	if (!want) {
		if (g_kfCvarsPinned) {
			KillFeedUnpinCvar(&g_kfCvarDmg);
			KillFeedUnpinCvar(&g_kfCvarThreats);
			KillFeedUnpinCvar(&g_kfCvarBots);
			g_kfCvarsPinned = false;
		}
		if (g_hvDmgRecord.n > 0) {
			if (!HudVguiApplyContextOk()) return;
			KillFeedRecordApply(false);
			if (g_hvPanelFaulted) return;
			HudVguiBagClear(&g_hvDmgRecord);
		}
		g_killFeedRecordGaveUp = false;
		g_killFeedRecordTries = 0;
		g_killFeedRecordSearchAt = 0;
		return;
	}
	if (!g_kfCvarsPinned)
		g_kfCvarsPinned = true;
	KillFeedPinCvar(&g_kfCvarDmg, "hud_dmgrecord_persisttime_deaths", 0.f);
	KillFeedPinCvar(&g_kfCvarThreats, "hud_deathnotice_threats", 0.f);
	KillFeedPinCvar(&g_kfCvarBots, "hud_deathnotice_bots", 0.f);
	if (IdleSwapHudQuietActive() || g_hudPostMissionQuiet)
		return;
	if (!HudVguiApplyContextOk())
		return;
	if (g_hvDmgRecord.n <= 0 && !g_killFeedRecordGaveUp) {
		const DWORD now = GetTickCount();
		if (!g_killFeedRecordSearchAt || (LONG)(now - g_killFeedRecordSearchAt) >= 2000) {
			g_killFeedRecordSearchAt = now;
			++g_killFeedRecordTries;
			KillFeedRecordSearchOnce();
			if (g_hvDmgRecord.n <= 0 && g_killFeedRecordTries >= 3)
				g_killFeedRecordGaveUp = true;
		}
	}
	if (g_hvDmgRecord.n > 0)
		KillFeedRecordApply(true);
}

void KillFeedCopyUtf8(wchar_t* dst, int cap, const char* utf8) {
	if (!dst || cap <= 1) return;
	dst[0] = 0;
	if (!utf8 || !utf8[0]) return;
	MultiByteToWideChar(CP_UTF8, 0, utf8, -1, dst, cap);
	dst[cap - 1] = 0;
}

static void KillFeedCopyPlayer(wchar_t* dst, int cap, int uid, const char* fallback) {
	dst[0] = 0;
	if (uid > 0) {
		const int ent = EngPlayerForUserID(uid);
		PlayerInfo pi{};
		if (ent > 0 && EngPlayerInfo(ent, &pi) && pi.name[0]) {
			KillFeedCopyUtf8(dst, cap, pi.name);
			if (dst[0]) return;
		}
	}
	KillFeedCopyUtf8(dst, cap, fallback);
}




static int KillFeedWepFromName(const char* w, int dmg) {
	if (dmg & 32) return kKfFall;
	if (dmg & 8) return kKfFire;
	if (dmg & 64) return kKfBlast;
	if (!w || !w[0]) return kKfUnknown;
	if (!_strnicmp(w, "world", 5) || !_strnicmp(w, "trigger_hurt", 12)) return kKfWorld;
	if (!_stricmp(w, "inferno") || !_stricmp(w, "entityflame")) return kKfFire;
	if (!_stricmp(w, "pipe_bomb") || !_stricmp(w, "env_explosion")
		|| !_stricmp(w, "grenade_launcher") || !_stricmp(w, "grenade_launcher_projectile"))
		return (!_stricmp(w, "grenade_launcher") || !_stricmp(w, "grenade_launcher_projectile"))
			? kKfGl : kKfBlast;
	if (!_stricmp(w, "player") || !_stricmp(w, "boomer")) return kKfShove;
	if (!_stricmp(w, "insect_swarm")) return kKfSi;
	if (!_stricmp(w, "tank_claw") || !_stricmp(w, "hunter_claw") || !_stricmp(w, "smoker_claw")
		|| !_stricmp(w, "boomer_claw") || !_stricmp(w, "jockey_claw") || !_stricmp(w, "charger_claw")
		|| !_stricmp(w, "spitter_claw"))
		return kKfSi;
	if (!_stricmp(w, "witch")) return kKfWitchAtk;
	if (!_stricmp(w, "infected")) return kKfCi;
	if (!_stricmp(w, "chainsaw")) return kKfSaw;
	if (!_stricmp(w, "melee") || strstr(w, "bat") || strstr(w, "axe") || strstr(w, "katana")
		|| strstr(w, "machete") || strstr(w, "crowbar") || strstr(w, "guitar")
		|| strstr(w, "pan") || strstr(w, "knife") || strstr(w, "tonfa")
		|| strstr(w, "golf") || strstr(w, "pitchfork") || strstr(w, "shovel"))
		return kKfMelee;
	if (!_stricmp(w, "pistol") || !_stricmp(w, "pistol_magnum") || !_stricmp(w, "dual_pistols"))
		return kKfPistol;
	if (!_strnicmp(w, "smg", 3)) return kKfSmg;
	if (!_stricmp(w, "rifle_m60") || !_stricmp(w, "m60")) return kKfM60;
	if (!_strnicmp(w, "sniper", 6) || !_stricmp(w, "hunting_rifle")) return kKfSniper;
	if (!_stricmp(w, "autoshotgun") || !_stricmp(w, "shotgun_spas")) return kKfShotAuto;
	if (strstr(w, "shotgun") || !_stricmp(w, "pumpshotgun") || !_stricmp(w, "shotgun_chrome"))
		return kKfShotPump;
	if (!_strnicmp(w, "rifle", 5)) return kKfRifle;
	if (!_strnicmp(w, "prop_minigun", 12)) return kKfM60;
	return kKfUnknown;
}

static int KillFeedTeamOfUid(int uid) {
	if (uid <= 0 || g_offTeam < 0 || g_offTeam > 0x4000) return 0;
	const int ent = EngPlayerForUserID(uid);
	if (ent <= 0) return 0;
	void* e = EntGet(ent);
	if (!EntReadable(e)) return 0;
	return *(int*)((uint8_t*)e + g_offTeam);
}

static int KillFeedSlotOfUid(int uid) {
	if (uid <= 0) return 0;
	const int ent = EngPlayerForUserID(uid);
	return (ent >= 1 && ent <= 64) ? ent : 0;
}

static int KillFeedVicTeamFromKind(int vicKind, int vicUid) {
	if (vicKind >= kKfVicHunter && vicKind <= kKfVicWitch) return 3;
	return KillFeedTeamOfUid(vicUid);
}

static bool KillFeedSurvivorKill(const KillFeedRow& row) {
	return !row.envOnly && row.atkUid > 0 && row.atkUid != row.vicUid
		&& row.atkTeam == 2 && row.vicTeam == 3;
}

static bool KillFeedGoldWeapon(const KillFeedRow& row) {
	// The kill event classifies handheld melee separately from chainsaws and shoves.
	return row.wep == kKfMelee;
}

static bool KillFeedIsHunterHeadRow(const KillFeedRow& row) {
	return KillFeedSurvivorKill(row) && row.hs && row.vicKind == kKfVicHunter;
}
static bool KillFeedIsJockeyHeadRow(const KillFeedRow& row) {
	return KillFeedSurvivorKill(row) && row.hs && row.vicKind == kKfVicJockey;
}

static int KillFeedStreakAmount(const KillFeedStreak& s, DWORD now) {
	if (s.count < 5) return 0;
	const DWORD age = now - s.lastKill;
	if (s.stopped || age > 12000) {
		const DWORD endAge = s.stopped ? (now - s.stoppedAt) : (age - 12000);
		return endAge >= 300 ? 0 : (int)((300 - endAge) * 255 / 300);
	}
	const DWORD enter = now - s.comicBorn;
	return enter >= 120 ? 255 : 64 + (int)(enter * 191 / 120);
}

static void KillFeedCreditStreak(KillFeedRow& row) {
	if (!KillFeedStyleCs2()) return;
	if (row.vicUid > 0) {
		const int vSlot = KillFeedSlotOfUid(row.vicUid);
		if (vSlot >= 1 && vSlot <= 64) {
			KillFeedStreak& victim = g_kfStreaks[vSlot];
			if (victim.uid == row.vicUid && !victim.stopped) {
				victim.stopped = true;
				victim.stoppedAt = row.born;
			}
		}
	}
	if (!KillFeedSurvivorKill(row) || row.atkSlot < 1 || row.atkSlot > 64) return;
	KillFeedStreak& s = g_kfStreaks[row.atkSlot];
	if (s.uid != row.atkUid || !s.count || s.stopped || row.born - s.lastKill > 12000) {
		s = {};
		s.uid = row.atkUid;
		++g_kfNextStreakId;
		if (!g_kfNextStreakId) ++g_kfNextStreakId;
		s.id = g_kfNextStreakId;
	}
	s.lastKill = row.born;
	if (s.count < 999) ++s.count;
	if (s.count == 5) s.comicBorn = row.born;
	row.streakId = s.id;
	row.streakOrdinal = s.count;
}

static void KillFeedApplyGoldPending(KillFeedRow& row) {
	if (!KillFeedStyleCs2() || !KillFeedSurvivorKill(row)) return;
	for (auto& c : g_kfCharges) {
		if (row.vicKind == kKfVicCharger && c.victimUid > 0 && c.victimUid == row.vicUid && c.attackerUid == row.atkUid
			&& row.born - c.born < 1500u) {
			if (KillFeedGoldWeapon(row)) {
				row.chargeBreak = true;
				row.chargeBorn = row.born;
			}
			c = {};
			break;
		}
	}
	for (auto& c : g_kfHunterHeads) {
		if (c.victimUid > 0 && c.victimUid == row.vicUid) {
			if (KillFeedGoldWeapon(row) && KillFeedIsHunterHeadRow(row) && c.attackerUid == row.atkUid
				&& row.born - c.born <= 100u) {
				row.hunterAirshot = true;
				row.chargeBorn = row.born;
			}
			c = {};
		}
	}
	for (auto& c : g_kfJockeyHeads) {
		if (c.victimUid > 0 && c.victimUid == row.vicUid) {
			if (KillFeedGoldWeapon(row) && KillFeedIsJockeyHeadRow(row) && c.attackerUid == row.atkUid
				&& row.born - c.born <= 100u) {
				row.jockeyAirshot = true;
				row.chargeBorn = row.born;
			}
			c = {};
		}
	}
}

static void KillFeedPush(KillFeedRow row) {
	row.born = SkeetoAnimationMs();
	row.seq = ++g_killFeedSeq;
	if (!row.seq) row.seq = ++g_killFeedSeq;
	row.y = -36.f * (float)(g_killFeedN + 1);
	if (g_optKillFeed) {
		KillFeedApplyGoldPending(row);
		KillFeedCreditStreak(row);
	}
	if (g_killFeedN < kKillFeedMax)
		++g_killFeedN;
	for (int i = g_killFeedN - 1; i > 0; --i)
		g_killFeed[i] = g_killFeed[i - 1];
	g_killFeed[0] = row;
}

static void KillFeedResolveMeleeKey(char* key, int keyN, int atkUid);

static bool KillFeedWitchRecent(int ent) {
	const DWORD now = GetTickCount();
	if (ent > 0 && g_killFeedLastWitch == ent && (LONG)(now - g_killFeedLastWitchAt) < 400)
		return true;
	if (ent > 0) {
		g_killFeedLastWitch = ent;
		g_killFeedLastWitchAt = now;
	}
	return false;
}

void KillFeedOnPlayerDeath(void* ev) {
	if (!ev || (!g_optKillFeed && !SignalHudNeedsKillFeed())) return;
	const char* vn = EvStr(ev, "victimname");
	if (vn && !_stricmp(vn, "Infected")) return;
	const int dmg = EvInt(ev, "type", 0);
	const char* wpn = EvStr(ev, "weapon");
	const int vicUid = EvInt(ev, "userid", 0);
	const int atkUid = EvInt(ev, "attacker", 0);
	const int entId = EvInt(ev, "entityid", 0);
	int vicKind = KillFeedVicKind(vn);
	if (vicKind == kKfVicPlayer && entId > 0) {
		const char* cn = EntNetClassName(entId);
		if (cn && (strstr(cn, "Witch") || strstr(cn, "witch")))
			vicKind = kKfVicWitch;
	}
	if (vicKind == kKfVicPlayer && vicUid <= 0 && vicKind != kKfVicWitch)
		return;
	if (vicKind == kKfVicWitch && KillFeedWitchRecent(entId))
		return;
	KillFeedRow row{};
	row.vicKind = vicKind;
	row.atkUid = atkUid;
	row.vicUid = vicUid;
	row.atkTeam = KillFeedTeamOfUid(atkUid);
	row.vicTeam = KillFeedVicTeamFromKind(vicKind, vicUid);
	row.atkSlot = KillFeedSlotOfUid(atkUid);
	row.wep = KillFeedWepFromName(wpn, dmg);
	if (wpn && wpn[0]) {
		char norm[32]{};
		kfcs2::NormalizeWeapon(norm, (int)sizeof(norm), wpn);
		strncpy(row.wepKey, norm[0] ? norm : wpn, sizeof(row.wepKey) - 1);
		row.wepKey[sizeof(row.wepKey) - 1] = 0;
	}
	if (row.wep == kKfMelee)
		KillFeedResolveMeleeKey(row.wepKey, (int)sizeof(row.wepKey), atkUid);
	if (row.wep == kKfFire || ((dmg & 8) != 0 && !kfcs2::FindIcon(row.wepKey)))
		strncpy(row.wepKey, "fire", sizeof(row.wepKey) - 1);
	row.hs = EvBool(ev, "headshot", false) || EvInt(ev, "hitgroup", 0) == 1;
	row.melee = (row.wep == kKfMelee || row.wep == kKfSaw);
	row.fire = (row.wep == kKfFire) || ((dmg & 8) != 0);
	row.blast = (row.wep == kKfBlast) || ((dmg & 64) != 0);
	row.localAtk = (atkUid > 0 && atkUid == g_localUserId);
	row.localVic = (vicUid > 0 && vicUid == g_localUserId && vicKind == kKfVicPlayer);
	KillFeedCopyPlayer(row.atk, 20, atkUid, EvStr(ev, "attackername"));
	if (vicKind == kKfVicPlayer)
		KillFeedCopyPlayer(row.vic, 20, vicUid, vn);
	else
		wcsncpy(row.vic, KillFeedVicLabel(vicKind, L""), 19);
	row.envOnly = (row.atk[0] == 0)
		|| row.wep == kKfWorld || row.wep == kKfFall
		|| (atkUid > 0 && atkUid == vicUid && vicUid > 0);
	if (row.envOnly && vicKind >= kKfVicHunter && vicKind <= kKfVicTank) {
		const wchar_t* director = UiHudLanguage(g_killFeedSiLang) == 0 ? L"Director" : L"导演";
		wcsncpy_s(row.atk, _countof(row.atk), director, _TRUNCATE);
		// Keep the Director attribution visible on the attacker side of the row.
		row.envOnly = false;
	}
	if (row.envOnly) row.atk[0] = 0;
	// CS2 gold rows: reuse verified Skeeto skeet / charge windows (not L4N's sampler).
	if (g_optKillFeed && KillFeedStyleCs2() && KillFeedGoldWeapon(row) && KillFeedSurvivorKill(row)) {
		const int ve = EngPlayerForUserID(vicUid);
		if (vicKind == kKfVicHunter || vicKind == kKfVicJockey) {
			if (VictimWasAirborne(ve, vicKind == kKfVicJockey, row.localAtk)) {
				if (vicKind == kKfVicHunter) row.hunterAirshot = true;
				else row.jockeyAirshot = true;
				row.chargeBorn = SkeetoAnimationMs();
			}
		} else if (vicKind == kKfVicCharger && WorldNoticeChargeWindow(ve)) {
			row.chargeBreak = true;
			row.chargeBorn = SkeetoAnimationMs();
		}
	}
	if (g_killFeedLogLeft > 0) {
		--g_killFeedLogLeft;
		Log("killfeed: wep=%d hs=%d vic=%d local=%d gold=%d%d%d",
			row.wep, row.hs ? 1 : 0, vicKind, row.localAtk ? 1 : 0,
			row.chargeBreak ? 1 : 0, row.hunterAirshot ? 1 : 0, row.jockeyAirshot ? 1 : 0);
	}
	KillFeedPush(row);
}

void KillFeedMarkChargeBreak(int victimUid, int attackerUid) {
	if (!g_optKillFeed || !KillFeedStyleCs2() || victimUid <= 0 || attackerUid <= 0) return;
	const DWORD now = SkeetoAnimationMs();
	for (int i = 0; i < g_killFeedN; ++i) {
		KillFeedRow& row = g_killFeed[i];
		if (row.vicKind == kKfVicCharger && KillFeedSurvivorKill(row)
			&& row.vicUid == victimUid && row.atkUid == attackerUid && now - row.born < 1500u) {
			if (KillFeedGoldWeapon(row) && !row.chargeBreak) { row.chargeBreak = true; row.chargeBorn = now; }
			return;
		}
	}
	for (const auto& c : g_kfCharges)
		if (c.victimUid == victimUid && c.attackerUid == attackerUid && now - c.born < 1500u) return;
	g_kfCharges[g_kfNextCharge] = {victimUid, attackerUid, now};
	g_kfNextCharge = (g_kfNextCharge + 1) % 8;
}

void KillFeedMarkHunterHead(int victimUid, int attackerUid) {
	if (!g_optKillFeed || !KillFeedStyleCs2() || victimUid <= 0 || attackerUid <= 0) return;
	const DWORD now = SkeetoAnimationMs();
	for (int i = 0; i < g_killFeedN; ++i) {
		KillFeedRow& row = g_killFeed[i];
		if (KillFeedIsHunterHeadRow(row) && row.vicUid == victimUid && row.atkUid == attackerUid
			&& now - row.born <= 100u) {
			if (KillFeedGoldWeapon(row) && !row.hunterAirshot) { row.hunterAirshot = true; row.chargeBorn = now; }
			return;
		}
	}
	for (const auto& c : g_kfHunterHeads)
		if (c.victimUid == victimUid && c.attackerUid == attackerUid && now - c.born <= 100u) return;
	g_kfHunterHeads[g_kfNextHunter] = {victimUid, attackerUid, now};
	g_kfNextHunter = (g_kfNextHunter + 1) % 8;
}

void KillFeedMarkJockeyHead(int victimUid, int attackerUid) {
	if (!g_optKillFeed || !KillFeedStyleCs2() || victimUid <= 0 || attackerUid <= 0) return;
	const DWORD now = SkeetoAnimationMs();
	for (int i = 0; i < g_killFeedN; ++i) {
		KillFeedRow& row = g_killFeed[i];
		if (KillFeedIsJockeyHeadRow(row) && row.vicUid == victimUid && row.atkUid == attackerUid
			&& now - row.born <= 100u) {
			if (KillFeedGoldWeapon(row) && !row.jockeyAirshot) { row.jockeyAirshot = true; row.chargeBorn = now; }
			return;
		}
	}
	for (const auto& c : g_kfJockeyHeads)
		if (c.victimUid == victimUid && c.attackerUid == attackerUid && now - c.born <= 100u) return;
	g_kfJockeyHeads[g_kfNextJockey] = {victimUid, attackerUid, now};
	g_kfNextJockey = (g_kfNextJockey + 1) % 8;
}

void KillFeedOnGoldEvent(void* ev, const char* name) {
	if (!ev || !name || !g_optKillFeed || !KillFeedStyleCs2()) return;
	if (!strcmp(name, "charger_killed")) {
		if (!EvBool(ev, "charging", false) && !EvInt(ev, "charging", 0)) return;
		KillFeedMarkChargeBreak(EvInt(ev, "userid", 0), EvInt(ev, "attacker", 0));
		return;
	}
	if (!strcmp(name, "hunter_headshot")) {
		if (EvBool(ev, "islunging", false))
			KillFeedMarkHunterHead(EvInt(ev, "hunteruserid", 0), EvInt(ev, "userid", 0));
		return;
	}
	if (!strcmp(name, "jockey_headshot")) {
		const int uid = EvInt(ev, "jockeyuserid", 0);
		if (EvBool(ev, "islunging", false) && uid > 0 && WorldNoticeJockeyHighEnough(EngPlayerForUserID(uid), uid))
			KillFeedMarkJockeyHead(uid, EvInt(ev, "userid", 0));
		return;
	}
}

void KillFeedOnWitchKilled(void* ev) {
	if (!ev || (!g_optKillFeed && !SignalHudNeedsKillFeed())) return;
	const int witch = EvInt(ev, "witchid", 0);
	const int eid = witch > 0 ? witch : EvInt(ev, "entityid", 0);
	if (KillFeedWitchRecent(eid)) return;
	KillFeedRow row{};
	row.vicKind = kKfVicWitch;
	row.vicTeam = 3;
	wcsncpy(row.vic, KillFeedVicLabel(kKfVicWitch, L""), 19);
	const int atkUid = EvInt(ev, "userid", 0);
	row.atkUid = atkUid;
	row.atkTeam = KillFeedTeamOfUid(atkUid);
	row.atkSlot = KillFeedSlotOfUid(atkUid);
	KillFeedCopyPlayer(row.atk, 20, atkUid, nullptr);
	row.localAtk = (atkUid > 0 && atkUid == g_localUserId);
	const char* wpn = EvStr(ev, "weapon");
	row.wep = KillFeedWepFromName(wpn, 0);
	if (wpn && wpn[0]) {
		char norm[32]{};
		kfcs2::NormalizeWeapon(norm, (int)sizeof(norm), wpn);
		strncpy(row.wepKey, norm[0] ? norm : wpn, sizeof(row.wepKey) - 1);
		row.wepKey[sizeof(row.wepKey) - 1] = 0;
	}
	if (row.wep == kKfUnknown) row.witchWeaponUid = atkUid;
	if (row.wep == kKfMelee)
		KillFeedResolveMeleeKey(row.wepKey, (int)sizeof(row.wepKey), atkUid);
	row.hs = EvBool(ev, "oneshot", false);
	row.melee = (row.wep == kKfMelee || row.wep == kKfSaw);
	KillFeedPush(row);
}

static float KillFeedEaseOut(float t) {
	if (t <= 0.f) return 0.f;
	if (t >= 1.f) return 1.f;
	const float u = 1.f - t;
	return 1.f - u * u * u;
}


static void KillFeedPrismTone(float t, int er, int eg, int eb, int mix, int* r, int* g, int* b) {
	if (t < 0.f) t = 0.f;
	if (t > 1.f) t = 1.f;
	int cr, cg, cb;
	if (t < 0.5f) {
		const float u = t * 2.f;
		cr = (int)(97 + (155 - 97) * u);
		cg = (int)(243 + (117 - 243) * u);
		cb = 255;
	} else {
		const float u = (t - 0.5f) * 2.f;
		cr = (int)(155 + (255 - 155) * u);
		cg = (int)(117 + (98 - 117) * u);
		cb = (int)(255 + (206 - 255) * u);
	}
	if (mix < 220) {
		cr = (cr * mix + er * (220 - mix)) / 220;
		cg = (cg * mix + eg * (220 - mix)) / 220;
		cb = (cb * mix + eb * (220 - mix)) / 220;
	}
	*r = cr;
	*g = cg;
	*b = cb;
}

static void KillFeedDrawPrismFrame(int x, int y, int w, int h, int a, int er, int eg, int eb) {
	if (w < 8 || h < 6 || a <= 8) return;
	const int th = 2;
	const int nH = w > 16 ? 16 : (w > 4 ? w / 2 : 2);
	const int nV = h > 10 ? 10 : (h > 4 ? h / 2 : 2);
	const float plen = (float)(2 * (w + h));
	auto seg = [&](int x0, int y0, int x1, int y1, float t) {
		if (x1 <= x0 || y1 <= y0) return;
		int r, g, b;
		KillFeedPrismTone(t, er, eg, eb, a, &r, &g, &b);
		SurfColor(r, g, b, a);
		SurfFill(x0, y0, x1, y1);
	};
	for (int i = 0; i < nH; ++i) {
		const int x0 = x + w * i / nH;
		const int x1 = x + w * (i + 1) / nH;
		seg(x0, y, x1, y + th, (float)(w * i / nH) / plen);
		const int bx0 = x + w - w * (i + 1) / nH;
		const int bx1 = x + w - w * i / nH;
		seg(bx0, y + h - th, bx1, y + h, (float)(w + h + w * i / nH) / plen);
	}
	for (int i = 0; i < nV; ++i) {
		const int y0 = y + h * i / nV;
		const int y1 = y + h * (i + 1) / nV;
		seg(x + w - th, y0, x + w, y1, (float)(w + h * i / nV) / plen);
		const int ly0 = y + h - h * (i + 1) / nV;
		const int ly1 = y + h - h * i / nV;
		seg(x, ly0, x + th, ly1, (float)(w + h + w + h * i / nV) / plen);
	}
}

int KillFeedBindVictimPortrait(int kind) {
	// Kill-feed victim kinds and engine zombie class IDs use different orders.
	switch (kind) {
	case kKfVicSmoker: return HudBindInfectedPortrait(1);
	case kKfVicBoomer: return HudBindInfectedPortrait(2);
	case kKfVicHunter: return HudBindInfectedPortrait(3);
	case kKfVicSpitter: return HudBindInfectedPortrait(4);
	case kKfVicJockey: return HudBindInfectedPortrait(5);
	case kKfVicCharger: return HudBindInfectedPortrait(6);
	case kKfVicTank: return HudBindInfectedPortrait(8);
	default: return -1;
	}
}

static int KillFeedRowContentW(const KillFeedRow& r, unsigned long font, int padL, int padR,
	int glyphW, int hsW, int hsGap, int sc, int portraitW, int& portraitTex) {
	int tw = padL + padR + glyphW + HudScalePx(10, sc);
	if (!r.envOnly && r.atk[0])
		tw += SurfTextWFont(font, r.atk) + HudScalePx(8, sc);
	if (r.hs) tw += hsW + hsGap;
	const wchar_t* vic = KillFeedVicLabel(r.vicKind, r.vic);
	if (vic && vic[0]) tw += SurfTextWFont(font, vic);
	const int lo = HudScalePx(96, sc);
	const int hi = HudScalePx(420, sc);
	portraitTex = tw + portraitW <= hi ? KillFeedBindVictimPortrait(r.vicKind) : -1;
	if (portraitTex >= 0) tw += portraitW;
	if (tw < lo) tw = lo;
	if (tw > hi) tw = hi;
	return tw;
}

static void KillFeedFillDisc(int cx, int cy, int r, int red, int gr, int bl, int a) {
	if (r < 1 || a <= 0) return;
	for (int dy = -r; dy <= r; ++dy) {
		int span = r;
		const int aa = r * r - dy * dy;
		while (span > 0 && span * span > aa) --span;
		if (span <= 0) continue;
		SurfColor(red, gr, bl, a);
		SurfFill(cx - span, cy + dy, cx + span + 1, cy + dy + 1);
	}
}

static void KillFeedDrawWepClear(int x, int cy, int wep, int a, int sc) {
	auto bar = [&](int x0, int y0, int x1, int y1, int r, int g, int b) {
		if (x1 <= x0 || y1 <= y0) return;
		SurfColor(r, g, b, a);
		SurfFill(x0, y0, x1, y1);
	};
	auto U = [&](int n) {
		const int v = HudScalePx(n, sc);
		return v < 1 ? 1 : v;
	};
	const int wr = 232, wg = 236, wb = 244;
	const int sr = 214, sg = 222, sb = 232;
	const int rr = 198, rg = 220, rb = 248;
	const int tr = 230, tg = 210, tb = 176;
	const int nr = 176, ng = 210, nb = 255;
	switch (wep) {
	case kKfPistol:
		// short slide + hanging grip
		bar(x + U(10), cy - U(3), x + U(26), cy + U(1), wr, wg, wb);
		bar(x + U(26), cy - U(2), x + U(30), cy + U(1), wr, wg, wb);
		bar(x + U(12), cy + U(1), x + U(18), cy + U(7), wr, wg, wb);
		bar(x + U(11), cy + U(6), x + U(17), cy + U(8), wr, wg, wb);
		break;
	case kKfSmg:
		// short body + long vertical magazine (primary distinguisher)
		bar(x + U(2), cy - U(2), x + U(8), cy + U(2), sr, sg, sb);           // stock stub
		bar(x + U(7), cy - U(3), x + U(22), cy + U(2), sr, sg, sb);           // receiver
		bar(x + U(22), cy - U(2), x + U(30), cy + U(1), sr, sg, sb);          // short barrel
		bar(x + U(18), cy - U(5), x + U(21), cy - U(3), sr, sg, sb);          // front sight
		bar(x + U(12), cy + U(2), x + U(18), cy + U(11), sr, sg, sb);         // long mag
		break;
	case kKfRifle:
		// long receiver + curved mag steps + stock + medium barrel
		bar(x + U(0), cy - U(2), x + U(8), cy + U(3), rr, rg, rb);            // stock
		bar(x + U(2), cy - U(4), x + U(7), cy - U(2), rr, rg, rb);            // stock comb
		bar(x + U(8), cy - U(3), x + U(22), cy + U(2), rr, rg, rb);           // receiver
		bar(x + U(14), cy - U(6), x + U(21), cy - U(3), rr, rg, rb);          // carry handle / sight
		bar(x + U(22), cy - U(2), x + U(36), cy + U(1), rr, rg, rb);          // barrel
		bar(x + U(13), cy + U(2), x + U(18), cy + U(5), rr, rg, rb);          // mag step 1
		bar(x + U(14), cy + U(5), x + U(18), cy + U(8), rr, rg, rb);          // mag step 2 (curve)
		bar(x + U(15), cy + U(8), x + U(18), cy + U(10), rr, rg, rb);         // mag tip
		break;
	case kKfShot:
	case kKfShotPump: {
		// pump (870 / chrome): long thin barrel over a shorter parallel tube magazine, fat grooved
		// wood forend riding on the tube, short receiver + trigger guard, straight wood stock whose
		// lower edge drops toward the butt (no separate pistol grip).
		const int wdr = 222, wdg = 176, wdb = 120;   // wood
		const int mtr = 228, mtg = 226, mtb = 220;   // steel
		const int dkr = 128, dkg = 96, dkb = 64;     // groove / port shade
		bar(x + U(0), cy - U(3), x + U(3), cy + U(5), wdr, wdg, wdb);         // butt
		bar(x + U(3), cy - U(3), x + U(6), cy + U(4), wdr, wdg, wdb);         // stock (lower edge slopes)
		bar(x + U(6), cy - U(3), x + U(9), cy + U(3), wdr, wdg, wdb);
		bar(x + U(9), cy - U(3), x + U(12), cy + U(2), wdr, wdg, wdb);        // wrist
		bar(x + U(12), cy - U(4), x + U(19), cy + U(2), mtr, mtg, mtb);       // short receiver
		bar(x + U(14), cy - U(3), x + U(17), cy - U(2), dkr, dkg, dkb);       // ejection port
		bar(x + U(13), cy + U(2), x + U(14), cy + U(5), mtr, mtg, mtb);       // trigger guard
		bar(x + U(13), cy + U(4), x + U(17), cy + U(5), mtr, mtg, mtb);
		bar(x + U(16), cy + U(2), x + U(17), cy + U(5), mtr, mtg, mtb);
		bar(x + U(19), cy - U(4), x + U(38), cy - U(2), mtr, mtg, mtb);       // long thin barrel
		bar(x + U(36), cy - U(5), x + U(37), cy - U(4), mtr, mtg, mtb);       // front bead
		bar(x + U(19), cy - U(1), x + U(33), cy + U(1), mtr, mtg, mtb);       // tube mag (shorter, parallel)
		bar(x + U(21), cy - U(2), x + U(30), cy + U(3), wdr, wdg, wdb);       // fat pump forend on the tube
		bar(x + U(23), cy - U(1), x + U(24), cy + U(2), dkr, dkg, dkb);       // forend grooves
		bar(x + U(25), cy - U(1), x + U(26), cy + U(2), dkr, dkg, dkb);
		bar(x + U(27), cy - U(1), x + U(28), cy + U(2), dkr, dkg, dkb);
		break;
	}
	case kKfShotAuto: {
		// semi-auto (M1014 / SPAS): same barrel-over-tube pair, but pistol grip + telescoping stock
		// and a fixed forend flush with the receiver (no exposed tube behind it).
		const int pr = 212, pg = 210, pb = 202;      // polymer / parkerized
		const int dkr = 96, dkg = 96, dkb = 92;
		bar(x + U(0), cy - U(3), x + U(2), cy + U(4), pr, pg, pb);            // butt pad
		bar(x + U(2), cy - U(3), x + U(9), cy + U(1), pr, pg, pb);            // telescoping stock
		bar(x + U(9), cy - U(2), x + U(12), cy + U(0), pr, pg, pb);           // buffer tube
		bar(x + U(12), cy - U(4), x + U(20), cy + U(2), pr, pg, pb);          // receiver
		bar(x + U(15), cy - U(3), x + U(18), cy - U(2), dkr, dkg, dkb);       // ejection port
		bar(x + U(17), cy - U(5), x + U(19), cy - U(4), pr, pg, pb);          // ghost-ring rear sight
		bar(x + U(13), cy + U(2), x + U(16), cy + U(5), pr, pg, pb);          // pistol grip
		bar(x + U(12), cy + U(5), x + U(15), cy + U(8), pr, pg, pb);          // grip heel (raked back)
		bar(x + U(16), cy + U(3), x + U(20), cy + U(4), pr, pg, pb);          // trigger guard
		bar(x + U(19), cy + U(2), x + U(20), cy + U(4), pr, pg, pb);
		bar(x + U(20), cy - U(4), x + U(38), cy - U(2), pr, pg, pb);          // barrel
		bar(x + U(36), cy - U(5), x + U(37), cy - U(4), pr, pg, pb);          // front sight
		bar(x + U(20), cy - U(1), x + U(34), cy + U(1), pr, pg, pb);          // tube mag
		bar(x + U(20), cy - U(2), x + U(27), cy + U(2), pr, pg, pb);          // fixed forend
		break;
	}
	case kKfSniper:
		// very long barrel + long scope tube on top
		bar(x + U(0), cy - U(1), x + U(9), cy + U(3), nr, ng, nb);            // stock
		bar(x + U(9), cy - U(2), x + U(18), cy + U(2), nr, ng, nb);           // receiver
		bar(x + U(7), cy - U(6), x + U(24), cy - U(3), nr, ng, nb);           // LONG scope (4u back: over receiver)
		bar(x + U(8), cy - U(7), x + U(10), cy - U(6), nr, ng, nb);           // scope front ring
		bar(x + U(21), cy - U(7), x + U(23), cy - U(6), nr, ng, nb);          // scope rear ring
		bar(x + U(18), cy - U(1), x + U(38), cy + U(1), nr, ng, nb);          // very long barrel
		bar(x + U(36), cy - U(2), x + U(38), cy + U(2), nr, ng, nb);          // muzzle
		break;
	case kKfM60:
		bar(x + U(2), cy - U(3), x + U(22), cy + U(3), 168, 188, 210);
		bar(x + U(22), cy - U(2), x + U(36), cy + U(2), 168, 188, 210);
		bar(x + U(12), cy + U(3), x + U(20), cy + U(6), 168, 188, 210);
		bar(x + U(10), cy + U(6), x + U(13), cy + U(9), 168, 188, 210);
		bar(x + U(18), cy + U(6), x + U(21), cy + U(9), 168, 188, 210);
		break;
	case kKfGl:
		bar(x + U(4), cy - U(2), x + U(16), cy + U(4), 255, 196, 110);
		bar(x + U(16), cy - U(4), x + U(34), cy + U(4), 255, 196, 110);
		bar(x + U(32), cy - U(5), x + U(36), cy + U(5), 255, 196, 110);
		break;
	case kKfMelee: {
		// Every part is centred on the same axis (cy) with an even pixel thickness, and adjacent parts
		// share the same U() boundary, so pommel/grip/guard/blade/tip join end to end at any scale.
		auto T = [&](int n) { const int v = U(n); return v < 2 ? 2 : ((v + 1) & ~1); };
		auto part = [&](int u0, int u1, int t, int r, int g, int b) {
			bar(x + U(u0), cy - t / 2, x + U(u1), cy + t / 2, r, g, b);
		};
		part(1, 3, T(5), 255, 210, 240);     // pommel
		part(3, 10, T(3), 255, 210, 240);    // grip
		part(10, 12, T(9), 255, 121, 215);   // guard
		part(12, 29, T(5), 255, 230, 246);   // blade
		part(29, 32, T(3), 255, 230, 246);   // tip taper
		part(32, 34, T(1), 255, 230, 246);   // point
		break;
	}
	case kKfSaw:
		bar(x + U(1), cy - 1, x + U(12), cy + U(3), 210, 220, 230);
		KillFeedFillDisc(x + U(22), cy, U(7), 210, 220, 230, a);
		bar(x + U(22) - 1, cy - U(8), x + U(22) + 2, cy - U(6), 210, 220, 230);
		bar(x + U(22) - 1, cy + U(6), x + U(22) + 2, cy + U(8), 210, 220, 230);
		bar(x + U(14), cy - 1, x + U(16), cy + 2, 210, 220, 230);
		bar(x + U(28), cy - 1, x + U(30), cy + 2, 210, 220, 230);
		break;
	case kKfFire:
		bar(x + U(12), cy - U(1), x + U(22), cy + U(6), 255, 90, 40);
		bar(x + U(14), cy - U(5), x + U(20), cy + U(1), 255, 160, 50);
		bar(x + U(16), cy - U(8), x + U(19), cy - U(3), 255, 220, 90);
		break;
	case kKfBlast: {
		const int cx = x + U(18);
		bar(cx - U(2), cy - U(7), cx + U(2), cy + U(7), 255, 207, 105);
		bar(cx - U(7), cy - U(2), cx + U(7), cy + U(2), 255, 207, 105);
		bar(cx - U(5), cy - U(5), cx - U(2), cy - U(2), 255, 207, 105);
		bar(cx + U(2), cy - U(5), cx + U(5), cy - U(2), 255, 207, 105);
		bar(cx - U(5), cy + U(2), cx - U(2), cy + U(5), 255, 207, 105);
		bar(cx + U(2), cy + U(2), cx + U(5), cy + U(5), 255, 207, 105);
		break;
	}
	case kKfShove:
		bar(x + U(8), cy - U(5), x + U(12), cy + U(5), 255, 160, 210);
		bar(x + U(12), cy - U(3), x + U(16), cy - U(1), 255, 160, 210);
		bar(x + U(12), cy + U(1), x + U(16), cy + U(3), 255, 160, 210);
		bar(x + U(18), cy - U(5), x + U(22), cy + U(5), 255, 160, 210);
		bar(x + U(22), cy - U(3), x + U(26), cy - U(1), 255, 160, 210);
		bar(x + U(22), cy + U(1), x + U(26), cy + U(3), 255, 160, 210);
		break;
	case kKfFall:
		bar(x + U(16), cy - U(7), x + U(19), cy + U(3), 140, 148, 160);
		bar(x + U(11), cy + U(1), x + U(24), cy + U(3), 140, 148, 160);
		bar(x + U(13), cy + U(3), x + U(22), cy + U(5), 140, 148, 160);
		bar(x + U(15), cy + U(5), x + U(20), cy + U(7), 140, 148, 160);
		break;
	case kKfWitchAtk:
		bar(x + U(8), cy - U(5), x + U(26), cy - U(3), 255, 86, 108);
		bar(x + U(10), cy - 1, x + U(24), cy + U(1), 255, 86, 108);
		bar(x + U(12), cy + U(3), x + U(22), cy + U(5), 255, 86, 108);
		break;
	case kKfSi:
		bar(x + U(8), cy - U(6), x + U(11), cy + U(4), 180, 255, 140);
		bar(x + U(14), cy - U(7), x + U(17), cy + U(5), 180, 255, 140);
		bar(x + U(20), cy - U(5), x + U(23), cy + U(6), 180, 255, 140);
		break;
	default:
		bar(x + U(6), cy - 1, x + U(28), cy + U(2), 123, 130, 146);
		bar(x + U(4), cy - U(3), x + U(8), cy + U(4), 123, 130, 146);
		break;
	}
}

static void KillFeedFillMeleeStem(const char* key, char* out, int outN) {
	if (!out || outN < 2) return;
	out[0] = 0;
	if (!key || !key[0] || !_stricmp(key, "melee") || !_stricmp(key, "weapon_melee")) return;
	static const char* kStem[] = {
		"fireaxe", "baseball_bat", "frying_pan", "machete", "cricket_bat", "tonfa",
		"katana", "crowbar", "electric_guitar", "guitar", "knife", "golfclub",
		"pitchfork", "shovel"
	};
	for (int i = 0; i < (int)(sizeof(kStem) / sizeof(kStem[0])); ++i) {
		if (strstr(key, kStem[i])) {
			strncpy(out, kStem[i], outN - 1);
			out[outN - 1] = 0;
			return;
		}
	}
	strncpy(out, key, outN - 1);
	out[outN - 1] = 0;
}

// player_death often sends weapon="melee". Resolve stem from attacker's held melee model
// (same as TeamHud). Event-only; no Trace. Clears key to use generic icon_melee if unknown.
// Must work while local is OB/spectator — TeamHud inventory gather stays gated off.
static void KillFeedResolveMeleeKey(char* key, int keyN, int atkUid) {
	if (!key || keyN < 2) return;
	char stem[40]{};
	KillFeedFillMeleeStem(key, stem, (int)sizeof(stem));
	if (stem[0]) {
		strncpy(key, stem, keyN - 1);
		key[keyN - 1] = 0;
		return;
	}
	key[0] = 0;
	if (atkUid <= 0) return;
	const int ent = EngPlayerForUserID(atkUid);
	if (ent <= 0) return;
	void* e = EntGet(ent);
	if (!EntReadable(e)) return;
	auto tryIdx = [&](int idx) {
		if (idx <= 0 || idx >= 2048) return false;
		const char* cn = EntNetClassName(idx);
		if (!cn || (!strstr(cn, "Melee") && !strstr(cn, "melee"))) return false;
		char s[40]{};
		TeamHudFillMeleeStem(idx, s, (int)sizeof(s), true);
		if (!s[0]) return false;
		strncpy(key, s, keyN - 1);
		key[keyN - 1] = 0;
		return true;
	};
	if (g_offActiveWeapon >= 0 && g_offActiveWeapon <= 0x4000) {
		int* ph = (int*)((uint8_t*)e + g_offActiveWeapon);
		if (PtrCommitted(ph) && tryIdx(EntIndexFromHandle(*ph)))
			return;
	}
	if (g_offMyWeapons >= 0 && g_offMyWeapons <= 0x4000) {
		for (int i = 0; i < 16; ++i) {
			int* ph = (int*)((uint8_t*)e + g_offMyWeapons + i * 4);
			if (!PtrCommitted(ph)) break;
			if (tryIdx(EntIndexFromHandle(*ph)))
				return;
		}
	}
}

static const char* KillFeedPreviewWepKey(int wep) {
	switch (wep) {
	case kKfPistol: return "pistol";
	case kKfSmg: return "smg_silenced";
	case kKfRifle: return "rifle_ak47";
	case kKfShotPump: return "pumpshotgun";
	case kKfShotAuto: return "shotgun_spas";
	case kKfShot: return "pumpshotgun";
	case kKfSniper: return "sniper_awp";
	case kKfM60: return "rifle_m60";
	case kKfGl: return "grenade_launcher";
	case kKfMelee: return "melee"; // generic icon_melee — not katana
	case kKfSaw: return "chainsaw";
	default: return "";
	}
}

bool g_killFeedCs2ModIcons = false;

static bool KillFeedDrawGameWeaponInBox(int x, int y, int w, int h, const KillFeedRow& r, int alpha,
	bool allowTextFallback) {
	const char* key = r.wepKey[0] ? r.wepKey : KillFeedPreviewWepKey(r.wep);
	const int kind = TeamHudWepKindFromDeathWeapon(key);
	if (kind == TW_None || kind == TW_Carry) return false;
	// Same draw path as teammate primary (mats first → workshop icon_* overrides).
	char stem[40]{};
	if (kind == TW_Melee)
		KillFeedFillMeleeStem(key, stem, (int)sizeof(stem));
	TeamHudSetIconAlpha(alpha);
	// Match classic's selected game/MOD direction; if classic uses silhouettes,
	// use its default mirrored direction for CS2's game/MOD icons.
	TeamHudSetIconMirror(g_killFeedIconStyle != 1);
	const char* meleeStem = stem[0] ? stem : nullptr;
	bool drawn = true;
	if (allowTextFallback)
		TeamHudDrawWepIconLetterbox(x, y, w, h, kind, meleeStem);
	else
		drawn = TeamHudTryDrawWepIconLetterbox(x, y, w, h, kind, meleeStem);
	TeamHudSetIconMirror(false);
	TeamHudSetIconAlpha(255);
	return drawn;
}

static void KillFeedDrawWep(int x, int cy, const KillFeedRow& r, int a, int sc) {
	const int boxH = HudScalePx(26, sc);
	if (g_killFeedIconStyle >= 1
		&& KillFeedDrawGameWeaponInBox(x, cy - boxH / 2, HudScalePx(52, sc), boxH, r, a, true))
		return;
	KillFeedDrawWepClear(x, cy, r.wep, a, sc);
}

// Headshot fallback when the shared badge material cannot draw.
static void KillFeedDrawHs(int cx, int cy, int a, int sc) {
	if (a <= 0) return;
	const int half = HudScalePx(6, sc);
	const int thick = HudScalePx(2, sc);
	const int corner = HudScalePx(4, sc);
	const int barLen = HudScalePx(5, sc);
	const int barHalf = HudScalePx(1, sc);
	const int gap = HudScalePx(2, sc); // space between bar tip and square edge
	auto fill = [&](int x0, int y0, int x1, int y1) {
		if (x1 <= x0 || y1 <= y0) return;
		SurfColor(232, 48, 48, a);
		SurfFill(x0, y0, x1, y1);
	};
	const int L = cx - half, R = cx + half, T = cy - half, B = cy + half;
	// Corner L brackets (gaps mid-side).
	fill(L, T, L + corner, T + thick);
	fill(L, T, L + thick, T + corner);
	fill(R - corner, T, R + 1, T + thick);
	fill(R - thick + 1, T, R + 1, T + corner);
	fill(L, B - thick + 1, L + corner, B + 1);
	fill(L, B - corner + 1, L + thick, B + 1);
	fill(R - corner, B - thick + 1, R + 1, B + 1);
	fill(R - thick + 1, B - corner + 1, R + 1, B + 1);
	// Outward bars from each side center.
	fill(cx - barHalf, T - gap - barLen, cx + barHalf + 1, T - gap);
	fill(cx - barHalf, B + gap + 1, cx + barHalf + 1, B + gap + 1 + barLen);
	fill(L - gap - barLen, cy - barHalf, L - gap, cy + barHalf + 1);
	fill(R + gap + 1, cy - barHalf, R + gap + 1 + barLen, cy + barHalf + 1);
}

// witch_killed lacks a weapon field. Read only its recorded attacker on Paint,
// once, within 250 ms; a late or unreadable observation stays unknown.
static void KillFeedResolveWitchWeapon(KillFeedRow& row) {
	const int uid=row.witchWeaponUid;
	row.witchWeaponUid=0;
	if(uid<=0 || SkeetoAnimationMs()-row.born>250u) return;
	const int ent=EngPlayerForUserID(uid);
	if(ent<=0 || ent>64 || g_offActiveWeapon<0 || g_offActiveWeapon>0x4000) return;
	void* pawn=EntGet(ent);
	if(!EntReadable(pawn)) return;
	const int* handle=(const int*)((uint8_t*)pawn+g_offActiveWeapon);
	if(!PtrCommitted(handle)) return;
	const int weapon=EntIndexFromHandle(*handle);
	if(weapon<=0 || weapon>=2048) return;
	const int kind=TeamHudWepKind(EntNetClassName(weapon));
	const char* key="";
	switch(kind) {
	case TW_Pistol:key="pistol";break; case TW_Magnum:key="pistol_magnum";break;
	case TW_Melee:key="melee";break;case TW_Saw:key="chainsaw";break;
	case TW_Smg:key="smg";break;case TW_SmgS:key="smg_silenced";break;case TW_Mp5:key="smg_mp5";break;
	case TW_Pump:key="pumpshotgun";break;case TW_Chrome:key="shotgun_chrome";break;
	case TW_Auto:key="autoshotgun";break;case TW_Spas:key="shotgun_spas";break;
	case TW_M16:key="rifle";break;case TW_Ak:key="rifle_ak47";break;case TW_Scar:key="rifle_desert";break;
	case TW_Sg:key="rifle_sg552";break;case TW_M60:key="rifle_m60";break;
	case TW_Hunt:key="hunting_rifle";break;case TW_Mil:key="sniper_military";break;
	case TW_Scout:key="sniper_scout";break;case TW_Awp:key="sniper_awp";break;
	case TW_GL:key="grenade_launcher";break;default:return;
	}
	strcpy_s(row.wepKey,key);
	row.wep=KillFeedWepFromName(key,0);
	row.melee=kind==TW_Melee || kind==TW_Saw;
	if(kind==TW_Melee) {
		char stem[32]{};TeamHudFillMeleeStem(weapon,stem,(int)sizeof(stem), true);
		if(stem[0]) strcpy_s(row.wepKey,stem);
	}
}

// Keep combat labels legible even when L4N remaps the game Tahoma face.
static constexpr char kKillFeedFontFace[] = "Microsoft YaHei";
#include "killfeed/skeeto_killfeed_cs2_draw.inl"

bool KillFeedRecent(int index, DWORD now, KillFeedEntry& out) {
	if (index < 0 || index >= g_killFeedN) return false;
	auto& row = g_killFeed[index];
	const DWORD age = now - row.born;
	if (age > 5000u) return false;
	if (row.witchWeaponUid) KillFeedResolveWitchWeapon(row);
	const char* key = row.wepKey[0] ? row.wepKey : KillFeedPreviewWepKey(row.wep);
	out = {row.atk, KillFeedVicLabel(row.vicKind, row.vic), age, TeamHudWepKindFromDeathWeapon(key),
		row.localAtk, row.hs, row.vicKind != kKfVicPlayer || row.vicTeam == 3, row.vicKind};
	if (out.weapon == TW_Melee) KillFeedFillMeleeStem(key, out.melee, sizeof(out.melee));
	return true;
}

void KillFeedPaint() {
	bool preview = HudMenuPage(kMenuPageKillFeed);
	if (!g_optKillFeed && !preview && g_killFeedN)
		KillFeedClear();
	if (!HudWantsDraw(g_optKillFeed, kMenuPageKillFeed)) return;
	if (!g_run.load(std::memory_order_relaxed) || !SkeetoFeaturesOn()) return;
	if (!g_engine || !EngInGame() || EngDrawingLoading() || !MenuEnsureSurf()) return;
	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh) || sw < 160 || sh < 120) return;
	for(int i=0;i<g_killFeedN;++i)
		if(g_killFeed[i].witchWeaponUid) KillFeedResolveWitchWeapon(g_killFeed[i]);
	ClampKillFeed();
	const int sc = HudClampScale(g_killFeedScale);
	KillFeedRow show[kKillFeedMax]{};
	int n = 0;
	const bool cs2 = KillFeedStyleCs2();
	if (!preview) {
		const DWORD now = SkeetoAnimationMs();
		const DWORD life = cs2
			? (kKillFeedCs2HoldLocalMs + kKillFeedCs2OutMs)
			: (kKillFeedLifeMs + kKillFeedOutMs);
		for (int i = 0; i < g_killFeedN && n < kKillFeedMax; ++i) {
			if (cs2) {
				if (!KillFeedCs2Alpha(g_killFeed[i], now)) continue;
			} else if ((LONG)(now - g_killFeed[i].born) >= (LONG)life) {
				continue;
			}
			show[n++] = g_killFeed[i];
		}
		int w = 0;
		for (int i = 0; i < g_killFeedN; ++i) {
			bool keep = false;
			if (cs2) keep = KillFeedCs2Alpha(g_killFeed[i], now) != 0;
			else keep = (LONG)(now - g_killFeed[i].born) < (LONG)life;
			if (keep) g_killFeed[w++] = g_killFeed[i];
		}
		g_killFeedN = w;
	}
	if (preview || (n <= 0 && HudLayoutPeer(g_optKillFeed, kMenuPageKillFeed))) {
		n = 0;
		preview = true;
		auto fake = [&](const wchar_t* a, const wchar_t* v, int wep, int vk, bool hs, bool local,
			int streak = 0, bool gold = false) {
			if (n >= kKillFeedMax) return;
			KillFeedRow r{};
			wcsncpy(r.atk, a, 19);
			wcsncpy(r.vic, v, 19);
			r.wep = wep; r.vicKind = vk; r.hs = hs; r.localAtk = local;
			r.atkTeam = 2; r.vicTeam = 3; r.atkSlot = 1; r.atkUid = 1;
			r.streakOrdinal = streak; r.streakId = streak ? 1u : 0;
			if (gold) { r.chargeBreak = true; r.chargeBorn = SkeetoAnimationMs(); }
			const char* pk = KillFeedPreviewWepKey(wep);
			if (pk && pk[0]) {
				strncpy(r.wepKey, pk, sizeof(r.wepKey) - 1);
				r.wepKey[sizeof(r.wepKey) - 1] = 0;
			}
			r.born = SkeetoAnimationMs(); r.y = (float)(n * 40);
			show[n++] = r;
		};
		if (cs2) {
			fake(L"REG0", L"", kKfRifle, kKfVicHunter, true, true, 3, false);
			fake(L"Ellis", L"", kKfMelee, kKfVicWitch, false, false, 0, false);
			fake(L"Nick", L"", kKfSmg, kKfVicSmoker, false, false, 5, false);
			fake(L"Coach", L"", kKfSniper, kKfVicCharger, true, true, 0, true);
			fake(L"Rochelle", L"", kKfShotAuto, kKfVicSpitter, false, false, 0, false);
			if (show[2].streakOrdinal == 5) {
				g_kfStreaks[1] = {};
				g_kfStreaks[1].uid = 1;
				g_kfStreaks[1].id = 1;
				g_kfStreaks[1].count = 5;
				g_kfStreaks[1].lastKill = SkeetoAnimationMs();
				g_kfStreaks[1].comicBorn = SkeetoAnimationMs();
				show[2].atkSlot = 1;
				show[2].streakId = 1;
			}
		} else {
			fake(L"REG0", L"", kKfRifle, kKfVicHunter, true, true);
			fake(L"Ellis", L"", kKfShotPump, kKfVicWitch, false, false);
			fake(L"Nick", L"", kKfSmg, kKfVicSmoker, false, false);
			fake(L"Coach", L"", kKfSniper, kKfVicHunter, false, false);
			fake(L"Rochelle", L"", kKfShotAuto, kKfVicSpitter, false, false);
		}
	}
	if (n <= 0) return;
	if (cs2) {
		KillFeedPaintCs2(show, n, preview, sw, sh, sc);
		return;
	}
	const int fontPx = HudScalePx(17, sc);
	static SurfOwnedHudFont classicFont;
	const unsigned long font = SurfAcquireOwnedHudFont(classicFont, fontPx, 650,
		kFontFlagAntiAlias | kFontFlagDropShadow, kKillFeedFontFace);
	if (!font) return;
	const int rowH = HudScalePx(36, sc);
	const int gap = HudScalePx(5, sc);
	const int padL = HudScalePx(14, sc);
	const int padR = HudScalePx(16, sc);
	const int glyphW = HudScalePx(g_killFeedIconStyle >= 1 ? 52 : 40, sc);
	const int hsW = HudScalePx(20, sc);
	const int hsGap = HudScalePx(8, sc);
	int maxW = HudScalePx(180, sc);
	const int portraitSize = HudScalePx(24, sc);
	const int portraitW = portraitSize + HudScalePx(4, sc);
	int rowW[kKillFeedMax]{}, portraitTex[kKillFeedMax]{};
	for (int i = 0; i < n; ++i) {
		rowW[i] = KillFeedRowContentW(show[i], font, padL, padR, glyphW, hsW, hsGap, sc, portraitW, portraitTex[i]);
		if (rowW[i] > maxW) maxW = rowW[i];
	}
	if (!g_killFeedAbs) {
		g_killFeedOffX = sw - maxW - HudScalePx(28, sc);
		g_killFeedOffY = HudScalePx(48, sc);
		if (g_killFeedOffX < 0) g_killFeedOffX = 0;
		g_killFeedAbs = true;
	}
	int ax = 0, ay = 0;
	HudPlaceAbs(sw, sh, maxW, n * rowH + (n - 1) * gap, g_killFeedOffX, g_killFeedOffY, &ax, &ay);
	const DWORD now = SkeetoAnimationMs();
	for (int i = 0; i < n; ++i) {
		const DWORD born = preview ? now : show[i].born;
		const DWORD age = preview ? 400 : (now - born);
		float inT = KillFeedEaseOut((float)age / (float)kKillFeedInMs);
		int alpha = (int)(255.f * inT);
		int xSlide = (int)((1.f - inT) * HudScalePx(18, sc));
		if (!preview && age >= kKillFeedLifeMs) {
			const float outT = KillFeedEaseOut((float)(age - kKillFeedLifeMs) / (float)kKillFeedOutMs);
			alpha = (int)(alpha * (1.f - outT));
			xSlide += (int)(outT * HudScalePx(8, sc));
		}
		if (alpha < 8) continue;
		if (i >= 4) alpha = alpha * 160 / 255;
		float targetY = (float)(i * (rowH + gap));
		if (preview) show[i].y = targetY;
		else {
			for (int k = 0; k < g_killFeedN; ++k) {
				if (g_killFeed[k].seq == show[i].seq && show[i].seq) {
					g_killFeed[k].y += (targetY - g_killFeed[k].y) * 0.38f;
					show[i].y = g_killFeed[k].y;
					break;
				}
			}
		}
		const int y = ay + (int)show[i].y;
		const int rw = rowW[i];
		const int x = g_killFeedSide ? (ax - xSlide) : (ax + (maxW - rw) + xSlide);
		int br = 255;
		if (show[i].envOnly) br = 165;
		else if (!show[i].localAtk) br = 210;
		alpha = alpha * br / 255;
		int er = 97, eg = 243, eb = 255;
		if (show[i].hs) { er = 199; eg = 144; eb = 255; }
		else if (show[i].melee) { er = 255; eg = 121; eb = 215; }
		else if (show[i].fire) { er = 255; eg = 141; eb = 99; }
		else if (show[i].blast) { er = 255; eg = 207; eb = 105; }
		else if (show[i].vicKind == kKfVicWitch) { er = 255; eg = 86; eb = 108; }
		else if (show[i].vicKind == kKfVicTank) { er = 255; eg = 154; eb = 102; }
		int edgeA = 0;
		if (age < 420)
			edgeA = (int)((1.f - (float)age / 420.f) * 210.f);
		if (show[i].localAtk && edgeA < 200)
			edgeA = 200;
		KillFeedDrawGlass(x, y, rw, rowH, alpha * 148 / 255);
		if (show[i].localAtk)
			KillFeedDrawPrismFrame(x, y, rw, rowH, edgeA * alpha / 255, er, eg, eb);
		int tx = x + padL;
		const int ty = y + (rowH - classicFont.linePx) / 2;
		if (!show[i].envOnly && show[i].atk[0]) {
			COLORREF ac = show[i].localAtk ? RGB(127, 246, 255) : RGB(242, 245, 255);
			SurfTextAt(font, tx, ty, ac, show[i].atk);
			tx += SurfTextWFont(font, show[i].atk) + HudScalePx(8, sc);
		}
		KillFeedDrawWep(tx, y + rowH / 2, show[i], alpha, sc);
		tx += glyphW;
		if (show[i].hs) {
			KillFeedDrawHeadshotBadge(tx, y + (rowH - hsW) / 2, hsW, 0xffffffu, alpha, sc);
			tx += hsW + hsGap;
		}
		const wchar_t* vic = KillFeedVicLabel(show[i].vicKind, show[i].vic);
		if (vic && vic[0]) {
			int vr = 210, vg = 214, vb = 226;
			KillFeedVicRgb(show[i].vicKind, &vr, &vg, &vb);
			if (age < 80) { vr = 255; vg = 255; vb = 255; }
			SurfTextAt(font, tx, ty, RGB(vr, vg, vb), vic);
			if (portraitTex[i] >= 0) {
				const int px = tx + SurfTextWFont(font, vic) + portraitW - portraitSize;
				const int py = y + (rowH - portraitSize) / 2;
				SurfColor(255, 255, 255, alpha);
				SurfDrawTextured(px, py, px + portraitSize, py + portraitSize, portraitTex[i]);
			}
		}
	}
}

#include "settings/skeeto_settings_registry.h"
void ClampKillFeed() {
	if (g_killFeedAlign < 0) g_killFeedAlign = 0;
	if (g_killFeedAlign > 5) g_killFeedAlign = 5;
	ClampHudAbsCoord(g_killFeedAbs, &g_killFeedOffX, &g_killFeedOffY, -400, 600);
	g_killFeedScale = HudClampScale(g_killFeedScale);
	g_killFeedSiLang = UiNormalizeHudLanguage(g_killFeedSiLang);
	g_killFeedSide = g_killFeedSide ? 1 : 0;
	if (g_optKillFeedStyle < 0) g_optKillFeedStyle = 0;
	if (g_optKillFeedStyle > 1) g_optKillFeedStyle = 1;
	if (g_killFeedIconStyle < 0) g_killFeedIconStyle = 0;
	if (g_killFeedIconStyle > 2) g_killFeedIconStyle = 2;
}

void KillFeedSettingsResetDefaults() {
	g_optKillFeed = false;
	g_optKillFeedStyle = 0;
	KillFeedClear();
	KillFeedResetPos();
	g_killFeedScale = 100;
	g_killFeedSiLang = 2;
	g_killFeedSide = 0;
	g_killFeedIconStyle = 2;
	g_killFeedCs2ModIcons = false;
}

static void KillFeedSettingsSave(FILE* f) {
	if (!f) return;
	fprintf(f, "killfeed_hud=%d\n", g_optKillFeed ? 1 : 0);
	fprintf(f, "killfeed_style=%d\n", g_optKillFeedStyle);
	fprintf(f, "killfeed_hud_abs=%d\n", g_killFeedAbs ? 1 : 0);
	fprintf(f, "killfeed_hud_align=%d\n", g_killFeedAlign);
	fprintf(f, "killfeed_hud_offset_x=%d\n", g_killFeedOffX);
	fprintf(f, "killfeed_hud_offset_y=%d\n", g_killFeedOffY);
	fprintf(f, "killfeed_hud_scale=%d\n", g_killFeedScale);
	fprintf(f, "killfeed_si_lang=%d\n", g_killFeedSiLang);
	fprintf(f, "killfeed_hud_side=%d\n", g_killFeedSide);
	fprintf(f, "killfeed_icon_mode=%d\n", g_killFeedIconStyle);
	fprintf(f, "killfeed_cs2_mod_icons=%d\n", g_killFeedCs2ModIcons ? 1 : 0);
}
static void KillFeedSettingsLoad(const char* key, const char* value) {
	if (!key || !value) return;
	int v = 0;
	if (!_stricmp(key, "killfeed_hud") && sscanf(value, "%d", &v) == 1)
		g_optKillFeed = v != 0;
	else if (!_stricmp(key, "killfeed_style") && sscanf(value, "%d", &v) == 1)
		g_optKillFeedStyle = v;
	else if (!_stricmp(key, "killfeed_hud_abs") && sscanf(value, "%d", &v) == 1)
		g_killFeedAbs = v != 0;
	else if (!_stricmp(key, "killfeed_hud_align") && sscanf(value, "%d", &v) == 1)
		g_killFeedAlign = v;
	else if (!_stricmp(key, "killfeed_hud_offset_x") && sscanf(value, "%d", &v) == 1)
		g_killFeedOffX = v;
	else if (!_stricmp(key, "killfeed_hud_offset_y") && sscanf(value, "%d", &v) == 1)
		g_killFeedOffY = v;
	else if (!_stricmp(key, "killfeed_hud_scale") && sscanf(value, "%d", &v) == 1)
		g_killFeedScale = v;
	else if (!_stricmp(key, "killfeed_si_lang") && sscanf(value, "%d", &v) == 1)
		g_killFeedSiLang = UiNormalizeHudLanguage(v);
	else if (!_stricmp(key, "killfeed_hud_side") && sscanf(value, "%d", &v) == 1)
		g_killFeedSide = v ? 1 : 0;
	else if (!_stricmp(key, "killfeed_cs2_mod_icons") && sscanf(value, "%d", &v) == 1)
		g_killFeedCs2ModIcons = v != 0;
	else if (!_stricmp(key, "killfeed_icon_mode") && sscanf(value, "%d", &v) == 1) {
		g_killFeedIconStyle = (v <= 0) ? 0 : (v >= 2 ? 2 : 1);
		g_killFeedIconModeLoaded = true;
	} else if (!_stricmp(key, "killfeed_icon_style") && sscanf(value, "%d", &v) == 1) {
		if (!g_killFeedIconModeLoaded) g_killFeedIconStyle = (v <= 0) ? 0 : 2;
	}
}
struct KillFeedSettingsReg {
	KillFeedSettingsReg() {
		SkeetoSettingsRegister({ "killfeed", &KillFeedSettingsSave, &KillFeedSettingsLoad });
	}
};
static KillFeedSettingsReg g_killFeedSettingsReg;
