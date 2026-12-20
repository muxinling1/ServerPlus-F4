#include "hud/ammo/skeeto_weapon_capacity.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/helpers/skeeto_memread.h"
#include "clientux/system/skeeto_netvars.h"
#include "hud/satellite/skeeto_hud.h"
#include "shared/skeeto_recv_proxy.h"
#include <cstring>

namespace {
enum Field { Clip, Reload, Shells, FieldCount };
struct Hook {
    uint8_t* prop;
    RecvVarProxyFn original;
    int offset;
    bool installed;
};
Hook hooks[FieldCount]{};
int dualOffset = -1;

// Recv only forwards and records decoded deltas. Paint joins fields irrespective
// of property order and verifies the entity before consulting any game state.
struct Delta {
    void* weapon = nullptr;
    int clip = -1, reload = -1, shells = -1;
    bool ambiguous = false;
};
struct Inbox {
    Delta pending[2048];
    int dirty[128], count = 0;
    bool overflow = false;
};
Inbox inbox;
SRWLOCK inboxLock = SRWLOCK_INIT;
std::atomic<unsigned> epoch{0};
std::atomic_bool dropped{false};
bool watching = false;

template<Field field>
void Receive(const void* data, void* entity, void* out) {
    const auto generation = epoch.load(std::memory_order_acquire);
    const Hook& hook = hooks[field];
    hook.original(data,entity,out);
    if (!(generation & 1) || !out || !data) return;
    const int index = static_cast<const RecvProxyDataPod*>(data)->objectId;
    if (index <= 0 || index >= 2048) return;
    // m_iClip1 has a special minus-one proxy. Use its decoded result.
    int value = 0;
    memcpy(&value,out,field == Reload ? 1 : sizeof(int));
    if (!TryAcquireSRWLockExclusive(&inboxLock)) {
        dropped.store(true);
        return;
    }
    if (generation == epoch.load(std::memory_order_acquire)) {
        Delta& d = inbox.pending[index];
        auto* base = static_cast<uint8_t*>(out) - hook.offset;
        if (!d.weapon && inbox.count == 128) inbox.overflow = true;
        else {
            if (!d.weapon) { d.weapon = base; inbox.dirty[inbox.count++] = index; }
            if (base != d.weapon) d.ambiguous = true;
            int& dest = field == Clip ? d.clip : field == Reload ? d.reload : d.shells;
            if (dest >= 0 && dest != value) d.ambiguous = true;
            dest = value;
        }
    }
    ReleaseSRWLockExclusive(&inboxLock);
}
constexpr RecvVarProxyFn callbacks[] = {Receive<Clip>, Receive<Reload>, Receive<Shells>};

void Patch(bool enable) {
    for (int i=0; i<FieldCount; ++i) {
        auto& h = hooks[i];
        if (!h.prop || h.installed == enable) continue;
        auto slot = reinterpret_cast<PVOID volatile*>(h.prop + 0x20);
        auto before = reinterpret_cast<void*>(enable ? h.original : callbacks[i]);
        auto after = reinterpret_cast<void*>(enable ? callbacks[i] : h.original);
        if (InterlockedCompareExchangePointer(slot,after,before) == before) h.installed = enable;
        else skmem::NoteFault((uintptr_t)_ReturnAddress());
    }
}

void Resolve(RecvTable* table, Field field, const char* name) {
    Hook& h = hooks[field];
    if (h.prop) return;
    auto* prop = FindRecvProp(table,name);
    if (!prop) return;
    const int offset = FindOffset(table,name);
    auto original = *reinterpret_cast<RecvVarProxyFn*>(prop + 0x20);
    if (offset > 0 && offset <= 0x4000 && IsExec(reinterpret_cast<void*>(original)))
        h = {prop,original,offset,false};
}

// Only the Paint/game thread accesses learned state. Never pool across weapons
// of the same class: plugins can grant player- or instance-specific capacities.
struct Sample {
    int handle = 0, owner = 0;
    bool dual = false;
    int last = -1, peak = 0, full = 0, shells = 0;
    int start = -1;
    bool loading = false, rose = false;
    DWORD began = 0;

    void Observe(const Delta& d, bool active, bool shotgun, bool spare, DWORD now) {
        if (d.shells >= 0) shells = d.shells;
        if (!active || d.ambiguous || now - began > 30000u) loading = false;
        if (active && !d.ambiguous && d.reload == 1 && !loading) {
            loading = true;
            began = now;
            start = last;
            rose = false;
        }
        if (d.clip >= 0 && d.clip <= 255) {
            if (d.clip > peak) peak = d.clip;
            if (loading && d.clip > last && d.clip > 0) rose = true;
            if (loading && d.clip < last && (shotgun || d.reload != 1)) loading = false;
            last = d.clip;
        }
        if (d.reload != 0 || !loading) return;
        loading = false;
        if (!spare || !rose || last <= 0) return;
        if (shotgun) {
            if (start < 0 || shells <= 0 || shells > 15 || last != start + shells) return;
        } else if (d.clip != last || last <= start) return;
        peak = full = last;
    }

    int Capacity(int fallback, bool display) const {
        const int base = full ? full : fallback;
        return display && peak > base ? peak : base;
    }
};
Sample samples[2048];

bool Dual(void* weapon) {
    uint8_t dual = 0;
    const int offset = dualOffset >= 0 ? dualOffset : g_offHasDualWeapons;
    return offset >= 0 && EntRead(weapon,offset,&dual) && dual != 0;
}

void Apply(int index, const Delta& d, int local, DWORD now) {
    void* w = EntGet(index);
    int owner = 0;
    const int handle = w && w == d.weapon ? EntGetRefHandle(w) : 0;
    auto& s = samples[index];
    if (!handle || (handle & 0xfff) != index || g_offWeaponOwner < 0 ||
        !EntRead(w,g_offWeaponOwner,&owner) || !owner || owner == -1) { s = {}; return; }
    const int kind = TeamHudWepKindCorrected(index,EntNetClassName(index));
    const bool dual = kind == TW_Pistol && Dual(w);
    if (s.handle != handle || s.owner != owner || s.dual != dual) {
        s = {};
        s.handle = handle; s.owner = owner; s.dual = dual;
    }
    const bool shotgun = kind == TW_Pump || kind == TW_Chrome || kind == TW_Auto || kind == TW_Spas;
    void* player = local > 0 && (owner & 0xfff) == local ? EntGet(local) : nullptr;
    int current = 0;
    const bool active = player && EntGetRefHandle(player) == owner && g_offActiveWeapon >= 0
        && EntRead(player,g_offActiveWeapon,&current) && current == handle;
    bool spare = false;
    if (active && d.reload == 0 && s.loading) {
        // Reserve is local-exclusive. Use it only to reject partial fills;
        // the candidate itself must come from the received clip, never prediction.
        int type = -1, reserve = 0;
        spare = g_offAmmoType >= 0 && g_offAmmo >= 0 && EntRead(w,g_offAmmoType,&type)
            && type >= 0 && type < 32 && EntRead(player,g_offAmmo+4*type,&reserve) && reserve > 0;
    }
    s.Observe(d,active,shotgun,spare,now);
}
} // namespace

void WeaponCapacityOnClass(ClientClass* cc) {
    if (!strcmp(cc->name,"CBaseCombatWeapon") || !strcmp(cc->name,"CTerrorWeapon") || !strcmp(cc->name,"CPistol")) {
        Resolve(cc->table,Clip,"m_iClip1");
        Resolve(cc->table,Reload,"m_bInReload");
        if (dualOffset < 0) {
            const int offset = FindOffset(cc->table,"m_isDualWielding");
            if (offset > 0 && offset <= 0x4000) dualOffset = offset;
        }
    }
    if (!strcmp(cc->name,"CBaseShotgun") || !strcmp(cc->name,"CPumpShotgun") || !strcmp(cc->name,"CAutoShotgun"))
        Resolve(cc->table,Shells,"m_reloadNumShells");
}

void WeaponCapacityReset() {
    if (!watching) return;
    epoch.fetch_add(2);
    dropped.store(true);
}

void WeaponCapacityStop() {
    if (watching) {
        epoch.fetch_add(1);
        Patch(false);
        watching = false;
    }
}

void WeaponCapacityPump(bool wanted) {
    wanted = wanted && !g_listenHost.load(std::memory_order_relaxed) && hooks[Clip].prop;
    if (wanted != watching) {
        if (wanted) {
            Patch(true);
            epoch.fetch_add(1);
            watching = true;
        } else { WeaponCapacityReset(); WeaponCapacityStop(); }
    }
    if (!watching && !dropped.load()) return;
    if (!TryAcquireSRWLockExclusive(&inboxLock)) return;
    if (!inbox.count && !dropped.load()) { ReleaseSRWLockExclusive(&inboxLock); return; }
    int ids[128];
    Delta batch[128];
    const bool lost = dropped.exchange(false) || inbox.overflow;
    const int count = inbox.count;
    for (int i=0; i<count; ++i) {
        ids[i] = inbox.dirty[i];
        batch[i] = inbox.pending[ids[i]];
        inbox.pending[ids[i]] = {};
    }
    inbox.count = 0;
    inbox.overflow = false;
    ReleaseSRWLockExclusive(&inboxLock);
    if (lost) {
        for (auto& s : samples) s = {};
        return;
    }
    if (!count) return;
    const int local = EngLocal();
    const DWORD now = GetTickCount();
    for (int i=0; i<count; ++i) Apply(ids[i],batch[i],local,now);
}

static int VanillaClip(int kind) {
	switch (kind) {
	case TW_Pistol: return 15;
	case TW_Magnum: return 8;
	case TW_Smg:
	case TW_SmgS:
	case TW_Mp5:
	case TW_M16:
	case TW_Sg:
		return 50;
	case TW_Ak:
		return 40;
	case TW_Scar:
		return 60;
	case TW_Pump:
	case TW_Chrome:
		return 8;
	case TW_Auto:
	case TW_Spas:
		return 10;
	case TW_M60:
		return 150;
	case TW_GL:
		return 1;
	case TW_Hunt:
	case TW_Scout:
		return 15;
	case TW_Mil:
		return 30;
	case TW_Awp:
		return 20;
	default:
		return 0;
	}
}

using WeaponInfoFn = void*(__cdecl*)(unsigned short);
static WeaponInfoFn g_weaponInfoFn = nullptr;

void WeaponCapacityResolve() {
	// Cold startup only. Current x86 client c0a8e1e...af1f: the native
	// GetWeaponData entry may be detoured by other plugins. Its sibling getter
	// still proves handle +9da and calls the same cdecl FileWeaponInfo lookup.
	// Parse confirms clip_size at +160; never guess a GetMaxClip1 vtable slot.
	uintptr_t getter[2]{}, parser[2]{};
	const int g = CountPat("client.dll", "0F B7 81 DA 09 00 00 50 E8 ?? ?? ?? ?? 83 C4 04 05 A6 00 00 00 C2 04 00", getter, 2);
	const int p = CountPat("client.dll", "68 ?? ?? ?? ?? 8B CF E8 ?? ?? ?? ?? 6A FF 68 ?? ?? ?? ?? 8B CF 89 86 60 01 00 00 E8 ?? ?? ?? ?? 89 86 64 01 00 00", parser, 2);
	const char* key = nullptr; char text[16]{}; int relative = 0;
	if (g == 1 && p == 1 && skmem::Copy(&key, (void*)(parser[0] + 1), sizeof(key))
		&& skmem::CopyCStr(text, sizeof(text), key) && !strcmp(text, "clip_size")
		&& skmem::Copy(&relative, (void*)(getter[0] + 9), sizeof(relative))) {
		const uintptr_t lookup = getter[0] + 13 + relative;
		const unsigned char expected[] = {0x55,0x8b,0xec,0x66,0x8b,0x45,0x08};
		unsigned char body[sizeof(expected)]{};
		if (skmem::Copy(body, (void*)lookup, sizeof(body)) && !memcmp(body, expected, sizeof(body)))
			g_weaponInfoFn = (WeaponInfoFn)lookup;
	}
	Log("weapon capacity: native script lookup=%p; missing/invalid data uses vanilla fallback", (void*)g_weaponInfoFn);
}

int WeaponClipCapacity(void* weapon, int kind, bool display) {
	const int vanilla = VanillaClip(kind);
	if (!vanilla) return 0;
	const bool dual = kind == TW_Pistol && Dual(weapon);
	const int fallback = dual ? vanilla * 2 : vanilla;
	if (!g_listenHost.load(std::memory_order_relaxed)) {
		if (!watching || dropped.load()) return fallback;
		const int handle = EntGetRefHandle(weapon);
		const int index = handle & 0xfff;
		int owner = 0;
		if (!index || index >= 2048 || g_offWeaponOwner < 0 || !EntRead(weapon,g_offWeaponOwner,&owner)) return fallback;
		const auto& s = samples[index];
		return s.handle == handle && s.owner == owner && s.dual == dual ? s.Capacity(fallback,display) : fallback;
	}
	int capacity = 0;
	if (g_weaponInfoFn) {
		void* info = nullptr; unsigned short handle = 0xffff;
		if (!EntRead(weapon, 0x9da, &handle)) return fallback;
		__try { info = g_weaponInfoFn(handle); }
		__except (EXCEPTION_EXECUTE_HANDLER) {
			g_weaponInfoFn = nullptr;
			Log("weapon capacity: native lookup fault; disabled, using vanilla fallback");
		}
		if (!EntRead(info, 0x160, &capacity) || capacity < 1 || capacity > 65535) return fallback;
	}
	return capacity ? (dual ? capacity * 2 : capacity) : fallback;
}

int WepClipCapResolve(int index, int kind) {
	if (index <= 0 || index >= 2048) return 0;
	void* weapon = EntGet(index);
	if (!EntReadable(weapon)) return 0;
	if (!kind) kind = TeamHudWepKindCorrected(index,EntNetClassName(index));
	return WeaponClipCapacity(weapon,kind,true);
}
