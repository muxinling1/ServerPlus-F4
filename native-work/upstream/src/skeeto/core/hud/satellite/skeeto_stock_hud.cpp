#include "hud/satellite/skeeto_stock_hud.h"
#include "hud/signal/skeeto_signal_hud.h"

#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"
#include "settings/skeeto_settings_registry.h"
#include "tab/skeeto_tab_avatar.h"

#include <cstdio>
#include <cstring>

extern int g_offHideHUD;
bool TeamWorldNamesReady();

static StockHudOptions g_stockHud{};
// Paint-only override. Never serialize a temporary HUD replacement.
static bool g_signalPanels = false, g_signalWeapon = false;
static bool HideTeam() { return g_stockHud.team || g_signalPanels; }
static bool HideWeapon() { return g_stockHud.weapon || g_signalWeapon; }
static bool g_hudHideLoadHadParts = false;

static constexpr int kHideHudStrip =
	(1 << 0) | (1 << 1) | (1 << 3) | (1 << 4) | (1 << 5) | (1 << 6) |
	(1 << 9) | (1 << 10) | (1 << 11);
static int g_hideHudSaved = 0;
static bool g_hideHudPinned = false;
static bool g_hideHudDidStrip = false;
static bool g_hideHudLogged = false;
static void* g_hideHudVar = nullptr;
static constexpr int kHudVguiKindTargetId = 7;
static constexpr int kHudVguiKindTeam = 1;
static constexpr int kHudVguiKindWep = 2;
static constexpr int kHudVguiKindPickup = 3;
static constexpr int kHudVguiKindScript = 4;
static constexpr int kHudVguiKindProgress = 5;
static constexpr int kHudVguiKindTips = 6;
static constexpr int kHudVguiSearchMaxTries = 4;
static constexpr DWORD kHudVguiSearchGapMs = 2000;
static constexpr int kHudVguiVisitBudget = 384;

static void HudHidePokeCvar(int v) {
	if (!g_hideHudVar)
		g_hideHudVar = CvarFind("hidehud");
	if (!g_hideHudVar) return;
	char buf[16]{};
	snprintf(buf, sizeof(buf), "%d", v);
	CvarWriteValue("hidehud", buf);
}

static void HudHideStripLocalBits() {
	if (g_offHideHUD < 0 || g_offHideHUD > 0x4000) return;
	if (!g_entlist || !g_engine) return;
	const int local = EngLocal();
	if (local <= 0) return;
	void* me = EntGet(local);
	if (!EntReadable(me)) return;
	int* p = (int*)((uint8_t*)me + g_offHideHUD);
	if (!PtrCommitted(p)) return;
	const int cur = *p;
	const int next = cur & ~kHideHudStrip;
	if (next == cur) return;
	*p = next;
	if (!g_hideHudLogged)
		Log("hud hide strip m_iHideHUD %d->%d off=%d", cur, next, g_offHideHUD);
}

static void HudHideStripOnce() {
	if (g_hideHudDidStrip) return;
	HudHideStripLocalBits();
	g_hideHudDidStrip = true;
}

static void HudHideRestore() {
	if (g_hideHudPinned) {
		HudHidePokeCvar(g_hideHudSaved);
		g_hideHudPinned = false;
	}
}

static void HudHideSyncMaster() {
	g_stockHud.master = g_stockHud.team || g_stockHud.weapon || g_stockHud.pickup
		|| g_stockHud.progress || g_stockHud.tips;
}

static HudVguiBag g_hvTeam{}, g_hvWep{}, g_hvPickup{}, g_hvScript{};
static HudVguiBag g_hvProgress{}, g_hvTips{}, g_hvTargetId{};
HudVguiBag g_hvDmgRecord{};
int g_killFeedRecordTries = 0;
DWORD g_killFeedRecordSearchAt = 0;
bool g_killFeedRecordGaveUp = false;
static DWORD g_hvSearchAt = 0;
static int g_hvSearchTries = 0;
static bool g_hvSearchGaveUpLog = false;
static bool g_hvLoggedKids = false;
static bool g_hvLoggedFound = false;
static bool g_hvUnparkScanned = false;
static bool g_hvRepairNeeded = false;
static DWORD g_hvFaultRetryAt = 0;
static constexpr int kHudVguiFaultMax = 3;
static int g_hvFaultAttempts = 0;
static bool g_hvFaultBlocked = false;
static unsigned int g_hvChapterSearches = 0;
static unsigned int g_hvChapterFaults = 0;
void HudVguiRequestRepair() {
	g_hvRepairNeeded = true;
	g_hvSearchAt = 0; // Preserve the chapter search budget.
}

static DWORD g_hvIdentityCheckAt = 0;
static int g_hvIdentityBagCursor = 0;
static int g_hvIdentityItemCursor[7]{};

bool HudVguiApplyContextOk() {
	if (!HudVguiReady()) return false;
	if (!g_engine || !EngInGame() || EngDrawingLoading()) return false;
	return true;
}

// Heavy vgui tree walk (search/unpark): skip while SKT menu is painting on top.
static bool HudVguiTraverseContextOk() {
	if (!HudVguiApplyContextOk()) return false;
	if (g_menuVisible && !g_menuParked) return false;
	return true;
}

// Panel discovery may run while menu is open so toggling hide works immediately.
bool HudVguiSearchContextOk() {
	return HudVguiApplyContextOk();
}

static bool HudVguiSkip(const char* n) {
	if (!n || !n[0]) return false;
	if (strstr(n, "GameUI") || strstr(n, "FocusNav") || strstr(n, "SteamOverlay"))
		return true;
	if (strstr(n, "Menu") || strstr(n, "menu")) return true;
	if (strstr(n, "Vote") || strstr(n, "vote")) return true;
	if (strstr(n, "ScoreBoard") || strstr(n, "scoreboard") || strstr(n, "Scoreboard"))
		return true;
	if (strstr(n, "Chat") || strstr(n, "chat")) return true;
	if (strstr(n, "Admin") || strstr(n, "admin")) return true;
	return false;
}

static bool HudVguiIsCrosshair(const char* n) {
	return n && n[0] && (strstr(n, "Crosshair") || strstr(n, "crosshair"));
}

static bool HudVguiIsWeaponContainer(const char* n) {
	return n && n[0] && (!_stricmp(n, "HudWeapon") || !_stricmp(n, "CHudWeapon"));
}

static bool HudVguiIsStockTeamClass(const char* cls) {
	if (!cls || _strnicmp(cls, "CHud", 4)) return false;
	// CHudZombieTeamDisplayPlayer / CHudTeamDisplayPlayer are per-player children,
	// not stable HUD roots. They are destroyed and recreated during joins, idle
	// swaps and map transitions, so never retain them for per-Paint SetVisible.
	if (strstr(cls, "DisplayPlayer")) return false;
	return strstr(cls, "LocalPlayer") || strstr(cls, "TeamDisplay")
		|| strstr(cls, "SurvivorTeam") || strstr(cls, "SurvivorStatus")
		|| strstr(cls, "ZombieTeam");
}

static bool HudVguiIsStockTeamRoot(const char* n) {
	if (!n || !n[0]) return false;
	if (HudVguiIsStockTeamClass(n)) return true;
	return !_stricmp(n, "HudLocalPlayerDisplay") || !_stricmp(n, "HudTeamDisplay")
		|| !_stricmp(n, "HudSurvivorTeamStatus") || !_stricmp(n, "HudZombieTeamDisplay");
}

static bool HudVguiIsStockWepClass(const char* cls) {
	if (!cls || _strnicmp(cls, "CHud", 4)) return false;
	return strstr(cls, "WeaponSelection") || strstr(cls, "Ammo");
}

static int HudVguiKind(const char* n) {
	if (!n || !n[0]) return 0;
	if (HudVguiIsCrosshair(n))
		return 0;
	if (!_stricmp(n,"TargetID") || !_stricmp(n,"CTargetID")) return kHudVguiKindTargetId;
	// EMS scripted HUD only — exact names from client.dll (CHudScriptedMode / HudScriptedMode).
	if (!_stricmp(n, "HudScriptedMode") || !_stricmp(n, "CHudScriptedMode"))
		return kHudVguiKindScript;
	if (strstr(n, "TeamDisplay") || strstr(n, "LocalPlayerDisplay")
		|| strstr(n, "SurvivorTeam") || strstr(n, "SurvivorStatus")
		|| strstr(n, "Teammate") || strstr(n, "ZombieTeam")
		|| strstr(n, "HudSurvivor") || strstr(n, "CHudSurvivor")
		|| !_stricmp(n, "CHudTeamDisplay") || !_stricmp(n, "CHudLocalPlayerDisplay")
		|| !_stricmp(n, "HudTeamDisplay") || !_stricmp(n, "CHudSurvivorTeamStatus")
		|| !_stricmp(n, "CHudZombieTeamDisplay") || !_stricmp(n, "HudZombieTeamDisplay"))
		return kHudVguiKindTeam;
	if (!_stricmp(n, "HudWeaponSelection") || !_stricmp(n, "CHudWeaponSelection")
		|| !_stricmp(n, "HudWeapon") || !_stricmp(n, "CHudWeapon")
		|| !_stricmp(n, "HudAmmo") || !_stricmp(n, "CHudAmmo")
		|| strstr(n, "WeaponSelection") || strstr(n, "HudWeapon")
		|| strstr(n, "HudAmmo"))
		return kHudVguiKindWep;
	if (!_stricmp(n, "HudProgressBar") || !_stricmp(n, "CHudProgressBar")
		|| strstr(n, "ProgressBar") || strstr(n, "progressbar"))
		return kHudVguiKindProgress;
	if (!_stricmp(n, "HudHintDisplay") || !_stricmp(n, "HudHintKeyDisplay")
		|| strstr(n, "HintDisplay") || strstr(n, "HintKey")
		|| !_stricmp(n, "HudAnnouncement") || strstr(n, "Announcement")
		|| strstr(n, "TeamMateInPeril") || strstr(n, "InPerilNotice")
		|| !_stricmp(n, "HudLeavingAreaWarning") || strstr(n, "LeavingArea"))
		return kHudVguiKindTips;
	if (!_stricmp(n, "CItemPickupPanel") || !_stricmp(n, "ItemPickup")
		|| !_stricmp(n, "HudItemPickup") || !_stricmp(n, "speedmeter")
		|| !_stricmp(n, "ramka") || !_stricmp(n, "Arc-ai") || !_stricmp(n, "ARC-AI")
		|| !_stricmp(n, "arrow") || strstr(n, "ItemPickup")
		|| !_stricmp(n, "HudFinaleMeter") || !_stricmp(n, "HudTerritory"))
		return kHudVguiKindPickup;
	return 0;
}

static int HudVguiKindClass(const char* cls) {
	if (!cls || !cls[0]) return 0;
	if (HudVguiIsCrosshair(cls))
		return 0;
	if (!_stricmp(cls, "HudScriptedMode") || !_stricmp(cls, "CHudScriptedMode"))
		return kHudVguiKindScript;
	if (HudVguiIsStockTeamClass(cls))
		return kHudVguiKindTeam;
	if (HudVguiIsStockWepClass(cls))
		return kHudVguiKindWep;
	if (strstr(cls, "ProgressBar"))
		return kHudVguiKindProgress;
	if (strstr(cls, "HintDisplay") || strstr(cls, "HintKey")
		|| strstr(cls, "Announcement") || strstr(cls, "InPeril")
		|| strstr(cls, "LeavingArea"))
		return kHudVguiKindTips;
	return HudVguiKind(cls);
}

// Validate one cached VPANEL at most every 250 ms. Handles are integer aliases;
// after a map rebuild the same value can silently name a different panel without
// faulting. A bounded name/class canary prevents us from fighting that panel on
// every Paint while keeping the normal per-frame hide path unchanged.
static bool HudVguiValidateOneCachedPanel() {
	const DWORD now = GetTickCount();
	if (g_hvIdentityCheckAt && (LONG)(now - g_hvIdentityCheckAt) < 0)
		return true;
	g_hvIdentityCheckAt = now + 250u;
	HudVguiBag* bags[7] = {
		&g_hvTeam, &g_hvWep, &g_hvPickup, &g_hvScript, &g_hvProgress, &g_hvTips, &g_hvTargetId
	};
	for (int step = 0; step < 7; ++step) {
		const int bi = (g_hvIdentityBagCursor + step) % 7;
		HudVguiBag* b = bags[bi];
		if (!b || b->n <= 0) continue;
		int at = g_hvIdentityItemCursor[bi] % b->n;
		if (at < 0) at = 0;
		g_hvIdentityItemCursor[bi] = at + 1;
		g_hvIdentityBagCursor = (bi + 1) % 7;
		return HudVguiBagCheckCached(b, at);
	}
	return true;
}

static void HudVguiConsider(unsigned int p) {
	if (!p) return;
	const char* n = HudVguiName(p);
	const char* cls = HudVguiClass(p);
	int kind = HudVguiKind(n);
	if (!kind) kind = HudVguiKindClass(cls);
	if (!kind) return;
	// Team HUD can sit under a parent whose name contains "Menu" (false positive).
	// Skip chat/admin/vote only for weapon/pickup panels.
	if (kind != kHudVguiKindTeam) {
		if (HudVguiSkip(n) || HudVguiSkip(cls)) return;
	}
	if (kind == kHudVguiKindTargetId) {
		if (TeamWorldNamesReady()) HudVguiBagAdd(&g_hvTargetId,p);
		return;
	}
	if (kind == kHudVguiKindPickup) {
		if (!g_stockHud.pickup) return;
		unsigned int par = HudVguiParent(p);
		if (par && par != p) {
			const char* pn = HudVguiName(par);
			const char* pc = HudVguiClass(par);
			if (HudVguiKind(pn) == kHudVguiKindPickup || HudVguiKindClass(pc) == kHudVguiKindPickup)
				p = par;
		}
		HudVguiBagAdd(&g_hvPickup, p);
		return;
	}
	if (kind == kHudVguiKindScript) {
		if (g_stockHud.script)
			HudVguiBagAdd(&g_hvScript, p);
		return;
	}
	if (kind == kHudVguiKindProgress) {
		if (g_stockHud.progress)
			HudVguiBagAdd(&g_hvProgress, p);
		return;
	}
	if (kind == kHudVguiKindTips) {
		if (g_stockHud.tips)
			HudVguiBagAdd(&g_hvTips, p);
		return;
	}
	if (kind == kHudVguiKindTeam) {
		// Hide only stable CHud* containers. Player/voice child panels are rebuilt
		// during joins and idle swaps; caching and touching them every Paint caused
		// stale VPANEL dispatches while the VGUI tree was being reconstructed.
		if (HideTeam() && (HudVguiIsStockTeamRoot(n) || HudVguiIsStockTeamRoot(cls)))
			HudVguiBagAdd(&g_hvTeam, p);
		return;
	}
	if (kind != kHudVguiKindWep || !HideWeapon()) return;
	if (HudVguiIsCrosshair(n) || HudVguiIsCrosshair(cls))
		return;
	// Do not park CHudWeapon: it is the parent of the engine spread ring.
	if (HudVguiIsWeaponContainer(n) || HudVguiIsWeaponContainer(cls))
		return;
	HudVguiBagAdd(&g_hvWep, p);
}

static void HudVguiWalkDeep(unsigned int root, int depth, int* budget) {
	if (!root || depth < 0 || !budget || *budget <= 0 || g_hvPanelFaulted) return;
	const char* n = HudVguiName(root);
	const char* cls = HudVguiClass(root);
	if (HudVguiSkip(n) || HudVguiSkip(cls)) return;
	--*budget;
	HudVguiConsider(root);
	if (depth <= 0) return;
	unsigned int kids[64];
	const int got = HudVguiFillKids(root, kids, 64);
	for (int i = 0; i < got && *budget > 0 && !g_hvPanelFaulted; ++i)
		HudVguiWalkDeep(kids[i], depth - 1, budget);
}

// Paint thread. Viewport children use 64 slots; other nodes stay 8x64. Stop at kHudVguiVisitBudget.
void HudVguiVisitViewportLeaves(unsigned int root, void (*fn)(unsigned int)) {
	if (!root || !fn || g_hvPanelFaulted) return;
	int budget = kHudVguiVisitBudget;
	fn(root);
	--budget;
	const int n0 = HudVguiChildCount(root);
	const int lim0 = n0 > 8 ? 8 : n0;
	for (int i = 0; i < lim0 && budget > 0 && !g_hvPanelFaulted; ++i) {
		const unsigned int a = HudVguiChild(root, i);
		if (!a) continue;
		fn(a);
		--budget;
		const char* an = HudVguiName(a);
		const char* ac = HudVguiClass(a);
		if (HudVguiSkip(an) || HudVguiSkip(ac))
			continue;
		const bool viewport = (an && strstr(an, "Viewport")) || (ac && strstr(ac, "Viewport"));
		const int n1 = HudVguiChildCount(a);
		const int cap1 = viewport ? 64 : 8;
		const int lim1 = n1 > cap1 ? cap1 : n1;
		for (int j = 0; j < lim1 && budget > 0 && !g_hvPanelFaulted; ++j) {
			const unsigned int b = HudVguiChild(a, j);
			if (!b) continue;
			fn(b);
			--budget;
			const char* bn = HudVguiName(b);
			const char* bc = HudVguiClass(b);
			if (HudVguiSkip(bn) || HudVguiSkip(bc))
				continue;
			const int n2 = HudVguiChildCount(b);
			const int lim2 = n2 > 64 ? 64 : n2;
			for (int k = 0; k < lim2 && budget > 0 && !g_hvPanelFaulted; ++k) {
				const unsigned int c = HudVguiChild(b, k);
				if (!c) continue;
				fn(c);
				--budget;
			}
		}
	}
}

static void HudVguiLogKids(unsigned int root, const char* tag) {
	if (!root || g_hvPanelFaulted) return;
	unsigned int kids[32];
	const int got = HudVguiFillKids(root, kids, 32);
	if (g_hvPanelFaulted) return;
	Log("hud vgui %s=%u children=%d filled=%d name=%s", tag, root, HudVguiChildCount(root), got, HudVguiName(root));
	if (g_hvPanelFaulted) return;
	const int lim = got > 24 ? 24 : got;
	for (int i = 0; i < lim && !g_hvPanelFaulted; ++i)
		Log("  %s[%d] name=%s class=%s kids=%d", tag, i, HudVguiName(kids[i]), HudVguiClass(kids[i]),
			HudVguiChildCount(kids[i]));
}

static void HudVguiSearch() {
	if (!HudVguiSearchContextOk()) return;
	++g_hvChapterSearches;
	const unsigned int client = HudVguiEnginePanel(kPanelClientDll);
	const unsigned int embedded = HudVguiEmbedded();
	const unsigned int ingame = HudVguiEnginePanel(4);
	if (!g_hvLoggedKids) {
		HudVguiLogKids(client, "client");
		if (g_hvPanelFaulted) return;
		if (embedded && embedded != client)
			HudVguiLogKids(embedded, "embedded");
		if (g_hvPanelFaulted) return;
		if (ingame && ingame != client && ingame != embedded)
			HudVguiLogKids(ingame, "ingame");
		if (g_hvPanelFaulted) return;
	}
	if (client)
		HudVguiVisitViewportLeaves(client, HudVguiConsider);
	if (g_hvPanelFaulted) return;
	if (embedded && embedded != client)
		HudVguiVisitViewportLeaves(embedded, HudVguiConsider);
	if (g_hvPanelFaulted) return;
	if (ingame && ingame != client && ingame != embedded)
		HudVguiVisitViewportLeaves(ingame, HudVguiConsider);
	if (g_hvPanelFaulted) return;
	const bool stillEmpty = (HideTeam() && g_hvTeam.n <= 0)
		|| (HideWeapon() && g_hvWep.n <= 0)
		|| (g_stockHud.pickup && g_hvPickup.n <= 0)
		|| (g_stockHud.script && g_hvScript.n <= 0)
		|| (g_stockHud.progress && g_hvProgress.n <= 0)
		|| (g_stockHud.tips && g_hvTips.n <= 0)
		|| (TeamWorldNamesReady() && g_hvTargetId.n <= 0);
	if (stillEmpty && g_hvSearchTries <= 1 && client) {
		// Progress/tip panels often sit deeper than stock team/wep roots.
		const bool needDeep = (g_stockHud.progress && g_hvProgress.n <= 0)
			|| (g_stockHud.tips && g_hvTips.n <= 0)
		|| (TeamWorldNamesReady() && g_hvTargetId.n <= 0);
		int budget = needDeep ? 220 : 96;
		HudVguiWalkDeep(client, needDeep ? 5 : 3, &budget);
		if (needDeep && embedded && embedded != client
			&& ((g_stockHud.progress && g_hvProgress.n <= 0)
				|| (g_stockHud.tips && g_hvTips.n <= 0))) {
			int budget2 = 120;
			HudVguiWalkDeep(embedded, 4, &budget2);
		}
	}
	if (!g_hvLoggedKids) {
		g_hvLoggedKids = true;
		const int c = HudVguiChildCount(client);
		const int lim = c > 4 ? 4 : c;
		for (int i = 0; i < lim; ++i) {
			const unsigned int ch = HudVguiChild(client, i);
			if (ch) HudVguiLogKids(ch, "viewport");
		}
		if (embedded) {
			const unsigned int st = HudVguiChild(embedded, 0);
			if (st) HudVguiLogKids(st, "static");
		}
	}
	if (!g_hvLoggedFound) {
		g_hvLoggedFound = true;
		Log("hud vgui found team=%d wep=%d pickup=%d script=%d progress=%d tips=%d",
			g_hvTeam.n, g_hvWep.n, g_hvPickup.n, g_hvScript.n,
			g_hvProgress.n, g_hvTips.n);
		for (int i = 0; i < g_hvTeam.n; ++i)
			Log("  team pan name=%s class=%s", HudVguiName(g_hvTeam.pan[i]), HudVguiClass(g_hvTeam.pan[i]));
		for (int i = 0; i < g_hvWep.n; ++i)
			Log("  wep pan name=%s class=%s", HudVguiName(g_hvWep.pan[i]), HudVguiClass(g_hvWep.pan[i]));
		for (int i = 0; i < g_hvPickup.n; ++i)
			Log("  pickup pan name=%s class=%s", HudVguiName(g_hvPickup.pan[i]), HudVguiClass(g_hvPickup.pan[i]));
		for (int i = 0; i < g_hvScript.n; ++i)
			Log("  script pan name=%s class=%s", HudVguiName(g_hvScript.pan[i]), HudVguiClass(g_hvScript.pan[i]));
		for (int i = 0; i < g_hvProgress.n; ++i)
			Log("  progress pan name=%s class=%s", HudVguiName(g_hvProgress.pan[i]), HudVguiClass(g_hvProgress.pan[i]));
		for (int i = 0; i < g_hvTips.n; ++i)
			Log("  tips pan name=%s class=%s", HudVguiName(g_hvTips.pan[i]), HudVguiClass(g_hvTips.pan[i]));
	} else if (g_hvWep.n > 0) {
		static int s_wepLoggedN = 0;
		if (s_wepLoggedN != g_hvWep.n) {
			s_wepLoggedN = g_hvWep.n;
			Log("hud vgui found team=%d wep=%d pickup=%d script=%d progress=%d tips=%d",
				g_hvTeam.n, g_hvWep.n, g_hvPickup.n, g_hvScript.n,
				g_hvProgress.n, g_hvTips.n);
			for (int i = 0; i < g_hvWep.n; ++i)
				Log("  wep pan name=%s class=%s", HudVguiName(g_hvWep.pan[i]), HudVguiClass(g_hvWep.pan[i]));
		}
	}
}

static void HudVguiInvalidate() {
	// Persistent native panels may survive a map boundary. Keep only our restore
	// snapshots, validate them before the next write, and never guess a new layout.
	bool owned = HudVguiBagKeepOwned(&g_hvTeam);
	owned |= HudVguiBagKeepOwned(&g_hvWep);
	owned |= HudVguiBagKeepOwned(&g_hvPickup);
	owned |= HudVguiBagKeepOwned(&g_hvScript);
	owned |= HudVguiBagKeepOwned(&g_hvProgress);
	owned |= HudVguiBagKeepOwned(&g_hvTips);
	owned |= HudVguiBagKeepOwned(&g_hvTargetId);
	HudVguiBagKeepOwned(&g_hvDmgRecord); // Restored by its own KillFeedRecordTick owner.
	g_killFeedRecordTries = 0;
	g_killFeedRecordSearchAt = 0;
	g_killFeedRecordGaveUp = false;
	g_hvSearchAt = 0;
	g_hvSearchTries = 0;
	g_hvSearchGaveUpLog = false;
	g_hvLoggedFound = false;
	g_hvLoggedKids = false;
	g_hvUnparkScanned = false;
	g_hvIdentityCheckAt = 0;
	g_hvIdentityBagCursor = 0;
	memset(g_hvIdentityItemCursor, 0, sizeof(g_hvIdentityItemCursor));
	g_hvRepairNeeded = owned || HideTeam() || HideWeapon()
		|| g_stockHud.pickup || g_stockHud.script
		|| g_stockHud.progress || g_stockHud.tips || TeamWorldNamesReady();
}

void HudHideInvalidate() {
	TabAvatarClearStockPlayers();
	const auto bags = HudVguiBagCounters();
	if (g_hvChapterSearches || g_hvChapterFaults || bags.visibleCalls
		|| bags.identityDrops) {
		Log("hud vgui chapter summary searches=%u faults=%u visible-calls=%u stale-drops=%u bags=%d/%d/%d/%d/%d/%d",
			g_hvChapterSearches, g_hvChapterFaults, bags.visibleCalls,
			bags.identityDrops,
			g_hvTeam.n, g_hvWep.n, g_hvPickup.n, g_hvScript.n,
			g_hvProgress.n, g_hvTips.n);
	}
	g_hvChapterSearches = 0;
	g_hvChapterFaults = 0;
	HudVguiResetChapterBagCounters();
	g_hvFaultRetryAt = 0;
	g_hvFaultAttempts = 0;
	g_hvFaultBlocked = false;
	g_hvPanelFaulted = false;
	HudVguiInvalidate();
}

static void HudVguiApplyNow() {
	const bool live = g_run.load(std::memory_order_relaxed) && SkeetoFeaturesOn();
	const bool team = live && HideTeam();
	const bool wep = live && HideWeapon();
	const bool pickup = live && g_stockHud.pickup;
	const bool script = live && g_stockHud.script;
	const bool progress = live && g_stockHud.progress;
	const bool tips = live && g_stockHud.tips;
	const bool target = TeamWorldNamesReady();
	if (!team && !wep && !pickup && !script && !progress && !tips && !target
		&& HudVguiBagIdle(&g_hvTeam, false)
		&& HudVguiBagIdle(&g_hvWep, false)
		&& HudVguiBagIdle(&g_hvPickup, false)
		&& HudVguiBagIdle(&g_hvScript, false)
		&& HudVguiBagIdle(&g_hvProgress, false)
		&& HudVguiBagIdle(&g_hvTips, false)
		&& HudVguiBagIdle(&g_hvTargetId,false))
		return;
	HudVguiApplyBag(&g_hvTeam, team);
	if (g_hvPanelFaulted) return;
	HudVguiApplyBag(&g_hvWep, wep);
	if (g_hvPanelFaulted) return;
	HudVguiApplyBag(&g_hvPickup, pickup);
	if (g_hvPanelFaulted) return;
	HudVguiApplyBag(&g_hvScript, script);
	if (g_hvPanelFaulted) return;
	HudVguiApplyBag(&g_hvProgress, progress);
	if (g_hvPanelFaulted) return;
	HudVguiApplyBag(&g_hvTips,tips);
	if(g_hvPanelFaulted) return;
	HudVguiApplyBag(&g_hvTargetId,target);
}

static void HudVguiUnparkOrphansOnce() {
	if (g_hvUnparkScanned) return;
	// ApplyNow has restored the disabled bags using retained ownership snapshots.
	// Never scan unrelated off-screen panels and force them to (0,0)/visible.
	g_hvUnparkScanned = true;
	g_hvRepairNeeded = false;
}

static void HudVguiHandleFault() {
	g_hvPanelFaulted = false;
	++g_hvChapterFaults;
	++g_hvFaultAttempts;
	g_hvFaultBlocked = g_hvFaultAttempts >= kHudVguiFaultMax;
	g_hvFaultRetryAt = g_hvFaultBlocked ? 0 : GetTickCount()
		+ (g_hvFaultAttempts == 1 ? 2500u : 10000u);
	// Faulting bag entries are evicted at the call site. Keep other restore
	// snapshots and the search count; never reopen four scans on every exception.
	if (g_hvFaultAttempts <= kHudVguiFaultMax)
		Log("hud vgui fault attempts=%d/%d blocked=%d search-tries=%d",
			g_hvFaultAttempts, kHudVguiFaultMax, g_hvFaultBlocked ? 1 : 0, g_hvSearchTries);
}

void HudHideTick() {
	const bool replacing = SignalHudReplacingStock();
	const bool weapon = SignalHudReplacingWeapon();
	if (g_signalPanels != replacing || g_signalWeapon != weapon) {
		g_signalWeapon = weapon;
		g_signalPanels = replacing;
		g_hvSearchAt = 0;
		g_hvSearchTries = 0;
	}
	const bool live = g_run.load(std::memory_order_relaxed) && SkeetoFeaturesOn();
	const bool team = live && HideTeam();
	const bool wep = live && HideWeapon();
	const bool pickup = live && g_stockHud.pickup;
	const bool script = live && g_stockHud.script;
	const bool progress = live && g_stockHud.progress;
	const bool tips = live && g_stockHud.tips;
	const bool target = TeamWorldNamesReady();
	static bool wasTarget=false;
	if(target&&!wasTarget) {g_hvSearchAt=0;g_hvSearchTries=0;}
	wasTarget=target;
	const bool anyHide = team || wep || pickup || script || progress || tips || target;
	if (anyHide)
		g_hvRepairNeeded = true;
	// Strict never-enabled/fully-clean fast path. Do not use this when any panel,
	// legacy cvar, fault, or orphan repair still needs restoration.
	if (!anyHide && !g_hvRepairNeeded && !g_hvPanelFaulted && !g_hideHudPinned
		&& g_hvTeam.n <= 0 && g_hvWep.n <= 0
		&& g_hvPickup.n <= 0 && g_hvScript.n <= 0
		&& g_hvProgress.n <= 0 && g_hvTips.n <= 0 && g_hvTargetId.n <= 0)
		return;
	HudHideRestore();
	if (g_hvPanelFaulted) {
		HudVguiHandleFault();
		return;
	}
	if (anyHide && g_hvFaultBlocked) return;
	if (IdleSwapHudQuietActive() || g_hudPostMissionQuiet) {
		// Panel ownership may be transient here. Preserve the stable root handles,
		// but do not dispatch through them until the bounded quiet window ends.
		return;
	}
	if (!anyHide) {
		if (HudVguiApplyContextOk()) {
			if (!HudVguiValidateOneCachedPanel() || g_hvPanelFaulted)
				return;
			HudVguiApplyNow();
			if (g_hvPanelFaulted)
				return;
			if (!g_hvUnparkScanned && HudVguiTraverseContextOk())
				HudVguiUnparkOrphansOnce();
			// Once every saved panel and orphan has been restored, discard the
			// chapter-local handles. This returns the disabled module to its strict
			// O(1) fast path instead of retaining a permanent Paint-time residue.
			if (!g_hvRepairNeeded
				&& HudVguiBagIdle(&g_hvTeam, false)
				&& HudVguiBagIdle(&g_hvWep, false)
				&& HudVguiBagIdle(&g_hvPickup, false)
				&& HudVguiBagIdle(&g_hvScript, false)
				&& HudVguiBagIdle(&g_hvProgress, false)
				&& HudVguiBagIdle(&g_hvTips, false)
				&& HudVguiBagIdle(&g_hvTargetId,false)) {
				HudVguiInvalidate();
				g_hvRepairNeeded = false;
			}
		}
		return;
	}
	if (g_hvFaultRetryAt) {
		const DWORD now = GetTickCount();
		if ((LONG)(now - g_hvFaultRetryAt) < 0)
			return;
		g_hvFaultRetryAt = 0;
	}

	if (live && (g_stockHud.team || g_stockHud.weapon || pickup))
		HudHideStripOnce();

	if (!HudVguiApplyContextOk())
		return;
	if (!HudVguiValidateOneCachedPanel() || g_hvPanelFaulted)
		return;

	const bool needSearch = (team && g_hvTeam.n <= 0) || (wep && g_hvWep.n <= 0)
		|| (pickup && g_hvPickup.n <= 0) || (script && g_hvScript.n <= 0)
		|| (progress && g_hvProgress.n <= 0) || (tips && g_hvTips.n <= 0)
		|| (target && g_hvTargetId.n <= 0);
	if (needSearch && g_hvSearchTries < kHudVguiSearchMaxTries) {
		const DWORD now = GetTickCount();
		if (!g_hvSearchAt || (LONG)(now - g_hvSearchAt) >= (LONG)kHudVguiSearchGapMs) {
			g_hvSearchAt = now;
			++g_hvSearchTries;
			HudVguiSearch();
			if (g_hvPanelFaulted)
				return;
			const bool stillNeed = (team && g_hvTeam.n <= 0) || (wep && g_hvWep.n <= 0)
				|| (pickup && g_hvPickup.n <= 0) || (script && g_hvScript.n <= 0)
				|| (progress && g_hvProgress.n <= 0) || (tips && g_hvTips.n <= 0)
		|| (target && g_hvTargetId.n <= 0);
			if (stillNeed && g_hvSearchTries >= kHudVguiSearchMaxTries && !g_hvSearchGaveUpLog) {
				g_hvSearchGaveUpLog = true;
				Log("hud vgui search gave up tries=%d team=%d wep=%d pickup=%d script=%d progress=%d tips=%d",
					g_hvSearchTries, g_hvTeam.n, g_hvWep.n, g_hvPickup.n, g_hvScript.n,
					g_hvProgress.n, g_hvTips.n);
			}
		}
	}
	// The stock HUD can make these panels visible again during the same render
	// cadence. Re-apply on every Paint; throttling this path causes visible
	// hide/show flicker on high-refresh clients.
	HudVguiApplyNow();
	if (g_hvPanelFaulted)
		return;
	// A search for one enabled hide kind also discovers the other kinds. Once a
	// disabled kind has been restored, do not retain or validate its handles.
	if (!team && HudVguiBagIdle(&g_hvTeam, false)) HudVguiBagClear(&g_hvTeam);
	if (!wep && HudVguiBagIdle(&g_hvWep, false)) HudVguiBagClear(&g_hvWep);
	if (!pickup && HudVguiBagIdle(&g_hvPickup, false)) HudVguiBagClear(&g_hvPickup);
	if (!script && HudVguiBagIdle(&g_hvScript, false)) HudVguiBagClear(&g_hvScript);
	if (!progress && HudVguiBagIdle(&g_hvProgress, false)) HudVguiBagClear(&g_hvProgress);
	if (!tips && HudVguiBagIdle(&g_hvTips,false)) HudVguiBagClear(&g_hvTips);
	if (!target && HudVguiBagIdle(&g_hvTargetId,false)) HudVguiBagClear(&g_hvTargetId);
	if (!g_hvUnparkScanned && HudVguiTraverseContextOk())
		HudVguiUnparkOrphansOnce();
}

const StockHudOptions& HudHideOptions() { return g_stockHud; }

void HudHideResetSettings() {
	g_stockHud.master = false;
	g_stockHud.team = false;
	g_stockHud.weapon = false;
	g_stockHud.pickup = false;
	g_stockHud.progress = false;
	g_stockHud.tips = false;
	g_stockHud.script = false;
}

void HudHideSettingsLoadBegin() {
	g_hudHideLoadHadParts = false;
}

static void HudHideSettingsLoad(const char* key, const char* value) {
	if (!key || !value) return;
	int v = 0;
	if (!strcmp(key, "hud_hide") && sscanf(value, "%d", &v) == 1)
		g_stockHud.master = v != 0;
	else if (!strcmp(key, "hud_hide_team") && sscanf(value, "%d", &v) == 1) {
		g_stockHud.team = v != 0;
		g_hudHideLoadHadParts = true;
	} else if (!strcmp(key, "hud_hide_wep") && sscanf(value, "%d", &v) == 1) {
		g_stockHud.weapon = v != 0;
		g_hudHideLoadHadParts = true;
	} else if (!strcmp(key, "hud_hide_pickup") && sscanf(value, "%d", &v) == 1) {
		g_stockHud.pickup = v != 0;
		g_hudHideLoadHadParts = true;
	} else if (!strcmp(key, "hud_hide_progress") && sscanf(value, "%d", &v) == 1) {
		g_stockHud.progress = v != 0;
		g_hudHideLoadHadParts = true;
	} else if (!strcmp(key, "hud_hide_tips") && sscanf(value, "%d", &v) == 1) {
		g_stockHud.tips = v != 0;
		g_hudHideLoadHadParts = true;
	} else if (!strcmp(key, "hud_hide_script") && sscanf(value, "%d", &v) == 1)
		g_stockHud.script = v != 0;
}

bool HudHideLoadSetting(const char* line, bool& hadHudHideParts) {
	const char* eq = strchr(line, '=');
	if (!eq || eq <= line) return false;
	char key[64];
	const size_t n = (size_t)(eq - line);
	if (n >= sizeof(key)) return false;
	memcpy(key, line, n);
	key[n] = 0;
	if (strcmp(key, "hud_hide") && strcmp(key, "hud_hide_team") && strcmp(key, "hud_hide_wep")
		&& strcmp(key, "hud_hide_pickup") && strcmp(key, "hud_hide_progress")
		&& strcmp(key, "hud_hide_tips") && strcmp(key, "hud_hide_script"))
		return false;
	HudHideSettingsLoad(key, eq + 1);
	if (g_hudHideLoadHadParts)
		hadHudHideParts = true;
	return true;
}

void HudHideFinishSettings() {
	const bool hadHudHideParts = g_hudHideLoadHadParts;
	if (!hadHudHideParts && g_stockHud.master) {
		g_stockHud.team = true;
		g_stockHud.weapon = true;
		g_stockHud.pickup = true;
	}
	g_stockHud.master = g_stockHud.team || g_stockHud.weapon || g_stockHud.pickup
		|| g_stockHud.progress || g_stockHud.tips;
}

void HudHideSaveSettings(FILE* f) {
	fprintf(f,
		"hud_hide=%d\n"
		"hud_hide_team=%d\n"
		"hud_hide_wep=%d\n"
		"hud_hide_pickup=%d\n"
		"hud_hide_progress=%d\n"
		"hud_hide_tips=%d\n"
		"hud_hide_script=%d\n",
		(g_stockHud.team || g_stockHud.weapon || g_stockHud.pickup
			|| g_stockHud.progress || g_stockHud.tips) ? 1 : 0,
		g_stockHud.team ? 1 : 0,
		g_stockHud.weapon ? 1 : 0,
		g_stockHud.pickup ? 1 : 0,
		g_stockHud.progress ? 1 : 0,
		g_stockHud.tips ? 1 : 0,
		g_stockHud.script ? 1 : 0);
}

struct StockHudSettingsReg {
	StockHudSettingsReg() {
		SkeetoSettingsRegister({ "stock_hud", &HudHideSaveSettings, &HudHideSettingsLoad, &HudHideResetSettings });
	}
};
static StockHudSettingsReg g_stockHudSettingsReg;

void HudHideToggle(HudHidePart part) {
	switch (part) {
	case HudHidePart::Team:
		g_stockHud.team = !g_stockHud.team;
		break;
	case HudHidePart::Weapon:
		g_stockHud.weapon = !g_stockHud.weapon;
		break;
	case HudHidePart::Pickup:
		g_stockHud.pickup = !g_stockHud.pickup;
		break;
	case HudHidePart::Progress:
		g_stockHud.progress = !g_stockHud.progress;
		break;
	case HudHidePart::Tips:
		g_stockHud.tips = !g_stockHud.tips;
		break;
	case HudHidePart::Core: {
		const bool allOn = g_stockHud.team && g_stockHud.weapon && g_stockHud.pickup;
		const bool next = !allOn;
		g_stockHud.team = next;
		g_stockHud.weapon = next;
		g_stockHud.pickup = next;
		break;
	}

	}
	HudHideSyncMaster();
	g_hvRepairNeeded = true;
	g_hvUnparkScanned = false;
	g_hvSearchAt = 0;
	g_hvSearchTries = 0;
	g_hvSearchGaveUpLog = false;
	g_hvFaultAttempts = 0;
	g_hvFaultBlocked = false;
	g_hvFaultRetryAt = 0;
	g_hvPanelFaulted = false;
	HudVguiApplyNow();
}

bool HudHideSetScriptHidden(bool hidden) {
	if (g_stockHud.script == hidden) return false;
	g_stockHud.script = hidden;
	g_hvFaultAttempts = 0;
	g_hvFaultBlocked = false;
	g_hvFaultRetryAt = 0;
	g_hvPanelFaulted = false;
	g_hvRepairNeeded = true;
	g_hvUnparkScanned = false;
	if (g_stockHud.script) {
		g_hvSearchAt = 0;
		g_hvSearchTries = 0;
		g_hvSearchGaveUpLog = false;
	} else {
		HudVguiApplyBag(&g_hvScript, false);
		HudVguiBagClear(&g_hvScript);
	}
	HudVguiApplyNow();
	return true;
}

StockHudDiagnostics HudHideDiagnostics() {
	return {g_hvTeam.n, g_hvWep.n, g_hvPickup.n, g_hvScript.n, g_hvProgress.n, g_hvTips.n,
		g_hvChapterSearches, g_hvChapterFaults, HudVguiBagCounters()};
}
