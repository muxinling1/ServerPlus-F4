#pragma once

#include "ui_main/skeeto_mainui_layout_types.h"

struct MainUiFriendGame {
	uint64_t game;
	uint32_t ip;
	uint16_t port;
	uint16_t query;
	uint64_t lobby;
};
static_assert(sizeof(MainUiFriendGame) == 24, "Steam x86 FriendGameInfo layout");

struct MainUiFriendRow {
	uint64_t sid = 0;
	MainUiFriendGame game{};
	wchar_t name[64]{};
};

struct MainUiFriendsApi {
	void* (__cdecl* friends)() = nullptr;
	void* (__cdecl* utils)() = nullptr;
	int (__cdecl* count)(void*, int) = nullptr;
	uint64_t (__cdecl* index)(void*, int, int) = nullptr;
	const char* (__cdecl* name)(void*, uint64_t) = nullptr;
	bool (__cdecl* game)(void*, uint64_t, MainUiFriendGame*) = nullptr;
	int (__cdecl* avatar)(void*, uint64_t) = nullptr;
	int (__cdecl* avatarMedium)(void*, uint64_t) = nullptr;
	int (__cdecl* avatarLarge)(void*, uint64_t) = nullptr;
	bool (__cdecl* size)(void*, int, uint32_t*, uint32_t*) = nullptr;
	bool (__cdecl* rgba)(void*, int, unsigned char*, int) = nullptr;
};

extern MainUiFriendsApi g_mainUiFriendsApi;
extern MainUiFriendRow g_mainUiFriends[16];
extern MainUiFriendRow g_mainUiFriendScan[16];
extern int g_mainUiFriendCount;
extern int g_mainUiFriendTotal;
extern int g_mainUiFriendCursor;
extern int g_mainUiFriendLimit;
extern int g_mainUiFriendFound;
extern DWORD g_mainUiFriendNext;
extern DWORD g_mainUiFriendSlice;
extern bool g_mainUiFriendScanning;
extern bool g_mainUiFriendsActive;
extern bool g_mainUiFriendsAvailable;
extern unsigned g_mainUiFriendsRevision;

bool MainUiFriendsBind();