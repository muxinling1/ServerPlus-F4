#pragma once

enum class TabPrField : unsigned {
	Ping,
	Alive,
	Health,
	MaxHealth,
	ZombieClass,
	Ghost,
	Team,
	Incapacitated,
	Connected,
	Count,
};

void TabPrResolveOffsets();
struct PlayerInfo;
// Current connected spectator represented by a SurvivorBot. Zero means unconfirmed;
// never use a replacement-event or name cache as ownership evidence.
// Event callers pass false to keep resource discovery on Paint.
int TabPrIdleOwner(int botEnt, int botUserId, PlayerInfo* ownerInfo = nullptr, bool allowResourceScan = true);
// The resource is borrowed for the current call and never retained by callers.
void* TabPrFindResource();
bool TabPrHasField(TabPrField field);
bool TabPrRead(void* resource, TabPrField field, int slot, int* out);

struct TabPrInfectedRow {
	int team;
	int alive;
	int zombieClass;
	int ghost;
};

// Borrowed for the current Paint call. Null selects entity-slot fallback.
void* TabPrFindInfectedResource();
bool TabPrReadInfected(void* resource, int slot, TabPrInfectedRow& row);
