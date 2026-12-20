#include "tab/skeeto_tab_avatar.h"

#include "bus/skeeto_host.h"
#include "bus/helpers/skeeto_surf_helpers.h"

#include <cstring>

extern void* g_surf;

// Same steam_api.dll flat exports as the custom main-menu friends portraits
// (proven live on this client). Engine GetSteamAPIContext thiscall kept locking
// every row on s_panel faces: Request never cleared / Medium never committed.
//   SteamAPI_SteamFriends_v017 / SteamUtils_v010
//   RequestUserInformation → GetMedium (+Small) → GetImageSize / GetImageRGBA
// SteamID64 = friendsID | ((universe<<24|0x00100001) << 32). Public → 0x01100001.
// Commit only when Request returns false (persona ready); while pending the board
// shows s_panel faces. Once a Steam tex is uploaded it is never demoted to face.
// One Paint owner (ChapStatsAvatarPrefetch). TAB/key paths never call Steam.
enum { kTabAvPending = 1, kTabAvRgba, kTabAvReady };
struct TabAvatar {
	uint32_t acct;
	int texPlus1; // surface id + 1; 0 = not created
	int steamImg; // last accepted GetMedium/Small image id; 0 = none
	int w, h;
	int state;
	int epoch;
	DWORD lastUse;
	DWORD retryAt;
};
static constexpr int kTabAvMax = 40;
static constexpr int kTabAvPx = 64;
static constexpr DWORD kTabAvTickMs = 100u;   // pending Request/Medium poll
static constexpr DWORD kTabAvRefreshMs = 2000u; // re-check Medium after Ready
static TabAvatar g_tbAv[kTabAvMax];
static unsigned char g_tbAvRgba[kTabAvMax][kTabAvPx * kTabAvPx * 4];
static int g_tbSteamUniverse = 0;
static constexpr int kTabAvatarLiveSlots = 32;
struct StockAvatarPlayer {
	int handle;
	uint32_t account;
};
static StockAvatarPlayer g_tbStockPlayers[kTabAvatarLiveSlots + 1]{};

using TabSteamFriendsFn = void*(__cdecl*)();
using TabSteamUtilsFn = void*(__cdecl*)();
using TabSteamReqFn = bool(__cdecl*)(void*, uint64_t, bool);
using TabSteamAvFn = int(__cdecl*)(void*, uint64_t);
using TabSteamSizeFn = bool(__cdecl*)(void*, int, uint32_t*, uint32_t*);
using TabSteamRgbaFn = bool(__cdecl*)(void*, int, unsigned char*, int);
using TabSteamUniFn = int(__cdecl*)(void*);
struct TabSteamFns {
	TabSteamFriendsFn friends = nullptr;
	TabSteamUtilsFn utils = nullptr;
	TabSteamReqFn req = nullptr;
	TabSteamAvFn medium = nullptr;
	TabSteamAvFn smallAv = nullptr; // avoid Windows `small` macro
	TabSteamSizeFn size = nullptr;
	TabSteamRgbaFn rgba = nullptr;
	TabSteamUniFn universe = nullptr;
	bool ready = false;
	bool bindFailed = false;
};
static TabSteamFns g_tabSteamFns{};
static unsigned g_tbAvScanCursor = 0;

static TabAvatar* TabAvatarFind(uint32_t acct) {
	if (!acct) return nullptr;
	for (int i = 0; i < kTabAvMax; ++i)
		if (g_tbAv[i].acct == acct) return &g_tbAv[i];
	return nullptr;
}

static TabAvatar* TabAvatarAlloc(uint32_t acct, DWORD now) {
	TabAvatar* hit = TabAvatarFind(acct);
	if (hit) return hit;
	int pick = -1;
	for (int i = 0; i < kTabAvMax; ++i) {
		if (!g_tbAv[i].acct) { pick = i; break; }
		if (pick < 0 || (LONG)(g_tbAv[i].lastUse - g_tbAv[pick].lastUse) < 0) pick = i;
	}
	if (pick < 0) return nullptr;
	TabAvatar& a = g_tbAv[pick];
	const int keepTex = a.texPlus1;
	a = TabAvatar{};
	a.texPlus1 = keepTex;
	a.acct = acct;
	a.lastUse = now;
	return &a;
}

static bool TabSteamBind() {
	if (g_tabSteamFns.ready) return true;
	if (g_tabSteamFns.bindFailed) return false;
	HMODULE api = GetModuleHandleW(L"steam_api.dll");
	// Missing module is timing, not a permanent ABI failure — retry later.
	if (!api) return false;
	TabSteamFns f{};
	f.friends = (TabSteamFriendsFn)GetProcAddress(api, "SteamAPI_SteamFriends_v017");
	f.utils = (TabSteamUtilsFn)GetProcAddress(api, "SteamAPI_SteamUtils_v010");
	f.req = (TabSteamReqFn)GetProcAddress(api, "SteamAPI_ISteamFriends_RequestUserInformation");
	f.medium = (TabSteamAvFn)GetProcAddress(api, "SteamAPI_ISteamFriends_GetMediumFriendAvatar");
	f.smallAv = (TabSteamAvFn)GetProcAddress(api, "SteamAPI_ISteamFriends_GetSmallFriendAvatar");
	f.size = (TabSteamSizeFn)GetProcAddress(api, "SteamAPI_ISteamUtils_GetImageSize");
	f.rgba = (TabSteamRgbaFn)GetProcAddress(api, "SteamAPI_ISteamUtils_GetImageRGBA");
	f.universe = (TabSteamUniFn)GetProcAddress(api, "SteamAPI_ISteamUtils_GetConnectedUniverse");
	// RequestUserInformation is required: without it Medium may be the grey "?"
	// while persona is still loading, and we would wrongly commit that tile.
	if (!f.friends || !f.utils || !f.req || !f.medium || !f.size || !f.rgba) {
		g_tabSteamFns.bindFailed = true;
		return false;
	}
	f.ready = true;
	g_tabSteamFns = f;
	return true;
}

static int TabSteamUniverse(void* ut) {
	if (g_tbSteamUniverse >= 1 && g_tbSteamUniverse <= 4) return g_tbSteamUniverse;
	int u = 1;
	if (ut && g_tabSteamFns.universe) {
		__try {
			const int got = g_tabSteamFns.universe(ut);
			if (got >= 1 && got <= 4) u = got;
		} __except (EXCEPTION_EXECUTE_HANDLER) {
			u = 1;
		}
	}
	g_tbSteamUniverse = u;
	return u;
}

static uint64_t TabSteamId64(uint32_t acct, int uni) {
	const uint32_t hi = ((uint32_t)uni << 24) | 0x00100001u;
	return (uint64_t)acct | ((uint64_t)hi << 32);
}

// 1 = RGBA ready (imgOut set), 0 = pending, -1 = unavailable.
static int TabAvatarFetchOne(void* fr, void* ut, uint32_t acct, int uni,
	unsigned char* out, int* w, int* h, int* imgOut) {
	const TabSteamFns& f = g_tabSteamFns;
	if (!f.ready || !fr || !ut) return -1;
	if (imgOut) *imgOut = 0;
	const uint64_t sid = TabSteamId64(acct, uni);
	__try {
		const bool waiting = f.req(fr, sid, false);
		int img = f.medium(fr, sid);
		if (img <= 0 && f.smallAv) img = f.smallAv(fr, sid);
		// Persona still loading: Medium may be the grey "?" default — do not commit.
		if (waiting || img <= 0) return 0;
		uint32_t iw = 0, ih = 0;
		if (!f.size(ut, img, &iw, &ih) || iw == 0 || ih == 0
			|| iw > (uint32_t)kTabAvPx || ih > (uint32_t)kTabAvPx)
			return 0;
		if (!f.rgba(ut, img, out, (int)(iw * ih * 4u))) return 0;
		*w = (int)iw;
		*h = (int)ih;
		if (imgOut) *imgOut = img;
		return 1;
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		return -1;
	}
}

uint32_t TabAvatarPlayerAccount(const PlayerInfo& info) {
	if (PlayerInfoIsBot(info)) return 0;
	uint32_t account = 0;
	memcpy(&account, info.pad1 + 36, sizeof(account));
	return account;
}

// Collect current human accounts, then Steam-poll a fair subset.
static void TabAvatarFetch(int maxWork, bool boardEnabled,
	TabAvatarAccountSource boardAccounts, TabAvatarAccountSource hudAccounts, bool stockHud) {
	if (!g_engine || !EngInGame() || EngDrawingLoading()) return;
	if (maxWork < 1) maxWork = 1;
	if (!TabSteamBind()) return;
	void* fr = nullptr;
	void* ut = nullptr;
	__try {
		fr = g_tabSteamFns.friends();
		ut = g_tabSteamFns.utils();
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		return;
	}
	if (!fr || !ut) return;
	const DWORD now = GetTickCount();
	const int uni = TabSteamUniverse(ut);

	uint32_t accts[kTabAvMax]{};
	int n = 0;
	auto push = [&](uint32_t acct) {
		if (!acct || n >= (int)_countof(accts)) return;
		for (int i = 0; i < n; ++i) if (accts[i] == acct) return;
		accts[n++] = acct;
	};
	const auto collect = [&](TabAvatarAccountSource source) {
		if (!source) return;
		uint32_t accounts[32];
		const int count = source(accounts, _countof(accounts));
		for (int i = 0; i < count; ++i) push(accounts[i]);
	};
	collect(hudAccounts);
	if (boardEnabled) collect(boardAccounts);
	if (boardEnabled || stockHud) {
		for (int i = 1; i <= kTabAvatarLiveSlots; ++i) {
			PlayerInfo pi{};
			const uint32_t account = EngPlayerInfo(i, &pi) ? TabAvatarPlayerAccount(pi) : 0;
			if (stockHud) {
				const int handle = account && pi.userid > 0 ? EntGetRefHandle(EntGet(i)) : 0;
				g_tbStockPlayers[i] = (handle & 0xfff) == i ? StockAvatarPlayer{handle, account} : StockAvatarPlayer{};
			}
			if (boardEnabled || g_tbStockPlayers[i].account) push(account);
		}
	}
	if (n <= 0) return;

	// Ensure rows exist for newcomers without touching Steam yet.
	for (int i = 0; i < n; ++i) TabAvatarAlloc(accts[i], now);

	auto due = [&](const TabAvatar& a) -> bool {
		return !a.retryAt || (LONG)(now - a.retryAt) >= 0;
	};
	// kTabAvRgba = pixels waiting on Surface upload only — do not spend Steam
	// poll budget on it (UploadTick owns that). Pass0 = pending, pass1 = Ready refresh.
	auto pollOne = [&](TabAvatar* a) {
		a->lastUse = now;
		int w = 0, h = 0, img = 0;
		const int r = TabAvatarFetchOne(fr, ut, a->acct, uni, g_tbAvRgba[a - g_tbAv], &w, &h, &img);
		if (r == 1) {
			const bool hadSteam = a->texPlus1 > 0
				&& (a->state == kTabAvReady || a->state == kTabAvRgba);
			const bool same = a->steamImg == img && hadSteam;
			a->w = w;
			a->h = h;
			a->steamImg = img;
			a->retryAt = now + kTabAvRefreshMs;
			if (!same) a->state = kTabAvRgba;
		} else if (a->state == kTabAvReady || a->state == kTabAvRgba) {
			a->retryAt = now + kTabAvRefreshMs; // keep last Steam tex — never demote to face
		} else {
			a->state = kTabAvPending;
			a->retryAt = now + kTabAvTickMs;
		}
	};

	int work = 0;
	const unsigned start = g_tbAvScanCursor;
	for (int pass = 0; pass < 2 && work < maxWork; ++pass) {
		for (int step = 0; step < n && work < maxWork; ++step) {
			TabAvatar* a = TabAvatarFind(accts[(start + (unsigned)step) % (unsigned)n]);
			if (!a || !due(*a)) continue;
			if (pass == 0) {
				if (a->state == kTabAvReady || a->state == kTabAvRgba) continue;
			} else if (a->state != kTabAvReady) {
				continue;
			}
			pollOne(a);
			++work;
		}
	}
	if (n > 0) g_tbAvScanCursor = (start + 1u) % (unsigned)n;
}

void TabAvatarUploadTick(int budget) {
	if (!g_surf) return;
	if (!g_engine || !EngInGame() || EngDrawingLoading()) return;
	if (budget < 1) budget = 1;
	const int epoch = SurfUiFontEpoch();
	for (int i = 0; i < kTabAvMax && budget > 0; ++i) {
		TabAvatar& a = g_tbAv[i];
		if (a.state == kTabAvReady && a.epoch != epoch) a.state = kTabAvRgba;
		if (a.state != kTabAvRgba || a.w <= 0 || a.h <= 0) continue;
		if (a.texPlus1 <= 0) {
			const auto factory = SurfFindRgbaTextureFactory();
			if (!factory.create) return;
			const int id = factory.create(factory.surface, true);
			if (id < 0) return;
			a.texPlus1 = id + 1;
		}
		SurfSetTextureRGBA(a.texPlus1 - 1, g_tbAvRgba[i], a.w, a.h, 1);
		a.state = kTabAvReady;
		a.epoch = epoch;
		--budget;
	}
}

// A texture can be reused for another account. Until this account has a
// successful upload in the current UI epoch, use its character portrait.
int TabAvatarTex(uint32_t acct) {
	const TabAvatar* a = TabAvatarFind(acct);
	if (!a || a->texPlus1 <= 0 || a->epoch != SurfUiFontEpoch()) return -1;
	if (a->state == kTabAvReady || a->state == kTabAvRgba) return a->texPlus1 - 1;
	return -1;
}

bool TabAvatarPrefetch(bool boardEnabled, TabAvatarAccountSource boardAccounts,
	TabAvatarAccountSource hudAccounts, bool stockHud) {
	if (!boardEnabled && !hudAccounts && !stockHud) return false;
	static DWORD lastPoll = 0;
	const DWORD now = GetTickCount();
	if (lastPoll && (LONG)(now - lastPoll) < (LONG)kTabAvTickMs) return false;
	lastPoll = now;
	TabAvatarFetch(6, boardEnabled, boardAccounts, hudAccounts, stockHud);
	TabAvatarUploadTick(2);
	return true;
}

int TabAvatarStockPlayerTex(int playerIndex) {
	if (playerIndex < 1 || playerIndex > kTabAvatarLiveSlots) return -1;
	const auto& player = g_tbStockPlayers[playerIndex];
	const int tex = TabAvatarTex(player.account);
	return tex >= 0 && EntFromHandleStrict(player.handle) ? tex : -1;
}

void TabAvatarClearStockPlayers() {
	memset(g_tbStockPlayers, 0, sizeof(g_tbStockPlayers));
}
