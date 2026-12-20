#include "platform/skeeto_player_resource.h"

#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"
#include "bus/helpers/skeeto_memread.h"

#include <cstring>

// The caller retains the existing game/Paint-thread ordering. The resource
// index is cached, and its class and readable address are revalidated on use.
struct TabPrArr { int base = -1; int stride = 0; };
static bool g_tbPrOffsDone = false;
static TabPrArr g_playerResourceFields[static_cast<unsigned>(TabPrField::Count)]{};

static TabPrArr& TabPrLayout(TabPrField field) {
	return g_playerResourceFields[static_cast<unsigned>(field)];
}

static int g_tbOffHumanSpecUid = -1;    // SurvivorBot::m_humanSpectatorUserID
static int g_tbPrIdx = 0;
static int g_tbPrScanNext = 1;
static DWORD g_tbPrRetryAt = 0;

static TabPrArr TabPrArray(RecvTable* t, const char* name) {
	TabPrArr a{ -1, 0 };
	const int off = FindOffset(t, name);
	uint8_t* prop = FindRecvProp(t, name);
	if (off < 0 || !prop) return a;
	RecvTable* child = *(RecvTable**)(prop + 0x28);
	if (!child || !child->props || child->nProps < 2) return a;
	uint8_t* p0 = (uint8_t*)child->props;
	const int o0 = *(int*)(p0 + 0x2C);
	const int o1 = *(int*)(p0 + 0x3C + 0x2C);
	const int st = o1 - o0;
	if (st != 1 && st != 2 && st != 4) return a;
	if (off + o0 < 0 || off + o0 > 0x8000) return a;
	a.base = off + o0;
	a.stride = st;
	return a;
}

void TabPrResolveOffsets() {
	if (g_tbPrOffsDone) return;
	g_tbPrOffsDone = true;
	void* bc = GetIface("client.dll", "VClient016");
	if (!bc) return;
	using Fn = ClientClass*(__thiscall*)(void*);
	auto fn = (Fn)VGet(bc, 7);
	if (!fn || !IsExec((void*)fn)) return;
	for (auto* cc = fn(bc); cc; cc = cc->next) {
		if (!cc->name || !cc->table) continue;
		if (!strcmp(cc->name, "CTerrorPlayerResource")) {
			TabPrLayout(TabPrField::Ping) = TabPrArray(cc->table, "m_iPing");
			TabPrLayout(TabPrField::Alive) = TabPrArray(cc->table, "m_bAlive");
			TabPrLayout(TabPrField::Connected) = TabPrArray(cc->table, "m_bConnected");
			TabPrLayout(TabPrField::Health) = TabPrArray(cc->table, "m_iHealth");
			TabPrLayout(TabPrField::MaxHealth) = TabPrArray(cc->table, "m_maxHealth");
			TabPrLayout(TabPrField::ZombieClass) = TabPrArray(cc->table, "m_zombieClass");
			TabPrLayout(TabPrField::Ghost) = TabPrArray(cc->table, "m_isGhost");
			TabPrLayout(TabPrField::Team) = TabPrArray(cc->table, "m_iTeam");
			TabPrLayout(TabPrField::Incapacitated) = TabPrArray(cc->table, "m_isIncapacitated");
		} else if (!strcmp(cc->name, "SurvivorBot")) {
			const int o = FindOffset(cc->table, "m_humanSpectatorUserID");
			g_tbOffHumanSpecUid = (o > 0 && o < 0x8000) ? o : -1;
		}
	}
	Log("tabboard: idleUid off=%d", g_tbOffHumanSpecUid);
	const auto& ping = TabPrLayout(TabPrField::Ping);
	const auto& alive = TabPrLayout(TabPrField::Alive);
	const auto& health = TabPrLayout(TabPrField::Health);
	const auto& maxHealth = TabPrLayout(TabPrField::MaxHealth);
	const auto& zombieClass = TabPrLayout(TabPrField::ZombieClass);
	const auto& ghost = TabPrLayout(TabPrField::Ghost);
	const auto& team = TabPrLayout(TabPrField::Team);
	const auto& incapacitated = TabPrLayout(TabPrField::Incapacitated);
	Log("tabboard: PR ping=%d/%d alive=%d/%d hp=%d/%d maxhp=%d/%d zc=%d/%d ghost=%d/%d team=%d/%d incap=%d/%d",
		ping.base, ping.stride, alive.base, alive.stride,
		health.base, health.stride, maxHealth.base, maxHealth.stride,
		zombieClass.base, zombieClass.stride, ghost.base, ghost.stride,
		team.base, team.stride, incapacitated.base, incapacitated.stride);
}

bool TabPrRead(void* pr, TabPrField field, int slot, int* out) {
	const auto& a = TabPrLayout(field);
	if (!pr || a.base < 0 || a.stride <= 0 || slot < 0 || slot > 64) return false;
	const uint8_t* p = (const uint8_t*)pr + a.base + slot * a.stride;
	if (!PtrCommitted(p)) return false;
	if (a.stride == 1) *out = *(const uint8_t*)p;
	else if (a.stride == 2) *out = *(const int16_t*)p;
	else *out = *(const int*)p;
	return true;
}

static void* TabPrEntity(bool allowScan = true) {
	if (g_tbPrIdx > 0) {
		const char* cn = EntNetClassName(g_tbPrIdx);
		if (cn && !strcmp(cn, "CTerrorPlayerResource")) {
			void* e = EntGet(g_tbPrIdx);
			if (e && EntReadable(e)) return e;
		}
		g_tbPrIdx = 0;
		g_tbPrScanNext = 1;
	}
	if (!allowScan) return nullptr;
	const DWORD now = GetTickCount();
	if (g_tbPrRetryAt && (LONG)(now - g_tbPrRetryAt) < 0) return nullptr;
	g_tbPrRetryAt = 0;
	// Bounded one-time search: the resource entity sits just above the player
	// slots. Never walks the 0..2047 entity table.
	for (int budget = 64; budget > 0 && g_tbPrScanNext <= 255; --budget) {
		const int i = g_tbPrScanNext++;
		const char* cn = EntNetClassName(i);
		if (cn && !strcmp(cn, "CTerrorPlayerResource")) {
			g_tbPrIdx = i;
			void* e = EntGet(i);
			return (e && EntReadable(e)) ? e : nullptr;
		}
	}
	if (g_tbPrScanNext > 255) {
		g_tbPrScanNext = 1;
		g_tbPrRetryAt = now + 3000u;
	}
	return nullptr;
}

void* TabPrFindResource() {
	TabPrResolveOffsets();
	return TabPrEntity();
}

bool TabPrHasField(TabPrField field) {
	return TabPrLayout(field).base >= 0;
}

// Current client state is the authority. Replacement events also occur on
// ordinary team changes and can precede the bot's spectator binding.
int TabPrIdleOwner(int botEnt, int botUid, PlayerInfo* ownerInfo, bool allowResourceScan) {
	if (botEnt <= 0 || botUid <= 0) return 0;
	PlayerInfo bot{};
	if (!EngPlayerInfo(botEnt, &bot) || bot.userid != botUid || !PlayerInfoIsBot(bot)) return 0;
	const char* className = EntNetClassName(botEnt);
	if (!className || strcmp(className, "SurvivorBot")) return 0;
	// Event credit reads only a resource already located by Paint.
	void* resource = allowResourceScan ? TabPrFindResource() : TabPrEntity(false);
	int team = 0;
	if (!resource || !TabPrRead(resource, TabPrField::Team, botEnt, &team) || team != 2) return 0;
	int humanUid = 0;
	if (!EntRead(EntGet(botEnt), g_tbOffHumanSpecUid, &humanUid)
		|| humanUid <= 0 || humanUid == botUid) return 0;
	const int humanEnt = EngPlayerForUserID(humanUid);
	int connected = 0;
	if (humanEnt <= 0
		|| !TabPrRead(resource, TabPrField::Connected, humanEnt, &connected) || !connected
		|| !TabPrRead(resource, TabPrField::Team, humanEnt, &team) || team != 1) return 0;
	PlayerInfo human{};
	if (!EngPlayerInfo(humanEnt, &human) || human.userid != humanUid || PlayerInfoIsBot(human)) return 0;
	if (ownerInfo) *ownerInfo = human;
	return humanUid;
}

void* TabPrFindInfectedResource() {
	void* pr = TabPrFindResource();
	if (!TabPrHasField(TabPrField::Team) || !TabPrHasField(TabPrField::Alive) || !TabPrHasField(TabPrField::ZombieClass)
		|| !TabPrHasField(TabPrField::Ghost) || !TabPrHasField(TabPrField::Connected)) return nullptr;
	return pr;
}

bool TabPrReadInfected(void* resource, int slot, TabPrInfectedRow& row) {
	int connected = 0;
	// Alive and class can linger after a bot disconnects during restart.
	return TabPrRead(resource, TabPrField::Connected, slot, &connected) && connected
		&& TabPrRead(resource, TabPrField::Team, slot, &row.team)
		&& TabPrRead(resource, TabPrField::Alive, slot, &row.alive)
		&& TabPrRead(resource, TabPrField::ZombieClass, slot, &row.zombieClass)
		&& TabPrRead(resource, TabPrField::Ghost, slot, &row.ghost);
}
