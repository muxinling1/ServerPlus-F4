#include "clientux/system/skeeto_script_extras.h"
#include "clientux/system/skeeto_script_extras_externs.h"
#include "settings/skeeto_settings_registry.h"
#include "bus/skeeto_proxy_bridge.h"
#include "clientux/system/skeeto_screenfade.h"
#include "shared/skeeto_trace_types.h"
#include "bus/skeeto_host.h"
#include "bus/helpers/skeeto_memread.h"
#include "shared/skeeto_runtime.h"

#include <atomic>
#include <cstdio>
#include <cstring>

static std::atomic<bool> g_parryPending{false};
static std::atomic<int> g_parryShoveUserId{0};
static DWORD g_parryNextAt = 0;
static int g_parryJockeyId = 0;
static DWORD g_parryJockeyUntil = 0;
static bool g_parrySlowActive = false;
static float g_parrySlowSaved = 1.f;
static DWORD g_parrySlowUntil = 0;
static constexpr DWORD kParryEffectMs = 600;

static int g_scriptMoveTypeOff = -1;
static ClientClass* g_scriptLeapClass = nullptr;
static int g_scriptLeapOff = -1;
static bool g_scriptResolved = false;
static bool g_scriptLeapLogged = false;
static bool g_scriptMoveLogged = false;
static unsigned char g_scriptJockeyWas[33]{};

static void ScriptExtrasStopParrySlow() {
	if (!g_parrySlowActive) return;
	CvarSetFloatValue("host_timescale", g_parrySlowSaved);
	g_parrySlowActive = false;
	g_parrySlowUntil = 0;
}

static void ScriptExtrasStartParrySlow() {
	if (!ListenDetectHost()) return;
	void* var = CvarFind("host_timescale");
	if (!var) {
		static bool s_logged = false;
		if (!s_logged) {
			s_logged = true;
			Log("parry slow: host_timescale missing");
		}
		return;
	}
	if (!g_parrySlowActive) {
		int n = 0;
		float saved = 1.f;
		if (!CvarReadPair(var, &n, &saved) || !(saved > 0.f) || saved > 10.f)
			saved = 1.f;
		g_parrySlowSaved = saved;
	}
	CvarSetFloatValue("host_timescale", 0.10f);
	g_parrySlowActive = true;
	g_parrySlowUntil = GetTickCount() + kParryEffectMs;
}

static void ScriptExtrasPaintParrySlow() {
	if (!g_parrySlowActive) return;
	if (!g_optParry || !SkeetoFeaturesOn() || !EngInGame() || EngDrawingLoading()
		|| (LONG)(GetTickCount() - g_parrySlowUntil) >= 0)
		ScriptExtrasStopParrySlow();
}

bool ScriptExtrasActive() {
	return g_optParry || g_optLadderStep || g_optJockeyLeap
		|| g_parryPending.load(std::memory_order_relaxed)
		|| g_parrySlowActive;
}

void ScriptExtrasClearParry() {
	g_parryPending.store(false, std::memory_order_release);
	g_parryShoveUserId.store(0, std::memory_order_release);
	g_parryNextAt = 0;
	ScriptExtrasStopParrySlow();
}

static void ScriptExtrasRequestParry(bool enabled) {
	if (!g_optParry || !enabled || !SkeetoFeaturesOn()) return;
	const DWORD now = GetTickCount();
	if (g_parryNextAt && (LONG)(now - g_parryNextAt) < 0) return;
	g_parryNextAt = now + 300;
	g_parryPending.store(true, std::memory_order_release);
}

void ScriptExtrasOnLocalKill(const char* vn, bool melee, bool airborne,
	bool chargerLevel, bool hunterOrJockey) {
	if (!vn) return;
	if (chargerLevel) ScriptExtrasRequestParry(g_optParryLevel);
	if (hunterOrJockey && airborne)
		ScriptExtrasRequestParry(melee ? g_optParryMeleeSkeet : g_optParrySkeet);
	if (!strcmp(vn, "Boomer")) ScriptExtrasRequestParry(g_optParryBoomer);
}

void ScriptExtrasOnTongueCut() {
	ScriptExtrasRequestParry(g_optParryTongue);
}

void ScriptExtrasOnShove(void* ev) {
	if (!g_optParry || !ev || !IsLocalAttacker(ev)) return;
	const int userid = EvInt(ev, "userid");
	if (userid > 0) g_parryShoveUserId.store(userid, std::memory_order_release);
}

static void ScriptExtrasPaintShove() {
	const int userid = g_parryShoveUserId.exchange(0, std::memory_order_acq_rel);
	if (userid <= 0 || !g_optParry) return;
	const int victim = EngPlayerForUserID(userid);
	void* ent = victim > 0 ? EntGet(victim) : nullptr;
	int zombieClass = 0;
	if (!EntRead(ent, g_offZombieClass, &zombieClass)) return;
	if (zombieClass == 3) {
		int flags = 0;
		if (EntRead(ent, g_offFlags, &flags) && (flags & 1) == 0)
			ScriptExtrasRequestParry(g_optParryHunter);
		return;
	}
	if (zombieClass != 5) return;
	const DWORD now = GetTickCount();
	if (g_parryJockeyId == victim && g_parryJockeyUntil && (LONG)(now - g_parryJockeyUntil) < 0)
		return;
	g_parryJockeyId = victim;
	g_parryJockeyUntil = now + 1700;
	ScriptExtrasRequestParry(g_optParryJockey);
}

void ScriptExtrasOnWitch(bool localKiller) {
	if (localKiller) ScriptExtrasRequestParry(g_optParryWitch);
}

void ScriptExtrasOnLocalRockSkeet() {
	ScriptExtrasRequestParry(g_optParryRock);
}

static void ScriptExtrasResolve() {
	if (g_scriptResolved) return;
	void* client = GetIface("client.dll", "VClient016");
	if (!client) return;
	using GetClasses = ClientClass*(__thiscall*)(void*);
	auto get = (GetClasses)VGet(client, 7);
	if (!get || !IsExec((void*)get)) return;
	g_scriptResolved = true;
	for (auto* cc = get(client); cc; cc = cc->next) {
		if (!cc->name || !cc->table) continue;
		if (g_scriptMoveTypeOff < 0
			&& (!strcmp(cc->name, "CTerrorPlayer") || !strcmp(cc->name, "CBasePlayer")
				|| !strcmp(cc->name, "CBaseEntity"))) {
			int off = FindOffset(cc->table, "m_MoveType");
			if (off <= 0) off = FindOffset(cc->table, "m_nMoveType");
			if (off <= 0) off = FindOffset(cc->table, "movetype");
			if (off <= 0) {
				const int render = FindOffset(cc->table, "m_nRenderMode");
				if (render > 0 && render < 0x4000) off = render + 1;
			}
			if (off > 0 && off <= 0x4000) g_scriptMoveTypeOff = off;
		}
		if (!g_scriptLeapClass && !strcmp(cc->name, "CLeap")) {
			const int leap = FindOffset(cc->table, "m_isLeaping");
			if (leap >= 0) {
				g_scriptLeapClass = cc;
				g_scriptLeapOff = leap;
			}
		}
	}
}

static void ScriptExtrasPaintParry() {
	if (!g_parryPending.exchange(false, std::memory_order_acq_rel)) return;
	if (!g_optParry) return;
	if (g_optParryWhiteFlash)
		ClientUxScreenFadeTrigger(3, 255, 255, 255, 100,
			static_cast<DWORD>(g_parryFlashDurationTenths * 100));
	const char* sample = ParrySoundSample();
	if (sample && sample[0])
		EngEmitLocalSfxBus(sample, 1.f, SfxEmitBus::ClientUx);
	ScriptExtrasStartParrySlow();
}

bool ScriptExtrasLocalOnLadder() {
	ScriptExtrasResolve();
	if (g_scriptMoveTypeOff < 0) return false;
	const int local = EngLocal();
	void* me = local > 0 ? EntGet(local) : nullptr;
	unsigned char moveType = 0;
	return EntRead(me, g_scriptMoveTypeOff, &moveType) && moveType == 9;
}

static void ScriptExtrasPaintLadder() {
	if (!g_optLadderStep) return;
	static DWORD s_next = 0;
	const DWORD now = GetTickCount();
	if (s_next && (LONG)(now - s_next) < 0) return;
	s_next = now + 500;
	ScriptExtrasResolve();
	if (g_scriptMoveTypeOff < 0) {
		if (!g_scriptMoveLogged) {
			g_scriptMoveLogged = true;
			Log("ladder step: m_MoveType not found");
		}
		return;
	}
	const int local = EngLocal();
	void* me = local > 0 ? EntGet(local) : nullptr;
	int team = 0;
	unsigned char life = 1;
	float vel[3]{};
	if (!EntRead(me, g_offTeam, &team) || team != 2) return;
	if (!EntRead(me, g_offLifeState, &life) || life != 0) return;
	if (!ScriptExtrasLocalOnLadder()) return;
	if (!EntReadBlock(me, g_offAbsVelocity, vel, sizeof(vel))) return;
	const float speed2 = vel[0] * vel[0] + vel[1] * vel[1] + vel[2] * vel[2];
	if (speed2 <= 25.f) return;
	static const char* kSteps[] = {
		"player/footsteps/survivor/run/ladder1.wav",
		"player/footsteps/survivor/run/ladder2.wav",
		"player/footsteps/survivor/run/ladder3.wav",
		"player/footsteps/survivor/run/ladder4.wav",
	};
	static int s_step = 0;
	const char* sample = kSteps[s_step];
	s_step = (s_step + 1) % 4;
	EngEmitLocalSfxBus(sample, 1.f, SfxEmitBus::ClientUx);
}

static bool ScriptExtrasAbilityLeaping(void* player) {
	if (!g_scriptLeapClass || g_scriptLeapOff < 0 || g_offCustomAbility < 0) return false;
	int handle = 0;
	if (!EntRead(player, g_offCustomAbility, &handle)) return false;
	const int abilityIndex = EntIndexFromHandle(handle);
	if (abilityIndex <= 0 || EntClientClass(abilityIndex) != g_scriptLeapClass) return false;
	unsigned char leaping = 0;
	return EntRead(EntGet(abilityIndex), g_scriptLeapOff, &leaping) && leaping != 0;
}

static void ScriptExtrasPaintJockey() {
	if (!g_optJockeyLeap || !SkeetoFeaturesOn() || !EngInGame() || EngDrawingLoading()) {
		memset(g_scriptJockeyWas, 0, sizeof(g_scriptJockeyWas));
		return;
	}
	static DWORD s_next = 0;
	static DWORD s_sampled = 0;
	const DWORD now = GetTickCount();
	if (s_next && (LONG)(now - s_next) < 0) return;
	s_next = now + 100;
	if (!s_sampled || (LONG)(now - s_sampled) > 500)
		memset(g_scriptJockeyWas, 0, sizeof(g_scriptJockeyWas));
	s_sampled = now;
	ScriptExtrasResolve();
	if (!g_scriptLeapClass) {
		if (!g_scriptLeapLogged) {
			g_scriptLeapLogged = true;
			Log("jockey leap: m_isLeaping not found");
		}
		return;
	}
	static const char* kSamples[] = {
		"player/jockey/voice/idle/jockey_lurk04.wav",
		"player/jockey/voice/idle/jockey_lurk05.wav",
		"player/jockey/voice/idle/jockey_spotprey_02.wav",
		"player/jockey/voice/pain/jockey_pain01.wav",
		"player/jockey/voice/pain/jockey_pain02.wav",
		"player/jockey/voice/pain/jockey_pain03.wav",
		"player/jockey/voice/pain/jockey_pain05.wav",
		"player/jockey/voice/pain/jockey_pain06.wav",
		"player/jockey/voice/pain/jockey_pain08.wav",
		"player/jockey/voice/pain/jockey_painshort02.wav",
		"player/jockey/voice/pain/jockey_painshort03.wav",
		"player/jockey/voice/pain/jockey_painshort04.wav",
	};
	static unsigned s_rng = 0xA341316Cu;
	static int s_last = -1;
	bool played = false;
	for (int i = 1; i <= 32; ++i) {
		void* ent = EntGet(i);
		int zombieClass = 0;
		const bool jockey = EntRead(ent, g_offZombieClass, &zombieClass) && zombieClass == 5;
		const bool leaping = jockey && ScriptExtrasAbilityLeaping(ent);
		if (leaping && !g_scriptJockeyWas[i] && !played) {
			s_rng = s_rng * 1664525u + 1013904223u;
			int pick = (int)((s_rng >> 16) % (sizeof(kSamples) / sizeof(kSamples[0])));
			if (pick == s_last) pick = (pick + 1) % (int)(sizeof(kSamples) / sizeof(kSamples[0]));
			s_last = pick;
			EngEmitLocalSfxBus(kSamples[pick], 0.85f, SfxEmitBus::ClientUx);
			played = true;
		}
		g_scriptJockeyWas[i] = leaping ? 1 : 0;
	}
}

void ScriptExtrasPaint() {
	if (!SkeetoFeaturesOn() || !g_engine || !EngInGame() || EngDrawingLoading()) {
		g_parryPending.store(false, std::memory_order_release);
		g_parryShoveUserId.store(0, std::memory_order_release);
		ScriptExtrasStopParrySlow();
		memset(g_scriptJockeyWas, 0, sizeof(g_scriptJockeyWas));
		return;
	}
	ScriptExtrasPaintShove();
	ScriptExtrasPaintParry();
	ScriptExtrasPaintParrySlow();
	if (g_optPauseSampling) return;
	ScriptExtrasPaintLadder();
	ScriptExtrasPaintJockey();
}

static int ScriptExtrasRoomBand(const float* eye, void* skip) {
	static int s_cellX = 0, s_cellY = 0, s_cellZ = 0, s_band = 1;
	static DWORD s_at = 0;
	const int cellX = (int)(eye[0] / 256.f);
	const int cellY = (int)(eye[1] / 256.f);
	const int cellZ = (int)(eye[2] / 256.f);
	const DWORD now = GetTickCount();
	if (s_at && cellX == s_cellX && cellY == s_cellY && cellZ == s_cellZ
		&& now - s_at < 2000u)
		return s_band;
	static const float kDir[9][3] = {
		{0.f, 0.f, 1.f}, {1.f, 0.f, 0.f}, {-1.f, 0.f, 0.f}, {0.f, 1.f, 0.f}, {0.f, -1.f, 0.f},
		{0.57735f, 0.57735f, 0.57735f}, {-0.57735f, 0.57735f, 0.57735f},
		{0.57735f, -0.57735f, 0.57735f}, {-0.57735f, -0.57735f, 0.57735f},
	};
	float dist[9]{};
	for (int i = 0; i < 9; ++i) {
		float end[3] = {
			eye[0] + kDir[i][0] * 2000.f,
			eye[1] + kDir[i][1] * 2000.f,
			eye[2] + kDir[i][2] * 2000.f,
		};
		TraceResultPod hit{};
		dist[i] = 2000.f;
		if (EngTraceLine(eye, end, 0x0200400Bu, skip, &hit))
			dist[i] = hit.fraction * 2000.f;
	}
	for (int i = 1; i < 9; ++i) {
		const float v = dist[i];
		int j = i;
		while (j > 0 && dist[j - 1] > v) {
			dist[j] = dist[j - 1];
			--j;
		}
		dist[j] = v;
	}
	const float avg = (dist[2] + dist[3] + dist[4] + dist[5] + dist[6]) / 5.f;
	s_band = avg < 100.f ? 0 : avg < 300.f ? 1 : avg < 500.f ? 2 : 3;
	s_cellX = cellX; s_cellY = cellY; s_cellZ = cellZ; s_at = now;
	return s_band;
}

void ScriptExtrasOnLocalShot() {
	if (!g_optGunReverb || g_optClientDspLock || g_optPauseSampling) return;
	if (!SkeetoFeaturesOn() || !EngInGame() || EngDrawingLoading()) return;
	float eye[3]{};
	if (!LocalEyePos(eye)) return;
	const int local = EngLocal();
	void* me = local > 0 ? EntGet(local) : nullptr;
	static const char* kRooms[] = {
		"skeeto/reverb/room1.wav",
		"skeeto/reverb/room2.wav",
		"skeeto/reverb/room3.wav",
		"skeeto/reverb/room4.wav",
	};
	const int band = ScriptExtrasRoomBand(eye, me);
	EngEmitLocalSfxBus(kRooms[band], 0.85f, SfxEmitBus::ClientUx);
}

void ScriptExtrasSettingsResetDefaults() {
	g_optParry = false;
	g_optParryWhiteFlash = true;
	g_parryFlashDurationTenths = 2;
	g_optParryHunter = true;
	g_optParryJockey = true;
	g_optParryLevel = true;
	g_optParryRock = true;
	g_optParryTongue = false;
	g_optParryBoomer = false;
	g_optParryWitch = false;
	g_optParrySkeet = true;
	g_optParryMeleeSkeet = true;
	g_parrySoundSelected[0] = 0;
	g_parrySoundScanned = false;
	g_optLadderStep = false;
	g_optJockeyLeap = false;
	g_optGunReverb = false;
}

static void ScriptExtrasSettingsSave(FILE* f) {
	if (!f) return;
	fprintf(f, "script_parry=%d\n", g_optParry ? 1 : 0);
	fprintf(f, "script_parry_white_flash=%d\n", g_optParryWhiteFlash ? 1 : 0);
	fprintf(f, "script_parry_flash_tenths=%d\n", g_parryFlashDurationTenths);
	fprintf(f, "script_parry_hunter=%d\n", g_optParryHunter ? 1 : 0);
	fprintf(f, "script_parry_jockey=%d\n", g_optParryJockey ? 1 : 0);
	fprintf(f, "script_parry_level=%d\n", g_optParryLevel ? 1 : 0);
	fprintf(f, "script_parry_rock=%d\n", g_optParryRock ? 1 : 0);
	fprintf(f, "script_parry_tongue=%d\n", g_optParryTongue ? 1 : 0);
	fprintf(f, "script_parry_boomer=%d\n", g_optParryBoomer ? 1 : 0);
	fprintf(f, "script_parry_witch=%d\n", g_optParryWitch ? 1 : 0);
	fprintf(f, "script_parry_skeet=%d\n", g_optParrySkeet ? 1 : 0);
	fprintf(f, "script_parry_melee_skeet=%d\n", g_optParryMeleeSkeet ? 1 : 0);
	fprintf(f, "script_parry_sound=%s\n", g_parrySoundSelected);
	fprintf(f, "script_ladder_step=%d\n", g_optLadderStep ? 1 : 0);
	fprintf(f, "script_jockey_leap=%d\n", g_optJockeyLeap ? 1 : 0);
	fprintf(f, "script_gun_reverb=%d\n", g_optGunReverb ? 1 : 0);
}

static void ScriptExtrasSettingsLoad(const char* key, const char* value) {
	if (!key || !value) return;
	int v = 0;
	if (!_stricmp(key, "script_parry") && sscanf(value, "%d", &v) == 1)
		g_optParry = v != 0;
	else if (!_stricmp(key, "script_parry_white_flash") && sscanf(value, "%d", &v) == 1)
		g_optParryWhiteFlash = v != 0;
	else if (!_stricmp(key, "script_parry_flash_tenths") && sscanf(value, "%d", &v) == 1)
		g_parryFlashDurationTenths = v >= 1 && v <= 6 ? v : 2;
	else if (!_stricmp(key, "script_parry_hunter") && sscanf(value, "%d", &v) == 1)
		g_optParryHunter = v != 0;
	else if (!_stricmp(key, "script_parry_jockey") && sscanf(value, "%d", &v) == 1)
		g_optParryJockey = v != 0;
	else if (!_stricmp(key, "script_parry_level") && sscanf(value, "%d", &v) == 1)
		g_optParryLevel = v != 0;
	else if (!_stricmp(key, "script_parry_rock") && sscanf(value, "%d", &v) == 1)
		g_optParryRock = v != 0;
	else if (!_stricmp(key, "script_parry_tongue") && sscanf(value, "%d", &v) == 1)
		g_optParryTongue = v != 0;
	else if (!_stricmp(key, "script_parry_boomer") && sscanf(value, "%d", &v) == 1)
		g_optParryBoomer = v != 0;
	else if (!_stricmp(key, "script_parry_witch") && sscanf(value, "%d", &v) == 1)
		g_optParryWitch = v != 0;
	else if (!_stricmp(key, "script_parry_skeet") && sscanf(value, "%d", &v) == 1)
		g_optParrySkeet = v != 0;
	else if (!_stricmp(key, "script_parry_melee_skeet") && sscanf(value, "%d", &v) == 1)
		g_optParryMeleeSkeet = v != 0;
	else if (!_stricmp(key, "script_parry_sound")) {
		char sound[96]{};
		if (sscanf(value, "%95[^\r\n]", sound) != 1) return;
		const char* base = sound + 13;
		const size_t n = strlen(sound) > 13 ? strlen(base) : 0;
		const bool ext = n >= 5 && (_stricmp(base + n - 4, ".wav") == 0 || _stricmp(base + n - 4, ".mp3") == 0);
		const bool ok = _strnicmp(sound, "skeeto/parry/", 13) == 0 && ext
			&& !strchr(base, '/') && !strchr(base, '\\') && !strpbrk(base, "\";\r\n");
		if (ok) {
			strncpy(g_parrySoundSelected, sound, sizeof(g_parrySoundSelected) - 1);
			g_parrySoundSelected[sizeof(g_parrySoundSelected) - 1] = 0;
		} else {
			g_parrySoundSelected[0] = 0;
		}
	} else if (!_stricmp(key, "script_ladder_step") && sscanf(value, "%d", &v) == 1)
		g_optLadderStep = v != 0;
	else if (!_stricmp(key, "script_jockey_leap") && sscanf(value, "%d", &v) == 1)
		g_optJockeyLeap = v != 0;
	else if (!_stricmp(key, "script_gun_reverb") && sscanf(value, "%d", &v) == 1)
		g_optGunReverb = v != 0;
}

struct ScriptExtrasSettingsReg {
	ScriptExtrasSettingsReg() {
		SkeetoSettingsRegister({ "script_extras", &ScriptExtrasSettingsSave, &ScriptExtrasSettingsLoad, &ScriptExtrasSettingsResetDefaults });
	}
};
static ScriptExtrasSettingsReg g_scriptExtrasSettingsReg;
