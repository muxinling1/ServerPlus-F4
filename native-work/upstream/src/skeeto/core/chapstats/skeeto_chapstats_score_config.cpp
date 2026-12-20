#include "chapstats/skeeto_chapstats_score_config.h"

#include "chapstats/skeeto_chapstats_model.h"
#include "shared/skeeto_runtime.h"

#include <cstdio>

static constexpr int kCsScoreFileVer = 3;
static constexpr ChapStatsScoreW kCsScoreDefault = {
	1, 4, 2, 4, 3, 5, 6, 15, 5, 125,
	20, 30, 30, 5,
	-10, -20, -30,
	2, 3, 5, 5, 5, 3,
	1, 2,
	50
};
static ChapStatsScoreW g_csScore = kCsScoreDefault;

static int ChapStatsScoreClamp(int v, int lo, int hi) {
	return v < lo ? lo : (v > hi ? hi : v);
}

static void ChapStatsScorePath(char* out, size_t n) {
	char dir[MAX_PATH]{};
	SkeetoGameRoot(dir, sizeof(dir));
	snprintf(out, n, "%s\\skeeto_chapstats_score.ini", dir[0] ? dir : ".");
}

static void ChapStatsScoreWriteDefaults(FILE* f) {
	if (!f) return;
	fputs(
		"# Skeeto chapter stats score weights. Most keys are integers; ff_dmg_mul is decimal.\n"
		"# score_ver bumps rewrite old files.\n"
		"# Edit values, then: skeeto_chapstats_score_reload\n"
		"# Headshot: only that kill's base * hs_mul/100 (125 = x1.25). Does not multiply specials.\n"
		"# melee_si is plain melee SI only; melee_skeet / charger_level replace it (no double +melee_si).\n"
		"# Special keys apply only when the special-ops page is enabled.\n"
		"# Tank/Witch damage page: floor(damage/100) * tank_dmg_per_100 / witch_dmg_per_100.\n"
		"#   Example: 879 Tank damage -> +8 when tank_dmg_per_100=1.\n"
		"# Friendly fire (team page): caused FF damage * ff_dmg_mul penalty points (fractional OK).\n"
		"#   Example: 5 damage with ff_dmg_mul=0.5 -> -2.5. Taken FF is listed only; it does not score.\n"
		"\n"
		"score_ver=3\n"
		"ci=1\n"
		"boomer=2\n"
		"spitter=3\n"
		"smoker=4\n"
		"hunter=4\n"
		"jockey=5\n"
		"charger=6\n"
		"witch=15\n"
		"tank=5\n"
		"hs_mul=125\n"
		"revive=20\n"
		"defib=30\n"
		"heal=30\n"
		"rescue=5\n"
		"pinned=-10\n"
		"incap=-20\n"
		"death=-30\n"
		"melee_si=2\n"
		"skeet=3\n"
		"melee_skeet=5\n"
		"crown_melee=5\n"
		"tongue_cut=5\n"
		"charger_level=3\n"
		"tank_dmg_per_100=1\n"
		"witch_dmg_per_100=2\n"
		"ff_dmg_mul=0.5\n", f);
}

static void ChapStatsScoreEnsureFile() {
	char path[MAX_PATH]{};
	ChapStatsScorePath(path, sizeof(path));
	FILE* f = fopen(path, "r");
	if (f) { fclose(f); return; }
	f = fopen(path, "w");
	if (!f) {
		Log("chapstats: score file create failed (%s)", path);
		return;
	}
	ChapStatsScoreWriteDefaults(f);
	fclose(f);
	Log("chapstats: wrote default score file %s", path);
}

static void ChapStatsScoreApplyClamp() {
	ChapStatsScoreW& w = g_csScore;
	w.ci = ChapStatsScoreClamp(w.ci, -50, 200);
	w.smoker = ChapStatsScoreClamp(w.smoker, -50, 200);
	w.boomer = ChapStatsScoreClamp(w.boomer, -50, 200);
	w.hunter = ChapStatsScoreClamp(w.hunter, -50, 200);
	w.spitter = ChapStatsScoreClamp(w.spitter, -50, 200);
	w.jockey = ChapStatsScoreClamp(w.jockey, -50, 200);
	w.charger = ChapStatsScoreClamp(w.charger, -50, 200);
	w.witch = ChapStatsScoreClamp(w.witch, -100, 1000);
	w.tank = ChapStatsScoreClamp(w.tank, -100, 1000);
	w.hsMul = ChapStatsScoreClamp(w.hsMul, 100, 300);
	w.revive = ChapStatsScoreClamp(w.revive, -100, 500);
	w.defib = ChapStatsScoreClamp(w.defib, -100, 500);
	w.heal = ChapStatsScoreClamp(w.heal, -100, 500);
	w.rescue = ChapStatsScoreClamp(w.rescue, -100, 500);
	w.pinned = ChapStatsScoreClamp(w.pinned, -500, 100);
	w.incap = ChapStatsScoreClamp(w.incap, -500, 100);
	w.death = ChapStatsScoreClamp(w.death, -500, 100);
	w.meleeSi = ChapStatsScoreClamp(w.meleeSi, -100, 500);
	w.skeet = ChapStatsScoreClamp(w.skeet, -100, 500);
	w.meleeSkeet = ChapStatsScoreClamp(w.meleeSkeet, -100, 500);
	w.crownMelee = ChapStatsScoreClamp(w.crownMelee, -100, 500);
	w.tongueCut = ChapStatsScoreClamp(w.tongueCut, -100, 500);
	w.chargerLevel = ChapStatsScoreClamp(w.chargerLevel, -100, 500);
	w.tankDmgPer100 = ChapStatsScoreClamp(w.tankDmgPer100, 0, 50);
	w.witchDmgPer100 = ChapStatsScoreClamp(w.witchDmgPer100, 0, 50);
	w.ffDmgMul = ChapStatsScoreClamp(w.ffDmgMul, 0, 500);
}

bool ChapStatsScoreLoad() {
	g_csScore = kCsScoreDefault;
	ChapStatsScoreEnsureFile();
	char path[MAX_PATH]{};
	ChapStatsScorePath(path, sizeof(path));
	FILE* f = fopen(path, "r");
	if (!f) return false;
	char line[192]{};
	int v = 0;
	float fv = 0.f;
	int fileVer = 0;
	while (fgets(line, sizeof(line), f)) {
		char* p = line;
		while (*p == ' ' || *p == '\t') ++p;
		if (*p == '#' || *p == ';' || *p == '\n' || *p == '\r' || !*p) continue;
		if (sscanf(p, "score_ver=%d", &v) == 1) fileVer = v;
		else if (sscanf(p, "ci=%d", &v) == 1) g_csScore.ci = v;
		else if (sscanf(p, "smoker=%d", &v) == 1) g_csScore.smoker = v;
		else if (sscanf(p, "boomer=%d", &v) == 1) g_csScore.boomer = v;
		else if (sscanf(p, "hunter=%d", &v) == 1) g_csScore.hunter = v;
		else if (sscanf(p, "spitter=%d", &v) == 1) g_csScore.spitter = v;
		else if (sscanf(p, "jockey=%d", &v) == 1) g_csScore.jockey = v;
		else if (sscanf(p, "charger=%d", &v) == 1) g_csScore.charger = v;
		else if (sscanf(p, "witch=%d", &v) == 1) g_csScore.witch = v;
		else if (sscanf(p, "tank=%d", &v) == 1) g_csScore.tank = v;
		else if (sscanf(p, "hs_mul=%d", &v) == 1) g_csScore.hsMul = v;
		else if (sscanf(p, "revive=%d", &v) == 1) g_csScore.revive = v;
		else if (sscanf(p, "defib=%d", &v) == 1) g_csScore.defib = v;
		else if (sscanf(p, "heal=%d", &v) == 1) g_csScore.heal = v;
		else if (sscanf(p, "rescue=%d", &v) == 1) g_csScore.rescue = v;
		else if (sscanf(p, "pinned=%d", &v) == 1) g_csScore.pinned = v;
		else if (sscanf(p, "incap=%d", &v) == 1) g_csScore.incap = v;
		else if (sscanf(p, "death=%d", &v) == 1) g_csScore.death = v;
		else if (sscanf(p, "melee_si=%d", &v) == 1) g_csScore.meleeSi = v;
		else if (sscanf(p, "skeet=%d", &v) == 1) g_csScore.skeet = v;
		else if (sscanf(p, "melee_skeet=%d", &v) == 1) g_csScore.meleeSkeet = v;
		else if (sscanf(p, "crown_melee=%d", &v) == 1) g_csScore.crownMelee = v;
		else if (sscanf(p, "tongue_cut=%d", &v) == 1) g_csScore.tongueCut = v;
		else if (sscanf(p, "charger_level=%d", &v) == 1) g_csScore.chargerLevel = v;
		else if (sscanf(p, "tank_dmg_per_100=%d", &v) == 1) g_csScore.tankDmgPer100 = v;
		else if (sscanf(p, "witch_dmg_per_100=%d", &v) == 1) g_csScore.witchDmgPer100 = v;
		else if (sscanf(p, "ff_dmg_mul=%f", &fv) == 1) {
			// File uses points-per-damage (0.5 / 0.25); store as hundredths.
			if (!(fv == fv) || fv < 0.f) fv = 0.f;
			if (fv > 5.f) fv = 5.f;
			g_csScore.ffDmgMul = (int)(fv * 100.f + 0.5f);
		}
		// legacy flat si= ignored (replaced by per-SI keys in score_ver 2)
	}
	fclose(f);
	if (fileVer < kCsScoreFileVer) {
		f = fopen(path, "w");
		if (f) {
			ChapStatsScoreWriteDefaults(f);
			fclose(f);
		}
		g_csScore = kCsScoreDefault;
		ChapStatsScoreApplyClamp();
		Log("chapstats: score file upgraded to ver=%d (%s)", kCsScoreFileVer, path);
		return true;
	}
	ChapStatsScoreApplyClamp();
	Log("chapstats: score loaded ver=%d tank=%d witch=%d hunter=%d hs_mul=%d",
		fileVer, g_csScore.tank, g_csScore.witch, g_csScore.hunter, g_csScore.hsMul);
	return true;
}

const ChapStatsScoreW& ChapStatsScoreWeights() {
	return g_csScore;
}
