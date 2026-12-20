#include "ui_main/skeeto_mainui_widgets_pump.h"

#include "ui_main/skeeto_mainui_services.h"
#include "ui_main/skeeto_mainui_widgets_friends_state.h"

#include <Windows.h>
#include <cstring>

MainUiFriendsApi g_mainUiFriendsApi{};
MainUiFriendRow g_mainUiFriends[16]{};
MainUiFriendRow g_mainUiFriendScan[16]{};
int g_mainUiFriendCount = 0;
int g_mainUiFriendTotal = 0;
int g_mainUiFriendCursor = 0;
int g_mainUiFriendLimit = 0;
int g_mainUiFriendFound = 0;
DWORD g_mainUiFriendNext = 0;
DWORD g_mainUiFriendSlice = 0;
bool g_mainUiFriendScanning = false;
bool g_mainUiFriendsActive = false;
bool g_mainUiFriendsAvailable = false;
unsigned g_mainUiFriendsRevision = 1;

bool MainUiFriendsBind() {
	if (g_mainUiFriendsApi.friends)
		return true;
	HMODULE api = GetModuleHandleW(L"steam_api.dll");
	if (!api)
		return false;
	auto& f = g_mainUiFriendsApi;
#define MAINUI_STEAM_BIND(member, exportName) f.member = (decltype(f.member))GetProcAddress(api, exportName)
	MAINUI_STEAM_BIND(friends, "SteamAPI_SteamFriends_v017");
	MAINUI_STEAM_BIND(utils, "SteamAPI_SteamUtils_v010");
	MAINUI_STEAM_BIND(count, "SteamAPI_ISteamFriends_GetFriendCount");
	MAINUI_STEAM_BIND(index, "SteamAPI_ISteamFriends_GetFriendByIndex");
	MAINUI_STEAM_BIND(name, "SteamAPI_ISteamFriends_GetFriendPersonaName");
	MAINUI_STEAM_BIND(game, "SteamAPI_ISteamFriends_GetFriendGamePlayed");
	MAINUI_STEAM_BIND(avatar, "SteamAPI_ISteamFriends_GetSmallFriendAvatar");
	MAINUI_STEAM_BIND(avatarMedium, "SteamAPI_ISteamFriends_GetMediumFriendAvatar");
	MAINUI_STEAM_BIND(avatarLarge, "SteamAPI_ISteamFriends_GetLargeFriendAvatar");
	MAINUI_STEAM_BIND(size, "SteamAPI_ISteamUtils_GetImageSize");
	MAINUI_STEAM_BIND(rgba, "SteamAPI_ISteamUtils_GetImageRGBA");
#undef MAINUI_STEAM_BIND
	if (!f.friends || !f.count || !f.index || !f.name || !f.game) {
		f = MainUiFriendsApi{};
		return false;
	}
	return true;
}

void MainUiFriendsStop() {
	if (!g_mainUiFriendsActive)
		return;
	g_mainUiFriendsActive = false;
	g_mainUiFriendScanning = false;
	g_mainUiFriendCount = g_mainUiFriendTotal = 0;
	g_mainUiFriendNext = g_mainUiFriendSlice = 0;
	++g_mainUiFriendsRevision;
}

void MainUiPrefetchReportAvatar() {
	static DWORD next = 0;
	static bool ready = false;
	if (ready)
		return;
	const DWORD now = GetTickCount();
	if (next && (LONG)(now - next) < 0)
		return;
	next = now + 2000u;
	if (!MainUiFriendsBind())
		return;
	HMODULE api = GetModuleHandleW(L"steam_api.dll");
	if (!api)
		return;
	using SteamUserFn = void* (__cdecl*)();
	SteamUserFn steamUser = (SteamUserFn)GetProcAddress(api, "SteamAPI_SteamUser_v021");
	if (!steamUser)
		steamUser = (SteamUserFn)GetProcAddress(api, "SteamAPI_SteamUser_v020");
	if (!steamUser)
		steamUser = (SteamUserFn)GetProcAddress(api, "SteamAPI_SteamUser_v019");
	auto getSteamId = (uint64_t(__cdecl*)(void*))GetProcAddress(api, "SteamAPI_ISteamUser_GetSteamID");
	auto& f = g_mainUiFriendsApi;
	if (!steamUser || !getSteamId || !f.avatarLarge) {
		ready = true;
		return;
	}
	__try {
		void* user = steamUser();
		void* fr = f.friends();
		if (!user || !fr)
			return;
		const uint64_t sid = getSteamId(user);
		if (sid && f.avatarLarge(fr, sid) > 0)
			ready = true;
	} __except (EXCEPTION_EXECUTE_HANDLER) {
	}
}

void MainUiFillReportIdentity(MainUiCareerReport* out) {
	if (!out)
		return;
	out->personaName[0] = 0;
	out->steamId[0] = 0;
	g_mainUiAvatarUri[0] = 0;
	HMODULE api = GetModuleHandleW(L"steam_api.dll");
	if (!api)
		return;
	using SteamUserFn = void* (__cdecl*)();
	SteamUserFn steamUser = (SteamUserFn)GetProcAddress(api, "SteamAPI_SteamUser_v021");
	if (!steamUser)
		steamUser = (SteamUserFn)GetProcAddress(api, "SteamAPI_SteamUser_v020");
	if (!steamUser)
		steamUser = (SteamUserFn)GetProcAddress(api, "SteamAPI_SteamUser_v019");
	auto getSteamId = (uint64_t(__cdecl*)(void*))GetProcAddress(api, "SteamAPI_ISteamUser_GetSteamID");
	if (!MainUiFriendsBind() || !steamUser || !getSteamId)
		return;
	auto& f = g_mainUiFriendsApi;
	__try {
		void* user = steamUser();
		void* fr = f.friends();
		void* ut = f.utils();
		if (!user || !fr)
			return;
		const uint64_t sid = getSteamId(user);
		if (!sid)
			return;
		snprintf(out->steamId, sizeof(out->steamId), "%llu", (unsigned long long)sid);
		const char* name = f.name(fr, sid);
		if (name && name[0]) {
			strncpy_s(out->personaName, name, _TRUNCATE);
			for (char* p = out->personaName; *p; ++p)
				if ((unsigned char)*p < 32 || *p == 127)
					*p = ' ';
		}
		if (!ut || !f.size || !f.rgba)
			return;
		int image = 0;
		if (f.avatarLarge)
			image = f.avatarLarge(fr, sid);
		if (image <= 0 && f.avatarMedium)
			image = f.avatarMedium(fr, sid);
		if (image <= 0 && f.avatar)
			image = f.avatar(fr, sid);
		uint32_t w = 0;
		uint32_t h = 0;
		constexpr int kAvatarPx = 184;
		static unsigned char pixels[kAvatarPx * kAvatarPx * 4];
		static unsigned char bmp[14 + 40 + kAvatarPx * kAvatarPx * 4];
		if (image <= 0 || !f.size(ut, image, &w, &h) || !w || !h || w > kAvatarPx || h > kAvatarPx ||
		    !f.rgba(ut, image, pixels, (int)(w * h * 4)))
			return;
		const int rowBytes = (int)(w * 4);
		const int pixelBytes = rowBytes * (int)h;
		const int fileBytes = 14 + 40 + pixelBytes;
		if (fileBytes <= 0 || fileBytes > (int)sizeof(bmp))
			return;
		bmp[0] = 'B';
		bmp[1] = 'M';
		bmp[2] = (unsigned char)fileBytes;
		bmp[3] = (unsigned char)(fileBytes >> 8);
		bmp[4] = (unsigned char)(fileBytes >> 16);
		bmp[5] = (unsigned char)(fileBytes >> 24);
		bmp[10] = 54;
		bmp[14] = 40;
		bmp[18] = (unsigned char)w;
		bmp[19] = (unsigned char)(w >> 8);
		bmp[20] = (unsigned char)(w >> 16);
		bmp[21] = (unsigned char)(w >> 24);
		bmp[22] = (unsigned char)h;
		bmp[23] = (unsigned char)(h >> 8);
		bmp[24] = (unsigned char)(h >> 16);
		bmp[25] = (unsigned char)(h >> 24);
		bmp[26] = 1;
		bmp[28] = 32;
		for (uint32_t y = 0; y < h; ++y) {
			const unsigned char* src = pixels + ((h - 1 - y) * w * 4);
			unsigned char* dst = bmp + 54 + (int)y * rowBytes;
			for (uint32_t x = 0; x < w; ++x) {
				dst[x * 4 + 0] = src[x * 4 + 2];
				dst[x * 4 + 1] = src[x * 4 + 1];
				dst[x * 4 + 2] = src[x * 4 + 0];
				dst[x * 4 + 3] = src[x * 4 + 3];
			}
		}
		static const char kB64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
		char* d = g_mainUiAvatarUri;
		const char* prefix = "data:image/bmp;base64,";
		const size_t prefixN = strlen(prefix);
		if (prefixN >= kMainUiAvatarUriChars)
			return;
		memcpy(d, prefix, prefixN);
		d += prefixN;
		size_t left = kMainUiAvatarUriChars - prefixN - 1;
		for (int i = 0; i < fileBytes; i += 3) {
			const unsigned a = bmp[i];
			const unsigned b = (i + 1 < fileBytes) ? bmp[i + 1] : 0;
			const unsigned c = (i + 2 < fileBytes) ? bmp[i + 2] : 0;
			const unsigned n = (a << 16) | (b << 8) | c;
			char enc[5]{kB64[(n >> 18) & 63], kB64[(n >> 12) & 63], (i + 1 < fileBytes) ? kB64[(n >> 6) & 63] : '=',
			            (i + 2 < fileBytes) ? kB64[n & 63] : '=', 0};
			if (left < 4) {
				g_mainUiAvatarUri[0] = 0;
				return;
			}
			memcpy(d, enc, 4);
			d += 4;
			left -= 4;
		}
		*d = 0;
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		out->personaName[0] = 0;
		out->steamId[0] = 0;
		g_mainUiAvatarUri[0] = 0;
	}
}