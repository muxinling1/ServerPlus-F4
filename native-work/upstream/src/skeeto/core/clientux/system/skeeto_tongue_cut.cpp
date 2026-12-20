#include "bus/helpers/skeeto_surf_helpers.h"
#include "clientux/system/skeeto_tongue_cut.h"
#include "clientux/system/skeeto_tongue_cut_externs.h"
#include "settings/skeeto_settings_registry.h"
#include "bus/skeeto_proxy_bridge.h"
#include "menu/shell/skeeto_menu_pages.h"
#include "bus/skeeto_host.h"
#include "bus/helpers/skeeto_memread.h"
#include "shared/skeeto_runtime.h"
#include "shared/skeeto_ui_text.h"
#include "hud/satellite/skeeto_hud.h"
#include <Windows.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdint>

static SurfOwnedHudFont tcFontLabelSmSlot;
static SurfOwnedHudFont tcFontLabelSlot;
static SurfOwnedHudFont tcFontCueBigSlot;
static SurfOwnedHudFont tcFontCueSlot;
static SurfOwnedHudFont tcFontResultSlot;

// =============================================================================
// 砍舌提示 HUD（SkeetoScript，默认关）。客户端版 tongue_trainer_final.nut：
// 某只活 Smoker 的 CTongue::m_potentialTarget == 本地玩家时，按近/中/远三档给出
// 「准备 → 提示 → 结果」。文字按每帧手持武器决定：表内 5 把近战 =「砍！」，其它 =「舌头锁定 / 躲！」。
// 结果与武器无关：砍断（tongue_pull_stopped release_type 4）/ 被拉（本地 m_tongueOwner）/
// 躲开了（舌头以本地为目标吐出后回到嘴里、全程没拉住任何人，见 TongueCutEvalDodge）。
// 线程：Paint 与 HandleEvent 同一游戏线程；事件回调只写标记，日志推迟到 Paint。
// 频率：关闭时调用点 O(1) 早退；开启后 Smoker 列表每 250ms 从 1..32 号玩家刷新一次，
//   每帧只读 ≤4 只 Smoker 的舌头与少量 netvar；武器识别按句柄 + 模型号缓存。
// 生命周期：LevelInit / round_* / map_transition / mission_lost / 关开关时 TongueCutHudClear。
// =============================================================================
static constexpr int kTongueCutMaxSmokers = 4;
static constexpr int kTongueCutPrepareAct = 749; // ACT_TERROR_SMOKER_PREPARE_TONGUE_LAUNCH（client.dll 注册值 0x2ED）
static constexpr int kTongueCutUnknownRaw = 0x7FFFFFFF;
static constexpr float kTongueCutCloseRange = 300.f;
static constexpr float kTongueCutFarRange = 600.f;
static constexpr float kTongueCutFarSpeed = 1000.f;
static constexpr float kTongueCutMediumEta = 0.300f;
static constexpr float kTongueCutPrepEstimate = 1.0f; // 中/远档发射前倒计时条的估算，发射后改实算
static constexpr float kTongueCutTrialTimeout = 4.0f;
static constexpr DWORD kTongueCutScanMs = 250;
static constexpr DWORD kTongueCutResultMs = 800;
static constexpr DWORD kTongueCutPulledMs = 500;
static constexpr DWORD kTongueCutEngageMs = 4000;
// CTongue::m_tongueState：server.dll 状态表 0x107b0ea0 起依次为
// IN_MOUTH / MISFIRE / EXTENDING / ATTACHED_TO_TARGET / DROPPING_TO_GROUND（0..4）。
static constexpr int kTongueStateInMouth = 0;
static constexpr int kTongueStateExtending = 2;
static constexpr int kTongueStateAttached = 3;
static constexpr DWORD kTongueCutFlowMs = 3000;     // 吐舌时距本次计时开始/提示不超过此值才算“本轮”
static constexpr float kTongueCutAimGraceSec = 0.3f; // 吐舌前 0.3s 内瞄着自己也算以自己为目标
static constexpr DWORD kTongueCutDodgeMinMs = 150;  // 躲开了：吐出到回嘴的合理窗口
static constexpr DWORD kTongueCutDodgeMaxMs = 3000;

struct TongueCutProfile { const char* stem; float closeMin; float closeMax; float farLead; };
static const TongueCutProfile kTongueCutProfiles[] = {
	{ "knife",   1.150f, 1.300f, 0.430f },
	{ "machete", 1.150f, 1.330f, 0.350f },
	{ "fireaxe", 1.150f, 1.330f, 0.380f },
	{ "katana",  1.150f, 1.330f, 0.350f },
	{ "crowbar", 1.200f, 1.330f, 0.380f },
	{ "lock",    1.150f, 1.300f, 0.430f }, // 非表内武器：躲避提示沿用小刀档（远距提前量最大）
};
static constexpr int kTongueCutProfileCount = (int)(sizeof(kTongueCutProfiles) / sizeof(kTongueCutProfiles[0]));
static constexpr int kTongueCutMeleeCount = 5;
static constexpr int kTongueCutLockProfile = 5;
static_assert(kTongueCutProfileCount == kTongueCutMeleeCount + 1, "tongue cut profile table");
enum { kTongueCutBranchNone = 0, kTongueCutBranchClose, kTongueCutBranchMedium, kTongueCutBranchFar };
static const char* const kTongueCutBranchName[4] = { "none", "close", "medium", "far" };

struct TongueCutSmoker {
	int ent;
	void* entPtr;
	int abilityIdx;
	bool abilityOk;
	int lastPotentialRaw;
	bool targetsMe;
	bool ready;
	int lastState;
	bool primed;
	int gestAct[7];
	float gestStart[7];
	bool trial;
	int branch;
	int profile;
	float trialCt;
	float cueCt;     // 计划提示时刻（客户端 curtime，已减补偿）
	bool cueExact;   // false = 发射前的估算，仅用于倒计时条
	float dist;
	float lastTipDist;
	float lastTipCt;
	float smoothSpeed;
	float eta;
	DWORD tipLogAt;
	bool meSeen;
	float lastMeCt;   // 最近一次 m_potentialTarget == 本地的 curtime
	DWORD flowAt;     // 本轮计时开始 / 提示的时刻
	bool dodgeArmed;  // 已以本地为目标吐出，等待回嘴判「躲开了」
	DWORD launchTick;
};

static TongueCutSmoker g_tcSmokers[kTongueCutMaxSmokers];
static int g_tcSmokerCount = 0;
static DWORD g_tcScanAt = 0;
static int g_tcWeaponHandle = 0;
static int g_tcWeaponModel = 0;
static int g_tcProfile = -1;
static bool g_tcWeaponFinal = false;
static DWORD g_tcWeaponRetryAt = 0;
static float g_tcCompSec = 0.f;
static float g_tcCompLerpMs = 0.f;
static float g_tcCompPingMs = 0.f;
static const char* g_tcCompSrc = "off";
static void* g_tcCvarInterp = nullptr;
static void* g_tcCvarInterpRatio = nullptr;
static void* g_tcCvarUpdateRate = nullptr;
static DWORD g_tcCueAt = 0;
static DWORD g_tcCueUntil = 0;
static int g_tcResult = 0; // 1 砍断 2 被拉 3 躲开了
static bool g_tcMeleeNow = false; // 本帧手持表内近战 → 「砍！」文案，否则「躲！」
static int g_tcGrabEnt = 0;       // tongue_grab 事件：抓人的 Smoker 实体号
static DWORD g_tcGrabAt = 0;
static DWORD g_tcVictimRelAt = 0; // tongue_pull_stopped：受害者是本地（任意 release_type）
static DWORD g_tcResultUntil = 0;
static DWORD g_tcEngageAt = 0;
static DWORD g_tcOwnedSince = 0;
static bool g_tcPulledDone = false;
static DWORD g_tcCutAt = 0;
static bool g_tcCutLogPending = false;
static bool g_tcCutLogEngaged = false;
static bool g_tcShowReady = false;
static float g_tcBarFrac = -1.f;
static bool g_tcDirty = false;
static bool g_tcNetvarLogged = false;
static DWORD g_tcLogWinAt = 0;
static int g_tcLogWinN = 0;
static int g_tcLogTotal = 0;

// [TongueCut]: 探针日志。只在总开关与 debug_log 同时打开时输出；每秒 ≤20 行、每图 ≤400 行。
// 调用方把 Log 放进 if (TongueCutLogAllow()) 内，关闭时不求值实参。
static bool TongueCutLogAllow() {
	if (!g_optClientTongueCutHud || !DebugLogWanted()) return false;
	const DWORD now = GetTickCount();
	if (!g_tcLogWinAt || (DWORD)(now - g_tcLogWinAt) >= 1000u) {
		g_tcLogWinAt = now;
		g_tcLogWinN = 0;
	}
	if (g_tcLogWinN >= 20 || g_tcLogTotal >= 400) return false;
	++g_tcLogWinN;
	++g_tcLogTotal;
	return true;
}

void TongueCutHudDropResult() {
	g_tcResult = 0;
	g_tcResultUntil = 0;
}

void TongueCutHudClear() {
	memset(g_tcSmokers, 0, sizeof(g_tcSmokers));
	g_tcSmokerCount = 0;
	g_tcScanAt = 0;
	g_tcWeaponHandle = 0;
	g_tcWeaponModel = 0;
	g_tcProfile = -1;
	g_tcWeaponFinal = false;
	g_tcWeaponRetryAt = 0;
	g_tcCueAt = 0;
	g_tcCueUntil = 0;
	g_tcResult = 0;
	g_tcResultUntil = 0;
	g_tcMeleeNow = false;
	g_tcGrabEnt = 0;
	g_tcGrabAt = 0;
	g_tcVictimRelAt = 0;
	g_tcEngageAt = 0;
	g_tcOwnedSince = 0;
	g_tcPulledDone = false;
	g_tcCutAt = 0;
	g_tcCutLogPending = false;
	g_tcShowReady = false;
	g_tcBarFrac = -1.f;
	g_tcDirty = false;
	g_tcNetvarLogged = false;
	g_tcLogTotal = 0;
}

static void TongueCutDropSmokers() {
	if (!g_tcSmokerCount) return;
	memset(g_tcSmokers, 0, sizeof(g_tcSmokers));
	g_tcSmokerCount = 0;
	g_tcScanAt = 0;
}

static bool TongueCutEngaged(DWORD now) {
	return g_tcEngageAt && (DWORD)(now - g_tcEngageAt) <= kTongueCutEngageMs;
}

void ClampTongueCutHud() {
	if (g_tongueCutStyle < 0) g_tongueCutStyle = 0;
	if (g_tongueCutStyle > 1) g_tongueCutStyle = 1;
	if (g_tongueCutAlign < 0) g_tongueCutAlign = 0;
	if (g_tongueCutAlign > 5) g_tongueCutAlign = 5;
	ClampHudAbsCoord(g_tongueCutAbs, &g_tongueCutOffX, &g_tongueCutOffY,
		(g_tongueCutAlign == 4 || g_tongueCutAlign == 5) ? -400 : 0,
		(g_tongueCutAlign == 4 || g_tongueCutAlign == 5) ? 400 : 600);
	g_tongueCutScale = HudClampScale(g_tongueCutScale);
	if (g_tongueCutOffsetMs < -300) g_tongueCutOffsetMs = -300;
	if (g_tongueCutOffsetMs > 300) g_tongueCutOffsetMs = 300;
	if (g_tongueCutFlashMs < 100) g_tongueCutFlashMs = 100;
	if (g_tongueCutFlashMs > 600) g_tongueCutFlashMs = 600;
	if (g_tongueCutAdjSel < 0 || g_tongueCutAdjSel > 2) g_tongueCutAdjSel = 2;
}

void TongueCutHudResetPos() {
	g_tongueCutAbs = false;
	g_tongueCutAlign = 4;
	g_tongueCutOffX = 0;
	g_tongueCutOffY = 300;
}

// 联机补偿：每次计时开始取一次。网络面板 250ms 内采过样就复用它的缓存；
// 否则自己读一次通道 AvgLatency 与 lerp（cvar 指针缓存）。读失败按 0，只剩手动偏移。
static void TongueCutSampleComp() {
	float lerp = 0.f, ping = 0.f;
	const char* src = "off";
	if (g_tongueCutNetComp) {
		const DWORD now = GetTickCount();
		if (g_netGraphHudHaveNet && g_netGraphHudSampleAt && (DWORD)(now - g_netGraphHudSampleAt) <= 250u) {
			lerp = g_netGraphHudLerpMs;
			ping = g_netGraphHudPingMs;
			src = "netgraph";
		} else {
			void* nc = EngNetChanFromClient();
			const float p = nc ? NetGraphHudChanFloat(nc, 10, 0, 0.f, 10.f) : -1.f;
			ping = p > 0.f ? p * 1000.f : 0.f;
			if (!g_tcCvarInterp) g_tcCvarInterp = CvarFind("cl_interp");
			if (!g_tcCvarInterpRatio) g_tcCvarInterpRatio = CvarFind("cl_interp_ratio");
			if (!g_tcCvarUpdateRate) g_tcCvarUpdateRate = CvarFind("cl_updaterate");
			lerp = NetGraphHudLerpMsFrom(g_tcCvarInterp, g_tcCvarInterpRatio, g_tcCvarUpdateRate);
			src = nc ? "self" : "no-netchan";
		}
		if (!(lerp == lerp) || lerp < 0.f || lerp > 1000.f) lerp = 0.f;
		if (!(ping == ping) || ping < 0.f || ping > 1000.f) ping = 0.f;
	}
	g_tcCompLerpMs = lerp;
	g_tcCompPingMs = ping;
	g_tcCompSrc = src;
	g_tcCompSec = (lerp + ping + (float)g_tongueCutOffsetMs) * 0.001f;
}

// 手持近战 → 表内档位（-1 = 不支持）。按武器句柄 + 模型号缓存，换武器才重查；
// 模型名复用队伍 HUD 的 TeamHudFillMeleeStem（knife_t 已归一为 knife）。
static int TongueCutLocalProfile(void* me) {
	if (g_offActiveWeapon < 0 || g_offActiveWeapon > 0x4000) return -1;
	const int* ph = (const int*)((const uint8_t*)me + g_offActiveWeapon);
	if (!PtrCommitted(ph)) return -1;
	const int handle = *ph;
	const int idx = EntIndexFromHandle(handle);
	int model = 0;
	void* wep = idx > 0 ? EntGet(idx) : nullptr;
	if (wep && EntReadable(wep) && g_offModelIndex >= 0 && g_offModelIndex <= 0x4000) {
		const int* pm = (const int*)((const uint8_t*)wep + g_offModelIndex);
		if (PtrCommitted(pm)) model = *pm;
	}
	const DWORD now = GetTickCount();
	if (handle == g_tcWeaponHandle && model == g_tcWeaponModel
		&& (g_tcWeaponFinal || (LONG)(now - g_tcWeaponRetryAt) < 0))
		return g_tcProfile;
	const bool changed = handle != g_tcWeaponHandle || model != g_tcWeaponModel;
	const int prevProfile = g_tcProfile;
	g_tcWeaponHandle = handle;
	g_tcWeaponModel = model;
	g_tcProfile = -1;
	g_tcWeaponFinal = true;
	g_tcWeaponRetryAt = now + 500u;
	char stem[24] = {};
	const char* cn = idx > 0 ? EntNetClassName(idx) : nullptr;
	if (cn && strstr(cn, "Melee")) {
		TeamHudFillMeleeStem(idx, stem, (int)sizeof(stem));
		if (!stem[0]) g_tcWeaponFinal = false; // 模型名暂不可读（换图保护期），500ms 后重试
		for (int i = 0; stem[0] && i < kTongueCutMeleeCount; ++i) {
			if (!_stricmp(stem, kTongueCutProfiles[i].stem)) {
				g_tcProfile = i;
				break;
			}
		}
	}
	if ((changed || g_tcProfile != prevProfile) && TongueCutLogAllow())
		Log("[TongueCut]: weapon idx=%d class=%s model=%d stem=%s profile=%s",
			idx, cn ? cn : "-", model, stem[0] ? stem : "-",
			g_tcProfile >= 0 ? kTongueCutProfiles[g_tcProfile].stem : "unsupported");
	return g_tcProfile;
}

// 倒地 / 被任何特感控住（含已被舌头拉住）都不再计时。
static bool TongueCutLocalControlled(const uint8_t* mb) {
	if (g_offIsIncapacitated >= 0 && g_offIsIncapacitated <= 0x4000) {
		const uint8_t* p = mb + g_offIsIncapacitated;
		if (PtrCommitted(p) && *p) return true;
	}
	const int offs[5] = { g_offTongueOwner, g_offPounceAttacker, g_offJockeyAttacker,
		g_offCarryAttacker, g_offPummelAttacker };
	for (int i = 0; i < 5; ++i) {
		if (offs[i] < 0 || offs[i] > 0x4000) continue;
		const int* h = (const int*)(mb + offs[i]);
		if (PtrCommitted(h) && EntIndexFromHandle(*h) > 0) return true;
	}
	return false;
}

// 被拉：本地 m_tongueOwner 持续有效 500ms 且期间没收到自己砍断的事件。
static void TongueCutTrackPulled(const uint8_t* mb, DWORD now) {
	if (g_offTongueOwner < 0 || g_offTongueOwner > 0x4000) return;
	const int* h = (const int*)(mb + g_offTongueOwner);
	const bool owned = PtrCommitted(h) && EntIndexFromHandle(*h) > 0;
	if (!owned) {
		g_tcOwnedSince = 0;
		g_tcPulledDone = false;
		return;
	}
	if (!g_tcOwnedSince) {
		g_tcOwnedSince = now ? now : 1;
		g_tcPulledDone = false;
		if (TongueCutLogAllow())
			Log("[TongueCut]: tongue owner set engaged=%d cueAgo=%ldms",
				TongueCutEngaged(now) ? 1 : 0, g_tcCueAt ? (long)(LONG)(now - g_tcCueAt) : -1L);
		return;
	}
	if (g_tcPulledDone || (DWORD)(now - g_tcOwnedSince) < kTongueCutPulledMs) return;
	g_tcPulledDone = true;
	if (!g_tongueCutResult || !TongueCutEngaged(now)) return;
	g_tcResult = 2;
	g_tcResultUntil = now + kTongueCutResultMs;
	if (TongueCutLogAllow())
		Log("[TongueCut]: result pulled cueAgo=%ldms", g_tcCueAt ? (long)(LONG)(now - g_tcCueAt) : -1L);
}

// HandleEvent（tongue_pull_stopped）里调用：只写标记，不写日志。
void TongueCutHudOnPullStopped(void* ev) {
	if (!g_optClientTongueCutHud || !ev) return;
	const int victim = EvInt(ev, "victim");
	if (victim <= 0 || EngPlayerForUserID(victim) != EngLocal()) return;
	const DWORD now = GetTickCount();
	g_tcVictimRelAt = now ? now : 1; // 舌头碰到过本地：本轮不再判「躲开了」
	if (EvInt(ev, "release_type") != 4) return;
	const int uid = EvInt(ev, "userid");
	if (uid <= 0 || uid != victim) return;
	g_tcCutAt = now ? now : 1;
	g_tcPulledDone = true;
	g_tcCutLogEngaged = TongueCutEngaged(now);
	g_tcCutLogPending = true;
	if (g_tongueCutResult && g_tcCutLogEngaged) {
		g_tcResult = 1;
		g_tcResultUntil = now + kTongueCutResultMs;
	}
}

// HandleEvent（tongue_grab）里调用：记下哪只 Smoker 抓到了人（任意受害者），只写标记。
void TongueCutHudOnGrab(void* ev) {
	if (!g_optClientTongueCutHud || !ev) return;
	const int uid = EvInt(ev, "userid");
	if (uid <= 0) return;
	const DWORD now = GetTickCount();
	g_tcGrabEnt = EngPlayerForUserID(uid);
	g_tcGrabAt = now ? now : 1;
}

static void TongueCutRefreshSmokers(DWORD now) {
	if (g_tcScanAt && (DWORD)(now - g_tcScanAt) < kTongueCutScanMs) return;
	g_tcScanAt = now ? now : 1;
	TongueCutSmoker next[kTongueCutMaxSmokers];
	memset(next, 0, sizeof(next));
	int n = 0;
	for (int i = 1; i <= 32 && n < kTongueCutMaxSmokers; ++i) {
		void* e = EntGet(i);
		if (!SilentSiPlayerSpanReadable(e)) continue;
		const uint8_t* b = (const uint8_t*)e;
		if (*(const int*)(b + g_offTeam) != 3 || *(b + g_offLifeState) != 0
			|| *(const int*)(b + g_offZombieClass) != 1 || *(b + g_offIsGhost) != 0)
			continue;
		const TongueCutSmoker* keep = nullptr;
		for (int k = 0; k < g_tcSmokerCount; ++k) {
			if (g_tcSmokers[k].ent == i && g_tcSmokers[k].entPtr == e) {
				keep = &g_tcSmokers[k];
				break;
			}
		}
		if (keep) {
			next[n] = *keep;
		} else {
			next[n].ent = i;
			next[n].entPtr = e;
			next[n].abilityIdx = -1;
			next[n].lastPotentialRaw = kTongueCutUnknownRaw;
			next[n].lastState = -999;
			next[n].cueCt = -1.f;
			if (TongueCutLogAllow()) Log("[TongueCut]: track smoker ent=%d", i);
		}
		++n;
	}
	memcpy(g_tcSmokers, next, sizeof(next));
	g_tcSmokerCount = n;
}

static void TongueCutFire(TongueCutSmoker& s, const char* why, float ct, DWORD now) {
	s.trial = false;
	s.ready = false;
	s.flowAt = now ? now : 1;
	g_tcCueAt = now ? now : 1;
	g_tcCueUntil = now + (DWORD)g_tongueCutFlashMs;
	g_tcEngageAt = g_tcCueAt;
	if (TongueCutLogAllow())
		Log("[TongueCut]: cue fired ent=%d why=%s branch=%s ct=%.3f planned=%.3f eta=%.3f dist=%.0f",
			s.ent, why, kTongueCutBranchName[s.branch & 3], ct, s.cueCt, s.eta, s.dist);
}

static void TongueCutStartTrial(TongueCutSmoker& s, float gestStart, float dist, int profile, float ct, DWORD now) {
	TongueCutSampleComp();
	const TongueCutProfile& p = kTongueCutProfiles[profile];
	// m_NetGestureStartTime 与客户端 curtime 同一时间轴；异常值退回“看到手势的时刻”。
	const bool startOk = gestStart > 0.f && gestStart <= ct + 1.0f && gestStart >= ct - 2.0f;
	const float base = startOk ? gestStart : ct;
	s.trial = true;
	s.ready = true;
	s.flowAt = now ? now : 1;
	s.profile = profile;
	s.trialCt = ct;
	s.dist = dist;
	s.lastTipDist = -1.f;
	s.lastTipCt = -1.f;
	s.smoothSpeed = -1.f;
	s.eta = -1.f;
	if (dist <= kTongueCutCloseRange) {
		float frac = dist / kTongueCutCloseRange;
		if (frac < 0.f) frac = 0.f;
		if (frac > 1.f) frac = 1.f;
		s.branch = kTongueCutBranchClose;
		s.cueCt = base + p.closeMin + (p.closeMax - p.closeMin) * frac - g_tcCompSec;
		s.cueExact = true;
	} else if (dist <= kTongueCutFarRange) {
		float fly = dist / kTongueCutFarSpeed - kTongueCutMediumEta;
		if (fly < 0.f) fly = 0.f;
		s.branch = kTongueCutBranchMedium;
		s.cueCt = base + kTongueCutPrepEstimate + fly - g_tcCompSec;
		s.cueExact = false;
	} else {
		float fly = dist / kTongueCutFarSpeed - p.farLead;
		if (fly < 0.f) fly = 0.f;
		s.branch = kTongueCutBranchFar;
		s.cueCt = base + kTongueCutPrepEstimate + fly - g_tcCompSec;
		s.cueExact = false;
	}
	g_tcEngageAt = now ? now : 1;
	if (TongueCutLogAllow())
		Log("[TongueCut]: trial start ent=%d branch=%s dist=%.0f melee=%s gestStart=%.3f ct=%.3f startOk=%d comp=%.0fms(lerp=%.1f ping=%.1f offset=%d src=%s) cue=%.3f exact=%d",
			s.ent, kTongueCutBranchName[s.branch], dist, p.stem, gestStart, ct, startOk ? 1 : 0,
			g_tcCompSec * 1000.f, g_tcCompLerpMs, g_tcCompPingMs, g_tongueCutOffsetMs, g_tcCompSrc,
			s.cueCt, s.cueExact ? 1 : 0);
}

static void TongueCutDodgeVoid(TongueCutSmoker& s, const char* why, DWORD now) {
	s.dodgeArmed = false;
	if (TongueCutLogAllow())
		Log("[TongueCut]: dodge void ent=%d why=%s after=%lums", s.ent, why, (unsigned long)(now - s.launchTick));
}

// 「躲开了」宁缺毋滥：吐舌（0→2）时以本地为目标且属于本轮，之后
//   任一：看到 ATTACHED(3) / 本地 m_tongueOwner 有效 / 该 Smoker 的 tongue_grab 事件 /
//   受害者为本地的 tongue_pull_stopped / 改瞄别人 / 超时 → 作废，不显示；
//   只有状态回到 IN_MOUTH(0) 且距吐出 150..3000ms 才报「躲开了」。Smoker 中途死亡/消失 = 不报。
static void TongueCutEvalDodge(TongueCutSmoker& s, int state, int potIdx, int local, DWORD now) {
	const DWORD age = now - s.launchTick;
	if (state == kTongueStateAttached) { TongueCutDodgeVoid(s, "attached", now); return; }
	if (g_tcOwnedSince) { TongueCutDodgeVoid(s, "tongue-owner", now); return; }
	if (g_tcGrabAt && g_tcGrabEnt == s.ent && (LONG)(g_tcGrabAt - s.launchTick) >= 0) {
		TongueCutDodgeVoid(s, "grab-event", now);
		return;
	}
	if (g_tcVictimRelAt && (LONG)(g_tcVictimRelAt - s.launchTick) >= 0) {
		TongueCutDodgeVoid(s, "release-event", now);
		return;
	}
	if (potIdx > 0 && potIdx != local) { TongueCutDodgeVoid(s, "retarget", now); return; }
	if (age > kTongueCutDodgeMaxMs) { TongueCutDodgeVoid(s, "timeout", now); return; }
	if (state != kTongueStateInMouth || s.lastState == kTongueStateInMouth) return;
	if (age < kTongueCutDodgeMinMs) { TongueCutDodgeVoid(s, "too-fast", now); return; }
	s.dodgeArmed = false;
	const bool show = g_tongueCutResult && TongueCutEngaged(now);
	if (show) {
		g_tcResult = 3;
		g_tcResultUntil = now + kTongueCutResultMs;
	}
	if (TongueCutLogAllow())
		Log("[TongueCut]: result dodged ent=%d after=%lums from=%d shown=%d", s.ent, (unsigned long)age, s.lastState, show ? 1 : 0);
}

static void TongueCutStepSmoker(TongueCutSmoker& s, int local, const float* eye, float ct, int profile, DWORD now) {
	void* e = EntGet(s.ent);
	if (e != s.entPtr || !SilentSiPlayerSpanReadable(e)) {
		s.ent = 0;
		return;
	}
	const uint8_t* b = (const uint8_t*)e;
	if (*(const int*)(b + g_offTeam) != 3 || *(b + g_offLifeState) != 0
		|| *(const int*)(b + g_offZombieClass) != 1) {
		s.ent = 0;
		return;
	}
	// 与 WorldNoticeReadAttackLeap 相同：m_customAbility 句柄 → 技能实体（这里是 CTongue）。
	const int* abHandle = (const int*)(b + g_offCustomAbility);
	if (!PtrCommitted(abHandle)) return;
	const int abIdx = EntIndexFromHandle(*abHandle);
	if (abIdx != s.abilityIdx) {
		s.abilityIdx = abIdx;
		const char* cn = abIdx > 0 ? EntNetClassName(abIdx) : nullptr;
		s.abilityOk = cn && !strcmp(cn, "CTongue");
		if (TongueCutLogAllow())
			Log("[TongueCut]: smoker ent=%d ability idx=%d class=%s ok=%d", s.ent, abIdx, cn ? cn : "-", s.abilityOk ? 1 : 0);
	}
	void* ab = s.abilityOk ? EntGet(abIdx) : nullptr;
	if (!ab || !EntReadable(ab)) {
		s.trial = false;
		s.ready = false;
		return;
	}
	const uint8_t* ap = (const uint8_t*)ab;
	const int* pPot = (const int*)(ap + g_offTonguePotentialTarget);
	const int* pState = (const int*)(ap + g_offTongueStateNv);
	if (!PtrCommitted(pPot) || !PtrCommitted(pState)) return;
	const int raw = *pPot;
	const int state = *pState;
	const int potIdx = EntIndexFromHandle(raw);
	const bool targetsMe = potIdx > 0 && potIdx == local;
	if (targetsMe) {
		s.meSeen = true;
		s.lastMeCt = ct;
	}

	float sEye[3];
	const float* o = (const float*)(b + g_offOrigin);
	sEye[0] = o[0]; sEye[1] = o[1]; sEye[2] = o[2];
	if (g_offViewOffset >= 0 && g_offViewOffset <= 0x4000) {
		const float* vo = (const float*)(b + g_offViewOffset);
		if (PtrCommitted(vo) && PtrCommitted(vo + 2)) {
			sEye[0] += vo[0]; sEye[1] += vo[1]; sEye[2] += vo[2];
		}
	}
	const float dx = sEye[0] - eye[0], dy = sEye[1] - eye[1], dz = sEye[2] - eye[2];
	const float dist = sqrtf(dx * dx + dy * dy + dz * dz);
	s.dist = dist;

	// 被瞄准（准备态）
	if (raw != s.lastPotentialRaw) {
		const bool first = s.lastPotentialRaw == kTongueCutUnknownRaw;
		if (TongueCutLogAllow())
			Log("[TongueCut]: potential ent=%d raw=0x%08X idx=%d local=%d me=%d state=%d dist=%.0f ct=%.3f",
				s.ent, (unsigned)raw, potIdx, local, targetsMe ? 1 : 0, state, dist, ct);
		if ((first || !s.targetsMe) && targetsMe && state == 0) {
			s.ready = true;
			g_tcEngageAt = now ? now : 1;
		}
		if (s.targetsMe && !targetsMe && !s.trial) s.ready = false;
		if (s.trial && potIdx > 0 && potIdx != local) {
			s.trial = false;
			s.ready = false;
			if (TongueCutLogAllow()) Log("[TongueCut]: trial cancel ent=%d retarget=%d", s.ent, potIdx);
		}
		s.lastPotentialRaw = raw;
		s.targetsMe = targetsMe;
	}

	// 预备吐舌手势：7 个手势槽任一变成 749（或 749 的开始时间变化）即开始一次计时。
	if (g_offNetGestureActivity >= 0 && g_offNetGestureActivity <= 0x4000
		&& g_offNetGestureStartTime >= 0 && g_offNetGestureStartTime <= 0x4000) {
		const int* acts = (const int*)(b + g_offNetGestureActivity);
		const float* starts = (const float*)(b + g_offNetGestureStartTime);
		if (PtrCommitted(acts) && PtrCommitted(acts + 6) && PtrCommitted(starts) && PtrCommitted(starts + 6)) {
			bool started = false;
			for (int i = 0; i < 7; ++i) {
				const int act = acts[i];
				const float st = starts[i];
				if (!s.primed) {
					s.gestAct[i] = act;
					s.gestStart[i] = st;
					if (act == kTongueCutPrepareAct && targetsMe && !s.trial && !started
						&& st > 0.f && ct - st >= -0.5f && ct - st < 0.3f) {
						TongueCutStartTrial(s, st, dist, profile, ct, now);
						started = true;
					}
					continue;
				}
				if (act == s.gestAct[i] && st == s.gestStart[i]) continue;
				const int oldAct = s.gestAct[i];
				const float oldSt = s.gestStart[i];
				s.gestAct[i] = act;
				s.gestStart[i] = st;
				if ((act == kTongueCutPrepareAct || oldAct == kTongueCutPrepareAct || targetsMe) && TongueCutLogAllow())
					Log("[TongueCut]: gesture ent=%d slot=%d act=%d->%d start=%.3f ct=%.3f me=%d",
						s.ent, i, oldAct, act, st, ct, targetsMe ? 1 : 0);
				if (act == kTongueCutPrepareAct && (oldAct != kTongueCutPrepareAct || oldSt != st)
					&& targetsMe && !started) {
					TongueCutStartTrial(s, st, dist, profile, ct, now);
					started = true;
				}
			}
			s.primed = true;
			if (started && TongueCutLogAllow())
				Log("[TongueCut]: gesture slots ent=%d act=%d,%d,%d,%d,%d,%d,%d",
					s.ent, s.gestAct[0], s.gestAct[1], s.gestAct[2], s.gestAct[3],
					s.gestAct[4], s.gestAct[5], s.gestAct[6]);
		}
	}

	// 近距：到点（舌头仍未发射）提示
	if (s.trial && s.branch == kTongueCutBranchClose && s.cueCt >= 0.f && ct >= s.cueCt && state == 0)
		TongueCutFire(s, "close", ct, now);

	// 舌头发射
	if (state != s.lastState && TongueCutLogAllow())
		Log("[TongueCut]: state ent=%d %d->%d dist=%.0f ct=%.3f me=%d", s.ent, s.lastState, state, dist, ct, targetsMe ? 1 : 0);
	if (state == 2 && s.lastState != 2) {
		if (s.trial && s.branch == kTongueCutBranchClose)
			TongueCutFire(s, "close-launch", ct, now); // 近距兜底：发射了还没到点，立刻提示
		const bool aimedMe = targetsMe || (s.meSeen && ct - s.lastMeCt >= 0.f && ct - s.lastMeCt <= kTongueCutAimGraceSec);
		const bool inFlow = s.flowAt && (DWORD)(now - s.flowAt) <= kTongueCutFlowMs;
		if (aimedMe && inFlow && !g_tcOwnedSince) {
			s.dodgeArmed = true;
			s.launchTick = now ? now : 1;
			if (TongueCutLogAllow()) Log("[TongueCut]: dodge armed ent=%d dist=%.0f ct=%.3f", s.ent, dist, ct);
		}
		s.lastTipDist = -1.f;
		s.lastTipCt = -1.f;
		s.smoothSpeed = -1.f;
		s.eta = -1.f;
		if (s.trial && s.branch == kTongueCutBranchFar) {
			float delay = dist / kTongueCutFarSpeed - kTongueCutProfiles[s.profile].farLead;
			if (delay < 0.f) delay = 0.f;
			s.cueCt = ct + delay - g_tcCompSec;
			s.cueExact = true;
		}
	}

	// 远距：发射时刻 + 距离/1000 − 提前量
	if (s.trial && s.branch == kTongueCutBranchFar && s.cueExact && ct >= s.cueCt && state == 2)
		TongueCutFire(s, "far", ct, now);

	// 舌尖跟踪（中距 ETA，0.7/0.3 平滑）
	if (state == 2 && g_offTongueTipPos >= 0 && g_offTongueTipPos <= 0x4000) {
		const float* tip = (const float*)(ap + g_offTongueTipPos);
		if (PtrCommitted(tip) && PtrCommitted(tip + 2)) {
			const float tx = tip[0] - eye[0], ty = tip[1] - eye[1], tz = tip[2] - eye[2];
			const float tipDist = sqrtf(tx * tx + ty * ty + tz * tz);
			if (s.lastTipDist >= 0.f && s.lastTipCt >= 0.f) {
				const float dt = ct - s.lastTipCt;
				if (dt > 0.f) {
					const float speed = (s.lastTipDist - tipDist) / dt;
					if (speed > 0.f && speed < 3000.f)
						s.smoothSpeed = s.smoothSpeed < 0.f ? speed : s.smoothSpeed * 0.70f + speed * 0.30f;
				}
			}
			if (s.smoothSpeed > 1.f) s.eta = tipDist / s.smoothSpeed;
			// 舌尖位置可能按 tick 跳变：只在数值真的变化时更新采样点
			if (tipDist != s.lastTipDist) {
				s.lastTipDist = tipDist;
				s.lastTipCt = ct;
			}
			if (s.trial && s.branch == kTongueCutBranchMedium && s.eta > 0.f) {
				s.cueCt = ct + (s.eta - kTongueCutMediumEta) - g_tcCompSec;
				s.cueExact = true;
				if (s.eta <= kTongueCutMediumEta + g_tcCompSec)
					TongueCutFire(s, "medium", ct, now);
			}
			if (targetsMe && (!s.tipLogAt || (DWORD)(now - s.tipLogAt) >= 100u) && TongueCutLogAllow()) {
				s.tipLogAt = now ? now : 1;
				Log("[TongueCut]: tip ent=%d dist=%.0f speed=%.0f eta=%.3f ct=%.3f", s.ent, tipDist, s.smoothSpeed, s.eta, ct);
			}
		}
	}
	if (s.dodgeArmed) TongueCutEvalDodge(s, state, potIdx, local, now);
	s.lastState = state;

	if (s.trial && ct - s.trialCt > kTongueCutTrialTimeout) {
		s.trial = false;
		s.ready = false;
		if (TongueCutLogAllow()) Log("[TongueCut]: trial timeout ent=%d branch=%s", s.ent, kTongueCutBranchName[s.branch & 3]);
	}
}

static void TongueCutHudTick(DWORD now) {
	g_tcShowReady = false;
	g_tcBarFrac = -1.f;
	if (!g_tcNetvarLogged && TongueCutLogAllow()) { // 等 debug_log 打开后才记一次
		g_tcNetvarLogged = true;
		Log("[TongueCut]: netvars potentialTarget=0x%X tongueState=0x%X tipPosition=0x%X "
			"gestureAct=0x%X gestureStart=0x%X customAbility=0x%X tongueOwner=0x%X prepareAct=%d",
			g_offTonguePotentialTarget, g_offTongueStateNv, g_offTongueTipPos,
			g_offNetGestureActivity, g_offNetGestureStartTime, g_offCustomAbility, g_offTongueOwner,
			kTongueCutPrepareAct);
	}
	if (g_tcCutLogPending) {
		g_tcCutLogPending = false;
		if (TongueCutLogAllow())
			Log("[TongueCut]: result cut engaged=%d cueAgo=%ldms", g_tcCutLogEngaged ? 1 : 0,
				g_tcCueAt ? (long)(LONG)(g_tcCutAt - g_tcCueAt) : -1L);
	}
	if (g_offTonguePotentialTarget < 0 || g_offTonguePotentialTarget > 0x4000
		|| g_offTongueStateNv < 0 || g_offTongueStateNv > 0x4000
		|| g_offCustomAbility < 0 || g_offCustomAbility > 0x4000
		|| g_offTeam < 0 || g_offTeam > 0x4000 || g_offLifeState < 0 || g_offLifeState > 0x4000
		|| g_offZombieClass < 0 || g_offZombieClass > 0x4000 || g_offIsGhost < 0 || g_offIsGhost > 0x4000
		|| g_offOrigin < 0 || g_offOrigin > 0x4000)
		return;
	const int local = EngLocal();
	void* me = local > 0 ? EntGet(local) : nullptr;
	if (!SilentSiPlayerSpanReadable(me)) {
		TongueCutDropSmokers();
		return;
	}
	const uint8_t* mb = (const uint8_t*)me;
	if (*(const int*)(mb + g_offTeam) != 2 || *(mb + g_offLifeState) != 0) {
		TongueCutDropSmokers();
		g_tcOwnedSince = 0;
		return;
	}
	g_tcDirty = true;
	TongueCutTrackPulled(mb, now);
	if (TongueCutLocalControlled(mb)) {
		TongueCutDropSmokers();
		return;
	}
	// 不看武器都进入流程；手持表内近战用其时间档，否则用 lock 档。文字每帧按手持武器切换。
	const int heldProfile = TongueCutLocalProfile(me);
	g_tcMeleeNow = heldProfile >= 0;
	const int profile = g_tcMeleeNow ? heldProfile : kTongueCutLockProfile;
	float eye[3];
	if (!LocalEyePos(eye)) return;
	const float ct = EngClientCurTime();
	TongueCutRefreshSmokers(now);
	bool haveTrial = false, anyReady = false;
	float bestCue = 0.f, bestFrac = -1.f;
	for (int k = 0; k < g_tcSmokerCount; ++k) {
		TongueCutSmoker& s = g_tcSmokers[k];
		if (!s.ent) continue;
		TongueCutStepSmoker(s, local, eye, ct, profile, now);
		if (!s.ent) continue;
		if (s.trial) {
			const float span = s.cueCt - s.trialCt;
			float frac = span > 0.001f ? (s.cueCt - ct) / span : 0.f;
			if (frac < 0.f) frac = 0.f;
			if (frac > 1.f) frac = 1.f;
			if (!haveTrial || s.cueCt < bestCue) { // 多只 Smoker：取提示时刻最早的
				bestCue = s.cueCt;
				bestFrac = frac;
				haveTrial = true;
			}
		} else if (s.ready && s.targetsMe) {
			anyReady = true;
		}
	}
	if (haveTrial) {
		g_tcShowReady = true;
		g_tcBarFrac = bestFrac;
	} else if (anyReady) {
		g_tcShowReady = true;
		g_tcBarFrac = 1.f;
	}
}

static void TongueCutDrawOutlined(unsigned long font, int x, int y, int o, COLORREF edge, COLORREF core, const wchar_t* text) {
	static const int kDir[8][2] = { {-1,-1}, {0,-1}, {1,-1}, {-1,0}, {1,0}, {-1,1}, {0,1}, {1,1} };
	for (int i = 0; i < 8; ++i)
		SurfTextAt(font, x + kDir[i][0] * o, y + kDir[i][1] * o, edge, text);
	SurfTextAt(font, x, y, core, text);
}

static void TongueCutHudDraw(DWORD now, bool preview) {
	int phase = 0; // 1 准备 2 砍！ 3 结果
	float frac = -1.f;
	int result = 0;
	DWORD cueAge = 0;
	bool melee = g_tcMeleeNow;
	if (g_optClientTongueCutHud) {
		if (g_tcCueUntil && (LONG)(now - g_tcCueUntil) < 0) {
			phase = 2;
			cueAge = now - g_tcCueAt;
		} else if (g_tongueCutResult && g_tcResult && g_tcResultUntil && (LONG)(now - g_tcResultUntil) < 0) {
			phase = 3;
			result = g_tcResult;
		} else if (g_tongueCutReady && g_tcShowReady) {
			phase = 1;
			frac = g_tcBarFrac;
		}
	}
	if (!phase && preview) {
		const DWORD flash = (DWORD)g_tongueCutFlashMs;
		const DWORD cycle = 1500u + flash + kTongueCutResultMs;
		const DWORD t = now % cycle;
		const DWORD demo = (now / cycle) % 3u; // 预览轮换：近战+砍断 / 其它武器+躲开了 / 其它武器+被拉
		melee = demo == 0;
		if (t < 1500u) {
			phase = g_tongueCutReady ? 1 : 0;
			frac = 1.f - (float)t / 1500.f;
		} else if (t < 1500u + flash) {
			phase = 2;
			cueAge = t - 1500u;
		} else if (g_tongueCutResult) {
			phase = 3;
			result = demo == 0 ? 1 : (demo == 1 ? 3 : 2);
		}
	}
	if (!phase || !MenuEnsureSurf()) return;
	SurfEnsureHudFont();
	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh)) return;
	ClampTongueCutHud();
	const int sc = HudClampScale(g_tongueCutScale);
	const int panelW = HudScalePx(170, sc);
	const int panelH = HudScalePx(76, sc);
	int x = 0, y = 0;
	HudFinalizePos(&g_tongueCutAbs, &g_tongueCutOffX, &g_tongueCutOffY, g_tongueCutAlign, sw, sh, panelW, panelH, &x, &y);
	const int cx = x + panelW / 2;
	if (phase == 1) {
		const COLORREF amber = RGB(222, 158, 52); // 偏暗的琥珀色 = 准备态
		int labelBottom = y;
		if (g_tongueCutStyle) {
			SilentSiDrawWarningIcon(1, false, cx, y + HudScalePx(22, sc), sc, 170, amber);
			const unsigned long f = HudAcquireLayoutFont(HudScalePx(14, sc), tcFontLabelSmSlot, 800);
			if (f) {
				const int w = SurfTextWFont(f, L"SMOKER");
				SurfTextAt(f, cx - w / 2, y + HudScalePx(46, sc), amber, L"SMOKER");
			}
			labelBottom = y + HudScalePx(62, sc);
		} else {
			unsigned long f = HudAcquireLayoutFont(HudScalePx(22, sc), tcFontLabelSlot, 800);
			if (!f) f = g_hudFont;
			if (f) {
				const wchar_t* t = melee ? L">>>SMOKER<<<" : UiText(UiId::TongueCutLockLabel, L"舌头锁定");
				const int w = SurfTextWFont(f, t);
				SurfTextAt(f, cx - w / 2, y + HudScalePx(10, sc), amber, t);
			}
			labelBottom = y + HudScalePx(38, sc);
		}
		if (frac >= 0.f) {
			const int bw = HudScalePx(128, sc);
			int bh = HudScalePx(4, sc);
			if (bh < 2) bh = 2;
			const int bx = cx - bw / 2;
			const int by = labelBottom + HudScalePx(4, sc);
			float fr = frac;
			if (fr > 1.f) fr = 1.f;
			if (fr < 0.f) fr = 0.f;
			SurfColor(0, 0, 0, 130);
			SurfFill(bx - 1, by - 1, bx + bw + 1, by + bh + 1);
			const int fillW = (int)((float)bw * fr + 0.5f);
			if (fillW > 0) {
				SurfColor(255, 178, 50, 215);
				SurfFill(bx, by, bx + fillW, by + bh);
			}
		}
		return;
	}
	if (phase == 2) {
		const bool pop = cueAge < 70u; // 放大后回弹
		const unsigned long f = pop
			? HudAcquireLayoutFont(HudScalePx(62, sc), tcFontCueBigSlot, 900)
			: HudAcquireLayoutFont(HudScalePx(50, sc), tcFontCueSlot, 900);
		if (!f) return;
		const int px = pop ? tcFontCueBigSlot.linePx : tcFontCueSlot.linePx;
		const wchar_t* t = melee ? UiText(UiId::TongueCutCue, L"砍！") : UiText(UiId::TongueCutDodgeCue, L"躲！");
		const int w = SurfTextWFont(f, t);
		const COLORREF core = ((cueAge / 60u) & 1u) ? RGB(255, 236, 140) : RGB(255, 255, 255); // 闪烁
		TongueCutDrawOutlined(f, cx - w / 2, y + panelH / 2 - px / 2, HudScalePx(2, sc), RGB(215, 28, 28), core, t);
		return;
	}
	const unsigned long f = HudAcquireLayoutFont(HudScalePx(30, sc), tcFontResultSlot, 900);
	if (!f) return;
	const wchar_t* t = result == 1 ? UiText(UiId::TongueCutResultCut, L"砍断")
		: result == 3 ? UiText(UiId::TongueCutResultDodged, L"躲开了")
		: UiText(UiId::TongueCutResultPulled, L"被拉");
	const COLORREF c = result == 2 ? RGB(242, 72, 60) : RGB(86, 232, 112);
	const int w = SurfTextWFont(f, t);
	TongueCutDrawOutlined(f, cx - w / 2, y + panelH / 2 - tcFontResultSlot.linePx / 2, 1, RGB(0, 0, 0), c, t);
}

// Paint 入口。调用点已判 g_optClientTongueCutHud || 预览页，关闭时不进来。
void TongueCutHudPaint() {
	const bool preview = HudMenuPage(kMenuPageTongueCutHud);
	if (!g_optClientTongueCutHud && !preview) return;
	const DWORD now = GetTickCount();
	if (g_optClientTongueCutHud && SkeetoFeaturesOn() && g_engine && g_entlist && EngInGame() && !EngDrawingLoading())
		TongueCutHudTick(now);
	else if (g_tcDirty)
		TongueCutHudClear();
	TongueCutHudDraw(now, preview);
}

void TongueCutSettingsResetDefaults() {
	g_optClientTongueCutHud = false;
	g_tongueCutStyle = 0;
	g_tongueCutAbs = false;
	g_tongueCutAlign = 4;
	g_tongueCutOffX = 0;
	g_tongueCutOffY = 300;
	g_tongueCutScale = 100;
	g_tongueCutReady = true;
	g_tongueCutResult = true;
	g_tongueCutNetComp = true;
	g_tongueCutOffsetMs = 0;
	g_tongueCutFlashMs = 250;
}

static void TongueCutSettingsSave(FILE* f) {
	if (!f) return;
	fprintf(f, "client_tongue_cut_hud=%d\n", g_optClientTongueCutHud ? 1 : 0);
	fprintf(f, "tongue_cut_hud_style=%d\ntongue_cut_hud_abs=%d\ntongue_cut_hud_align=%d\n",
		g_tongueCutStyle, g_tongueCutAbs ? 1 : 0, g_tongueCutAlign);
	fprintf(f, "tongue_cut_hud_off_x=%d\ntongue_cut_hud_off_y=%d\ntongue_cut_hud_scale=%d\n",
		g_tongueCutOffX, g_tongueCutOffY, g_tongueCutScale);
	fprintf(f, "tongue_cut_ready=%d\ntongue_cut_result=%d\ntongue_cut_net_comp=%d\n",
		g_tongueCutReady ? 1 : 0, g_tongueCutResult ? 1 : 0, g_tongueCutNetComp ? 1 : 0);
	fprintf(f, "tongue_cut_offset_ms=%d\ntongue_cut_flash_ms=%d\n", g_tongueCutOffsetMs, g_tongueCutFlashMs);
}
static void TongueCutSettingsLoad(const char* key, const char* value) {
	if (!key || !value) return;
	int v = 0;
	if (!_stricmp(key, "client_tongue_cut_hud") && sscanf(value, "%d", &v) == 1)
		g_optClientTongueCutHud = v != 0;
	else if (!_stricmp(key, "tongue_cut_hud_style") && sscanf(value, "%d", &v) == 1)
		g_tongueCutStyle = v;
	else if (!_stricmp(key, "tongue_cut_hud_abs") && sscanf(value, "%d", &v) == 1)
		g_tongueCutAbs = v != 0;
	else if (!_stricmp(key, "tongue_cut_hud_align") && sscanf(value, "%d", &v) == 1)
		g_tongueCutAlign = v;
	else if (!_stricmp(key, "tongue_cut_hud_off_x") && sscanf(value, "%d", &v) == 1)
		g_tongueCutOffX = v;
	else if (!_stricmp(key, "tongue_cut_hud_off_y") && sscanf(value, "%d", &v) == 1)
		g_tongueCutOffY = v;
	else if (!_stricmp(key, "tongue_cut_hud_scale") && sscanf(value, "%d", &v) == 1)
		g_tongueCutScale = v;
	else if (!_stricmp(key, "tongue_cut_ready") && sscanf(value, "%d", &v) == 1)
		g_tongueCutReady = v != 0;
	else if (!_stricmp(key, "tongue_cut_result") && sscanf(value, "%d", &v) == 1)
		g_tongueCutResult = v != 0;
	else if (!_stricmp(key, "tongue_cut_net_comp") && sscanf(value, "%d", &v) == 1)
		g_tongueCutNetComp = v != 0;
	else if (!_stricmp(key, "tongue_cut_offset_ms") && sscanf(value, "%d", &v) == 1)
		g_tongueCutOffsetMs = v;
	else if (!_stricmp(key, "tongue_cut_flash_ms") && sscanf(value, "%d", &v) == 1)
		g_tongueCutFlashMs = v;
}
struct TongueCutSettingsReg {
	TongueCutSettingsReg() {
		SkeetoSettingsRegister({ "tongue_cut", &TongueCutSettingsSave, &TongueCutSettingsLoad, &TongueCutSettingsResetDefaults });
	}
};
static TongueCutSettingsReg g_tongueCutSettingsReg;
