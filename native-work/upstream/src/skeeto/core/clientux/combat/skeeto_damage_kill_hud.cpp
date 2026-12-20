#include "clientux/combat/skeeto_damage_kill_hud.h"
#include "shared/skeeto_animation_clock.h"
#include "clientux/combat/skeeto_client_dmg_num.h"
#include "settings/skeeto_settings_save_schedule.h"

#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/helpers/skeeto_memread.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "bus/skeeto_host.h"
#include "bus/skeeto_proxy_bridge.h"
#include "menu/shell/skeeto_menu_pages.h"
#include "chapstats/skeeto_checkpoint_stats.h"
#include "clientux/system/skeeto_netvars.h"
#include "clientux/listen/skeeto_listen_local.h"
#include "clientux/combat/skeeto_hit_feedback_runtime_externs.h"
#include "settings/skeeto_settings_registry.h"
#include "shared/skeeto_runtime.h"

#include <atomic>
#include <climits>
#include <cerrno>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

DamageKillHudSettings g_damageKillHud;
bool DamageKillHudWanted() { return g_damageKillHud.enabled; }
// The impact trace also supplies special-infected headshots. Filter common
// numbers at the consumers so special-only mode keeps that evidence.
bool DamageKillHudNeedsCommonImpact() {
    return DamageKillHudWanted() && g_damageKillHud.ShowsDamage();
}
bool DamageKillHudNeedsSpecialDamage() {
    return DamageKillHudWanted() && (g_damageKillHud.ShowsDamage() || g_damageKillHud.rings);
}

namespace {
constexpr int kPositionUnits = 10000;
constexpr int kDefaultCounterX = kPositionUnits / 2;
constexpr int kDefaultCounterY = 8958; // Original 480-unit canvas, including the 25-unit image box.
int g_counterX = kDefaultCounterX;
int g_counterY = kDefaultCounterY;
constexpr const char* kGlyphMaterial = "skeeto/gvhbox_damage_kills/glyphs";
constexpr const char* kSkullMaterial = "skeeto/gvhbox_damage_kills/skulls";
constexpr DWORD kComboMs = 2000;
constexpr DWORD kDamageMs = 780;
constexpr DWORD kCommonImpactHoldMs = 120;
constexpr DWORD kCommonKillPairMs = 60; // Match a death to its hit, independent of hit grouping.
constexpr DWORD kCumulativeMs = 1000;
constexpr DWORD kKillMs = 1150;
constexpr DWORD kRingMs = 1250;
constexpr DWORD kEmptyRingMs = 850;
constexpr COLORREF kWhite = RGB(252, 253, 255);
constexpr COLORREF kRed = RGB(255, 112, 120);
constexpr COLORREF kTierColors[] = {RGB(104, 255, 156), RGB(255, 224, 92), RGB(233, 155, 155)};
constexpr int kMaxPops = 32;
enum class PopKind { Damage, CommonDamage, Combo, Ring };
struct Popup {
    float point[3]{};
    DWORD at = 0;
    int entity = 0;
    int value = 0;
    COLORREF color = 0;
    PopKind kind = PopKind::Damage;
    bool punch = false;
    bool estimated = false;
    bool lethal = false;
    int handle = 0;
    unsigned generation = 0;
    DWORD firstAt = 0;
    int prior = 0; // Total before the current provisional common-infected hit.
    DWORD deathAt = 0;
};
struct Kill {
    float point[3]{};
    DWORD at = 0;
    int entity = 0;
    DamageKillTier tier = DamageKillTier::Common;
    bool headshot = false;
    bool witch = false;
    int handle = 0; // Resolved on Paint only, never in the event callback.
};
struct Combo {
    DWORD at = 0;
    int count = 0;
};
struct PaintState {
    Popup pops[kMaxPops]{};
    int count = 0;
    bool cumulative = false;
    Combo combo[3]{};
    Kill recentKills[8]{};
    unsigned nextKill = 0;
    int totals[3]{};
    int eventKills[3]{};
    int startTotals[3]{};
    int startCheckpoint[3]{};
    int startEvents[3]{};
    int checkpoint[3]{};
    int mission[3]{};
    DWORD pulse[3]{};
    bool haveCheckpoint = false;
    DWORD nextRead = 0;
    DWORD headImpactAt = 0;
    int headImpactEntity = 0;
};

PaintState g_paint;
const DWORD kMaxEventAge = 350;
SRWLOCK g_inboxLock = SRWLOCK_INIT;
Kill g_inbox[kMaxPops]{};
Kill g_recentCounts[8]{};
unsigned g_nextCount = 0;
unsigned g_inboxCount = 0;
int g_eventKills[3]{}; // Under g_inboxLock; independent of popup capacity and lifetime.
unsigned g_generation = 0;
unsigned g_paintGeneration = 0;

// Session counters follow the chapter lifecycle, independently of popup resets.
std::atomic<int> g_sessionKills[3]{};
std::atomic<int> g_savedKills[3]{};
std::atomic<bool> g_saveRequested{false};
std::atomic<bool> g_persistentWanted{false};
std::atomic<bool> g_loadRequested{false};
std::atomic<bool> g_counterDirty{false};
bool g_counterLoaded = false; // worker only

void ClearSessionKills() {
    for (auto& count : g_sessionKills) count.store(0, std::memory_order_relaxed);
}

void IncrementKill(std::atomic<int>& count, int add = 1) {
    int previous = count.load(std::memory_order_relaxed);
    while (!count.compare_exchange_weak(previous, previous + (std::min)(INT_MAX - previous, add),
        std::memory_order_relaxed)) {}
}

void CollectKill(unsigned tier) {
    if (g_damageKillHud.counterMode == DamageKillCounterMode::Persistent) {
        IncrementKill(g_savedKills[tier]);
        g_counterDirty.store(true, std::memory_order_release);
    } else {
        IncrementKill(g_sessionKills[tier]);
    }
}

void SyncPaintGeneration(unsigned generation) {
    if (g_paintGeneration != generation) {
        g_paint = {};
        g_paintGeneration = generation;
    }
    if (g_paint.cumulative != g_damageKillHud.cumulative) {
        // Switching number styles ends only the active damage groups.
        g_paint.cumulative = g_damageKillHud.cumulative;
        auto* end = std::remove_if(g_paint.pops, g_paint.pops + g_paint.count, [](const Popup& p) {
            return p.kind == PopKind::Damage || p.kind == PopKind::CommonDamage;
        });
        g_paint.count = static_cast<int>(end - g_paint.pops);
    }
}

void SyncReset() {
    AcquireSRWLockShared(&g_inboxLock);
    const unsigned generation = g_generation;
    ReleaseSRWLockShared(&g_inboxLock);
    SyncPaintGeneration(generation);
}

unsigned DrainKills(Kill (&deaths)[kMaxPops]) {
    int eventKills[3];
    AcquireSRWLockExclusive(&g_inboxLock);
    const unsigned generation = g_generation;
    const unsigned count = g_inboxCount;
    memcpy(deaths, g_inbox, count * sizeof(Kill));
    memcpy(eventKills, g_eventKills, sizeof(eventKills));
    g_inboxCount = 0;
    ReleaseSRWLockExclusive(&g_inboxLock);
    SyncPaintGeneration(generation);
    memcpy(g_paint.eventKills, eventKills, sizeof(eventKills));
    return count;
}

bool HasPoint(const float* point) {
    return point && std::isfinite(point[0]) && std::isfinite(point[1]) && std::isfinite(point[2])
        && (point[0] || point[1] || point[2]);
}

void Push(const Popup& pop) {
    if (g_paint.count == kMaxPops) {
        int oldest = 0;
        if (g_paint.cumulative) {
            // A renewed group can be the first slot but the newest number.
            const DWORD tick = SkeetoAnimationMs();
            for (int i = 1; i < kMaxPops; ++i)
                if (tick - g_paint.pops[i].at > tick - g_paint.pops[oldest].at) oldest = i;
        }
        for (int i = oldest + 1; i < kMaxPops; ++i) g_paint.pops[i - 1] = g_paint.pops[i];
        --g_paint.count;
    }
    g_paint.pops[g_paint.count++] = pop;
}

int DamageSum(int previous, int damage) {
    return previous + (std::min)(99999 - previous, damage);
}

void AddDamage(int entity, const float* point, int value, bool headshot, DWORD now, PopKind kind,
               bool estimated = false, void* target = nullptr) {
    if (value < 1) return;
    const bool cumulative = g_paint.cumulative;
    const int handle = cumulative && entity > 0 ? EntGetRefHandle(target ? target : EntGet(entity)) : 0;
    const unsigned generation = cumulative && kind == PopKind::Damage && entity > 0 && entity <= 64
        ? SiDamageGeneration(entity) : 0;
    for (int i = g_paint.count - 1; i >= 0; --i) {
        Popup& p = g_paint.pops[i];
        if (entity <= 0 || p.kind != kind || p.entity != entity) continue;
        const DWORD age = now - p.at;
        if (cumulative && (p.handle != handle || p.generation != generation)) break;
        // An index alone cannot identify a target across the longer interval.
        const bool renew = cumulative && handle;
        // Paint can drain a kill before the HP or checkpoint damage from that
        // same frame. Common damage has its own provisional-hit reconciliation.
        if (cumulative && p.lethal && (!renew || kind != PopKind::Damage || now - p.deathAt > kMaxEventAge)) break;
        if (age >= (renew ? kCumulativeMs : kDmgMergeMs)) break;
        const bool replace = !estimated && p.estimated && age < kCommonImpactHoldMs;
        if (renew) {
            if (!replace) p.prior = p.value;
            p.at = now;
            memcpy(p.point, point, sizeof(p.point));
        }
        p.value = DamageSum(replace ? p.prior : p.value, value);
        if (replace || (renew && !p.lethal && age >= kDmgMergeMs)) {
            p.color = kWhite;
            p.punch = false;
        }
        p.estimated = estimated && (renew || p.estimated);
        if (headshot) { p.color = kRed; p.punch = true; }
        return;
    }
    Push({{point[0], point[1], point[2]}, now, entity, DamageSum(0, value), headshot ? kRed : kWhite,
          kind, headshot, estimated, false, handle, generation, now});
}

void SetRing(int entity, const float* point, int step, DWORD now) {
    const COLORREF color = step == 0 ? RGB(168, 178, 194) : step <= 7 ? RGB(255, 132, 48) : RGB(255, 194, 64);
    const Popup ring{{point[0], point[1], point[2]}, now, entity, step, color, PopKind::Ring};
    for (int i = 0; i < g_paint.count; ++i) {
        if (g_paint.pops[i].kind == PopKind::Ring) {
            g_paint.pops[i] = ring;
            return;
        }
    }
    Push(ring);
}

// The remote client sees impact hitgroup and weapon class, but not credited CI damage.
int EstimateCommonDamage(bool headshot) {
    int handle = 0;
    if (!EntRead(EntGet(EngLocal()), g_offActiveWeapon, &handle)) return headshot ? 50 : 30;
    const char* name = EntNetClassName(EntIndexFromHandle(handle));
    if (!name) return headshot ? 50 : 30;
    int body = 30;
    if (strstr(name, "Shotgun") || strstr(name, "SPAS")) body = 24;
    else if (strstr(name, "Sniper") || strstr(name, "HuntingRifle")) body = 50;
    else if (strstr(name, "Magnum") || strstr(name, "AK47")) body = 50;
    else if (strstr(name, "SMG")) body = 22;
    return headshot ? 50 : body;
}

bool ReadKillPoint(const Kill& k, void* target, float* point) {
    if (k.tier != DamageKillTier::Special && (k.witch || k.tier == DamageKillTier::Common)) {
        const char* name = target ? EntNetClassName(k.entity) : nullptr;
        if (k.witch ? !IsWitchClass(name) : !IsCommonInfectedClass(name) || IsWitchClass(name))
            return false;
        if (!EntReadBlock(target, g_offOriginCommon, point, sizeof(k.point)) || !HasPoint(point))
            return false;
    } else if (HasPoint(k.point)) {
        memcpy(point, k.point, sizeof(k.point));
    } else if (!EntReadBlock(target, g_offOrigin, point, sizeof(k.point)) || !HasPoint(point)) {
        return false;
    }
    point[2] += k.tier == DamageKillTier::Common ? 42.f : 49.f;
    return true;
}

void ApplyKill(Kill k, DWORD now) {
    if (now - k.at > kMaxEventAge) return;
    if (k.entity > 0 && k.tier != DamageKillTier::Common) {
        for (const Kill& previous : g_paint.recentKills) {
            if (previous.entity == k.entity && previous.tier == k.tier
                && k.at - previous.at < (k.tier == DamageKillTier::Boss ? 3000u : 250u))
                return;
        }
    }
    const bool cumulative = g_paint.cumulative;
    void* target = k.entity > 0 ? EntGet(k.entity) : nullptr;
    if (cumulative && target && g_damageKillHud.ShowsDamage()) k.handle = EntGetRefHandle(target);
    if (k.entity > 0) g_paint.recentKills[g_paint.nextKill++ % _countof(g_paint.recentKills)] = k;
    const auto tier = static_cast<unsigned>(k.tier);
    Combo& combo = g_paint.combo[tier];
    combo.count = combo.count && k.at - combo.at <= kComboMs ? combo.count + 1 : 1;
    combo.at = k.at;

    float point[3]{};
    bool havePoint = ReadKillPoint(k, target, point);
    bool haveLethalDamage = false;
    bool foundGroup = false;
    for (int i = 0; i < g_paint.count; ++i) {
        Popup& p = g_paint.pops[cumulative ? g_paint.count - 1 - i : i];
        if (p.kind == PopKind::Combo && p.color == kTierColors[tier] && g_damageKillHud.mode != DamageKillPopupMode::Skulls)
            p.at = now - kKillMs;
        if (k.entity <= 0 || p.entity != k.entity) continue;
        const DWORD age = now - p.at;
        const bool group = cumulative && p.handle && age < kCumulativeMs;
        if (cumulative) {
            // Only the newest life can own this death, even when a despawn
            // has already made the current handle unavailable.
            const auto damageKind = k.tier == DamageKillTier::Common ? PopKind::CommonDamage : PopKind::Damage;
            if (p.kind != damageKind || foundGroup) continue;
            foundGroup = true;
            if (p.lethal || (k.handle && p.handle && k.handle != p.handle)) continue;
            if (group && !k.witch && damageKind == PopKind::Damage && k.entity <= 64
                && p.generation != SiDamageGeneration(k.entity)) continue;
        }
        if (!group && age > 240u) continue;
        if (group && p.kind == PopKind::Damage && k.tier != DamageKillTier::Common) {
            p.lethal = true;
            p.deathAt = k.at;
        }
        if (!havePoint) {
            memcpy(point, p.point, sizeof(point));
            havePoint = true;
        }
        if (p.kind == PopKind::CommonDamage && k.tier == DamageKillTier::Common
            && !g_damageKillHud.specialOnly && g_damageKillHud.ShowsDamage() && (group || age <= kCommonKillPairMs)) {
            p.lethal = true;
            p.deathAt = k.at;
            haveLethalDamage = true;
            if (group && static_cast<LONG>(k.at - p.at) > static_cast<LONG>(kCommonKillPairMs)) {
                // Death arrived before the final damage. Replace just this
                // provisional contribution when the actual amount arrives.
                p.prior = p.value;
                p.value = DamageSum(p.prior, EstimateCommonDamage(k.headshot));
                p.at = now;
                p.estimated = true;
                p.color = k.headshot ? kRed : kWhite;
                p.punch = k.headshot;
            } else if (p.estimated && k.headshot) {
                p.value = DamageSum(p.prior, EstimateCommonDamage(true));
                p.color = kRed;
                p.punch = true;
            }
        } else if (p.kind == PopKind::Damage && k.headshot) {
            p.color = kRed;
            p.punch = true;
        }
    }
    if (!havePoint && k.tier == DamageKillTier::Common) {
        if (LocalEyePos(point)) {
            float angles[3]{}, forward[3]{};
            EngGetViewAngles(angles);
            AngleVectors(angles[0], angles[1], forward);
            for (int i = 0; i < 3; ++i) point[i] += forward[i] * 155.f;
            havePoint = true;
        }
    }
    if (!havePoint) return;
    if (k.tier == DamageKillTier::Common && !haveLethalDamage && !g_damageKillHud.specialOnly && g_damageKillHud.ShowsDamage()) {
        // Death can arrive before the hit consumer or after the client entity disappears.
        // Keep one provisional number during the existing CI display delay.
        Push({{point[0], point[1], point[2]}, now, k.entity, EstimateCommonDamage(k.headshot),
              k.headshot ? kRed : kWhite, PopKind::CommonDamage, k.headshot, true, true,
              k.handle, 0, now, 0, k.at});
    }
    if (g_damageKillHud.mode != DamageKillPopupMode::DamageOnly)
        Push({{point[0], point[1], point[2]}, k.at, k.entity, combo.count, kTierColors[tier], PopKind::Combo,
              k.tier != DamageKillTier::Common});
    if (k.tier != DamageKillTier::Common && g_damageKillHud.rings) SetRing(k.entity, point, 0, k.at);
}

void DrawTile(int texture, int cells, int index, int x, int y, int size, COLORREF color, int alpha) {
    if (size < 1) return;
    const float cell = 1.f / cells;
    constexpr float inset = 0.5f / 512.f;
    const float u = (index % cells) * cell;
    const float v = (index / cells) * cell;
    SurfColor(GetRValue(color), GetGValue(color), GetBValue(color), alpha);
    SurfDrawTexturedUv(x, y, x + size, y + size, texture, u + inset, v + inset, u + cell - inset, v + cell - inset);
}

void DrawGlyphs(int texture, const char* text, float x, float y, float size, int align, COLORREF color, int alpha) {
    static constexpr float kAdvance[] = {.4688f,.3281f,.4531f,.4375f,.5000f,.4375f,.4531f,.4688f,.4688f,.4688f,.7344f,.3125f,.4375f};
    int glyphs[16]{};
    int count = 0;
    float width = 0;
    for (; *text && count < _countof(glyphs); ++text) {
        const int tile = *text == 'k' ? 10 : *text == '-' ? 11 : *text == '+' ? 12 : *text - '0';
        glyphs[count++] = tile;
        width += kAdvance[tile] * size;
    }
    if (align < 0) x -= width;
    if (align == 0) x -= width * .5f;
    for (int i = 0; i < count; ++i) {
        const int tile = glyphs[i];
        const float step = kAdvance[tile] * size;
        DrawTile(texture, 8, tile, static_cast<int>(x + (step - size) * .5f), static_cast<int>(y - size * .5f),
                 static_cast<int>(size), color, alpha);
        x += step;
    }
}

void PaintPop(const Popup& p, DWORD age, DWORD life, int glyphs, int sw, int sh, const float* eye, bool haveEye) {
    const bool damage = p.kind == PopKind::Damage || p.kind == PopKind::CommonDamage;
    if ((damage && !g_damageKillHud.ShowsDamage())
        || (p.kind == PopKind::CommonDamage && g_damageKillHud.specialOnly)
        || (p.kind == PopKind::Combo && g_damageKillHud.mode == DamageKillPopupMode::DamageOnly)
        || (p.kind == PopKind::Ring && !g_damageKillHud.rings)) return;
    float point[3]{p.point[0], p.point[1], p.point[2]};
    int scale = 1;
    if (haveEye) {
        const float dx = point[0] - eye[0], dy = point[1] - eye[1], dz = point[2] - eye[2];
        const float distance = sqrtf(dx * dx + dy * dy + dz * dz);
        scale = distance > 1450.f ? 4 : distance > 800.f ? 3 : distance > 340.f ? 2 : 1;
        const float inset = 16.f / (std::max)(42.f, distance);
        point[0] -= dx * inset;
        point[1] -= dy * inset;
        point[2] -= dz * inset;
    }
    float x, y, px, py;
    if (!LocalPlayWorldToScreen(point, &x, &y, sw, sh)) return;
    point[2] += 16.06f * scale;
    if (!LocalPlayWorldToScreen(point, &px, &py, sw, sh)) return;
    const float size = std::clamp(hypotf(px - x, py - y), sh * .012f, sh * .11f);
    const float t = static_cast<float>(age) / life;
    const float rise = t * (2.f - t);
    const int alpha = static_cast<int>(255.f * std::clamp((1.f - t) / .35f, 0.f, 1.f));
    const float spring = age < 240u ? (1.f - age / 240.f) * sinf(age * .025f) : 0.f;
    const float glyphSize = size * (1.f + spring * (p.punch ? .48f : .23f));
    if (p.kind == PopKind::Ring) {
        DrawTile(glyphs, 8, 13 + p.value, static_cast<int>(x + .62f * size - size * .5f),
                 static_cast<int>(y + (.78f - .70f * rise) * size - size * .5f), static_cast<int>(size), p.color, alpha);
        return;
    }
    char text[16]{};
    if (damage) {
        sprintf_s(text, "-%d", p.value);
        DrawGlyphs(glyphs, text, x + .46f * size, y - (.48f + 2.65f * rise) * size, glyphSize, 1, p.color, alpha);
    } else {
        const bool all = g_damageKillHud.ShowsDamage();
        if (g_damageKillHud.mode == DamageKillPopupMode::Skulls) strcpy_s(text, "k");
        else sprintf_s(text, "k+%d", (std::min)(99999, p.value));
        DrawGlyphs(glyphs, text, x - (all ? .42f : 0.f) * size, y - (.82f + 2.35f * rise) * size,
                   glyphSize, all ? -1 : 0, p.color, alpha);
    }
}

void GroupKills(const int (&raw)[kCkptZkN], int (&out)[3]) {
    out[0] = raw[0];
    out[1] = raw[1] + raw[2] + raw[3] + raw[4] + raw[5] + raw[6];
    out[2] = raw[7] + raw[8];
}

void UpdateCounter(DWORD now) {
    const auto mode = g_damageKillHud.counterMode;
    if (mode == DamageKillCounterMode::Campaign && (!g_paint.nextRead || static_cast<LONG>(now - g_paint.nextRead) >= 0)) {
        g_paint.nextRead = now + 100u;
        int raw[kCkptZkN]{};
        const int local = EngLocal();
        void* player = local > 0 ? EntGet(local) : nullptr;
        if (EntReadBlock(player, g_offMissionZombieKills, raw, sizeof(raw))
            && std::all_of(raw, raw + kCkptZkN, [](int n) { return n >= 0 && n <= 1000000; }))
            GroupKills(raw, g_paint.mission);
        if (CkptReadZombieKills(player, raw)) {
            GroupKills(raw, g_paint.checkpoint);
            if (!g_paint.haveCheckpoint) {
                for (int i = 0; i < 3; ++i) {
                    g_paint.startTotals[i] = (std::max)({g_paint.mission[i], g_paint.checkpoint[i], g_paint.eventKills[i]});
                    g_paint.startCheckpoint[i] = g_paint.checkpoint[i];
                    g_paint.startEvents[i] = g_paint.eventKills[i];
                }
                g_paint.haveCheckpoint = true;
            }
        }
    }
    for (int i = 0; i < 3; ++i) {
        const int checkpointDelta = g_paint.checkpoint[i] - g_paint.startCheckpoint[i];
        // The event stream and the checkpoint may describe the same kill.
        const int eventDelta = g_paint.eventKills[i] - g_paint.startEvents[i];
        const int live = (std::max)(eventDelta, checkpointDelta);
        int total = 0;
        if (mode == DamageKillCounterMode::Campaign) {
            total = (std::max)(g_paint.mission[i], g_paint.startTotals[i] + live);
        } else if (mode == DamageKillCounterMode::Persistent) {
            total = g_savedKills[i].load(std::memory_order_relaxed);
        } else {
            total = g_sessionKills[i].load(std::memory_order_relaxed);
        }
        if (total != g_paint.totals[i]) {
            g_paint.pulse[i] = total > g_paint.totals[i] ? now : 0;
            g_paint.totals[i] = total;
        }
    }
}

void PaintCounter(DWORD now, int glyphs, int sw, int sh, bool preview) {
    if (!preview) UpdateCounter(now);
    const int skulls = SurfHudMat(kSkullMaterial);
    if (skulls < 0) return;
    // The original Scripted HUD uses 25-unit image boxes on a 480-unit canvas.
    const float scale = sh / 480.f;
    const int box = static_cast<int>(25.f * scale + .5f);
    const float y = (sh - box) * (static_cast<float>(g_counterY) / kPositionUnits);
    constexpr float skullWidth = 9.18f, skullGap = 4.40f, digitWidth = 5.30f, digitStep = 6.85f, groupGap = 16.f;
    char digits[3][16]{};
    float groupWidth[3]{};
    float width = 2 * groupGap;
    constexpr int sample[] = {42, 8, 2};
    for (int i = 0; i < 3; ++i) {
        const int len = sprintf_s(digits[i], "%d", preview ? sample[i] : g_paint.totals[i]);
        groupWidth[i] = skullWidth + skullGap + digitWidth + (len - 1) * digitStep;
        width += groupWidth[i];
    }
    float left = (std::max)(0.f, sw / scale - width) * (static_cast<float>(g_counterX) / kPositionUnits);
    for (int i = 0; i < 3; ++i) {
        const DWORD elapsed = !preview && g_paint.pulse[i] ? now - g_paint.pulse[i] : 300u;
        const int frame = elapsed < 29 ? 1 : elapsed < 88 ? 2 : elapsed < 175 ? 3 : elapsed < 255 ? 4 : 0;
        const int skullX = static_cast<int>((left + skullWidth * .5f) * scale - box * .5f);
        DrawTile(skulls, 4, i * 5 + frame, skullX, static_cast<int>(y), box, RGB(255,255,255), 255);
        const float first = left + skullWidth + skullGap + digitWidth * .5f;
        for (int d = 0; digits[i][d]; ++d) {
            const int x = static_cast<int>((first + d * digitStep) * scale - box * .5f);
            DrawTile(glyphs, 8, 34 + digits[i][d] - '0', x, static_cast<int>(y), box, kTierColors[i], 255);
        }
        left += groupWidth[i] + groupGap;
    }
}

void Save(FILE* f) {
    fprintf(f, "script_damage_kills=%d\nscript_damage_kills_mode=%d\nscript_damage_kills_counter=%d\nscript_damage_kills_rings=%d\nscript_damage_kills_counter_mode=%d\nscript_damage_kills_counter_x=%d\nscript_damage_kills_counter_y=%d\n",
        g_damageKillHud.enabled, g_damageKillHud.mode == DamageKillPopupMode::DamageOnly ? 4 : static_cast<int>(g_damageKillHud.mode), g_damageKillHud.counter, g_damageKillHud.rings,
        static_cast<int>(g_damageKillHud.counterMode), g_counterX, g_counterY);
    fprintf(f, "script_damage_kills_special_only=%d\n", g_damageKillHud.specialOnly);
    fprintf(f, "script_damage_kills_cumulative=%d\n", g_damageKillHud.cumulative);
}

void Load(const char* key, const char* value) {
    int v;
    if (strncmp(key, "script_damage_kills", 19) || sscanf(value, "%d", &v) != 1) return;
    if (!strcmp(key, "script_damage_kills")) g_damageKillHud.enabled = v != 0;
    else if (!strcmp(key, "script_damage_kills_mode") && v >= 0 && v <= 2)
        g_damageKillHud.mode = static_cast<DamageKillPopupMode>(v);
    else if (!strcmp(key, "script_damage_kills_mode") && v == 3) {
        // The first development build saved cumulative damage as a fourth content choice.
        g_damageKillHud.mode = DamageKillPopupMode::All;
        g_damageKillHud.cumulative = true;
    }
    else if (!strcmp(key, "script_damage_kills_mode") && v == 4) g_damageKillHud.mode = DamageKillPopupMode::DamageOnly;
    else if (!strcmp(key, "script_damage_kills_special_only")) g_damageKillHud.specialOnly = v != 0;
    else if (!strcmp(key, "script_damage_kills_cumulative")) g_damageKillHud.cumulative = v != 0;
    else if (!strcmp(key, "script_damage_kills_counter")) g_damageKillHud.counter = v != 0;
    else if (!strcmp(key, "script_damage_kills_rings")) g_damageKillHud.rings = v != 0;
    else if (!strcmp(key, "script_damage_kills_counter_x")) g_counterX = std::clamp(v, 0, kPositionUnits);
    else if (!strcmp(key, "script_damage_kills_counter_y")) g_counterY = std::clamp(v, 0, kPositionUnits);
    else if (!strcmp(key, "script_damage_kills_counter_mode") && v >= 0 && v < static_cast<int>(DamageKillCounterMode::Count))
        g_damageKillHud.counterMode = static_cast<DamageKillCounterMode>(v);
}

struct SettingsRegistration {
    SettingsRegistration() { SkeetoSettingsRegister({"damage_kill_hud", Save, Load}); }
} g_registration;
} // namespace

void DamageKillHudReset() {
    AcquireSRWLockExclusive(&g_inboxLock);
    g_inboxCount = 0;
    for (auto& kills : g_eventKills) kills = 0;
    for (auto& death : g_recentCounts) death = {};
    g_nextCount = 0;
    ++g_generation;
    ReleaseSRWLockExclusive(&g_inboxLock);
}

void DamageKillHudOnChapter(bool sameMap) {
    const auto mode = g_damageKillHud.counterMode;
    if (mode == DamageKillCounterMode::ChapterWipe || (mode == DamageKillCounterMode::Chapter && !sameMap))
        ClearSessionKills();
    if (mode == DamageKillCounterMode::Persistent)
        g_saveRequested.store(true, std::memory_order_release);
}

void DamageKillHudOnMissionLost() {
    if (g_damageKillHud.counterMode == DamageKillCounterMode::ChapterWipe)
        ClearSessionKills();
}

void DamageKillHudOnDisconnect() {
    ClearSessionKills();
    DamageKillHudReset();
}

void DamageKillHudSyncCounterSettings() {
    const bool enabled = DamageKillHudWanted() && g_damageKillHud.counter
        && g_damageKillHud.counterMode == DamageKillCounterMode::Persistent;
    const bool was = g_persistentWanted.exchange(enabled, std::memory_order_acq_rel);
    if (enabled && !was) g_loadRequested.store(true, std::memory_order_release);
    if (!enabled && was) g_saveRequested.store(true, std::memory_order_release);
}

void DamageKillHudCounterWorker(bool flush) {
    const bool load = g_loadRequested.exchange(false, std::memory_order_acq_rel);
    const bool save = g_saveRequested.exchange(false, std::memory_order_acq_rel) || flush;
    const bool dirty = g_counterDirty.load(std::memory_order_acquire);
    if (!(load && !g_counterLoaded) && !(save && dirty)) return;

    char dir[MAX_PATH]{};
    SkeetoGameRoot(dir, sizeof(dir));
    if (!dir[0]) return;
    char path[MAX_PATH]{}, temp[MAX_PATH]{};
    if (sprintf_s(path, "%s\\skeeto_3d_kill_stats.dat", dir) < 0
        || sprintf_s(temp, "%s.tmp", path) < 0) return;

    if (!g_counterLoaded) {
        FILE* file = nullptr;
        const errno_t status = fopen_s(&file, path, "r");
        if (status == ENOENT) {
            g_counterLoaded = true;
        } else if (!status) {
            long long counts[3]{};
            const bool valid = fscanf_s(file, "version=1\nci=%lld\nsi=%lld\nboss=%lld",
                &counts[0], &counts[1], &counts[2]) == 3;
            fclose(file);
            if (!valid) return;
            for (unsigned i = 0; i < 3; ++i)
                IncrementKill(g_savedKills[i], static_cast<int>(std::clamp(counts[i], 0LL, static_cast<long long>(INT_MAX))));
            g_counterLoaded = true;
        } else {
            return;
        }
    }

    if (!save || !g_counterDirty.exchange(false, std::memory_order_acq_rel)) return;
    FILE* file = nullptr;
    if (!fopen_s(&file, temp, "w")) {
        const bool written = fprintf(file, "version=1\nci=%d\nsi=%d\nboss=%d\n",
            g_savedKills[0].load(std::memory_order_relaxed), g_savedKills[1].load(std::memory_order_relaxed),
            g_savedKills[2].load(std::memory_order_relaxed)) > 0;
        const bool closed = fclose(file) == 0;
        if (written && closed && MoveFileExA(temp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return;
        DeleteFileA(temp);
    }
    g_counterDirty.store(true, std::memory_order_release);
}

void DamageKillHudResetCounterPosition() {
    g_counterX = kDefaultCounterX;
    g_counterY = kDefaultCounterY;
}

void DamageKillHudNudgeCounter(int dx, int dy) {
    int sw = 0, sh = 0;
    if (!SurfGetScreenSize(&sw, &sh) || sw <= 0 || sh <= 0) return;
    g_counterX = std::clamp(g_counterX + dx * kPositionUnits / sw, 0, kPositionUnits);
    g_counterY = std::clamp(g_counterY + dy * kPositionUnits / sh, 0, kPositionUnits);
    RequestDeferredSettingsSave(GetTickCount() + 400u);
}

void DamageKillHudResetDefaults() {
    DamageKillHudResetCounterPosition();
    g_damageKillHud = {};
    DamageKillHudReset();
}

void DamageKillHudOnSpecialHeadImpact(int entity) {
    SyncReset();
    const DWORD now = SkeetoAnimationMs();
    g_paint.headImpactAt = now;
    g_paint.headImpactEntity = entity;
    for (int i = g_paint.count - 1; i >= 0; --i) {
        Popup& p = g_paint.pops[i];
        if (p.kind == PopKind::Damage && p.entity == entity && now - p.at <= 80u) {
            p.color = kRed;
            p.punch = true;
            break;
        }
    }
}

void DamageKillHudOnCommonImpact(int entity, const float* point, bool headshot) {
    if (g_damageKillHud.specialOnly || !DamageKillHudNeedsCommonImpact() || !HasPoint(point)) return;
    SyncReset();
    const DWORD now = SkeetoAnimationMs();
    void* target = nullptr;
    for (const Kill& kill : g_paint.recentKills) {
        if (kill.entity != entity || kill.tier != DamageKillTier::Common || now - kill.at >= kCommonImpactHoldMs) continue;
        if (!kill.handle) return;
        if (!target) target = EntGet(entity);
        if (!target || kill.handle == EntGetRefHandle(target)) return;
    }
    AddDamage(entity, point, EstimateCommonDamage(headshot), headshot, now, PopKind::CommonDamage, true, target);
}

bool DamageKillHudOnCommonDamage(int entity, const float* point, int damage, bool headshot) {
    if (g_damageKillHud.specialOnly || !DamageKillHudNeedsCommonImpact()) return false;
    SyncReset();
    const DWORD now = SkeetoAnimationMs();
    for (int i = g_paint.count - 1; i >= 0; --i) {
        Popup& p = g_paint.pops[i];
        if (p.entity != entity || p.kind != PopKind::CommonDamage || !p.lethal
            || now - (p.handle ? p.deathAt : p.at) > kCommonImpactHoldMs)
            continue;
        if (p.handle && point && EntGetRefHandle(EntGet(entity)) != p.handle) break;
        if (p.handle) p.at = now;
        p.value = DamageSum(p.estimated ? p.prior : p.value, damage);
        const bool critical = headshot || (!p.estimated && p.punch);
        p.estimated = false;
        p.color = critical ? kRed : kWhite;
        p.punch = critical;
        return true;
    }
    if (!HasPoint(point)) return false;
    AddDamage(entity, point, damage, headshot, now, PopKind::CommonDamage);
    return true;
}

void DamageKillHudOnSpecialDamage(int entity, void* target, const float* point, int damage, int remainingHp, bool witch, int serverHitgroup) {
    if (!DamageKillHudNeedsSpecialDamage() || !HasPoint(point)) return;
    SyncReset();
    const DWORD now = SkeetoAnimationMs();
    if (g_damageKillHud.ShowsDamage()) {
        const bool headshot = serverHitgroup >= 0 ? serverHitgroup == 1
            : entity > 0 && g_paint.headImpactEntity == entity && now - g_paint.headImpactAt <= 80u;
        AddDamage(entity, point, damage, headshot, now, PopKind::Damage, false, target);
        if (headshot) g_paint.headImpactEntity = 0;
    }
    if (!g_damageKillHud.rings || !target) return;
    int maxHp = 0;
    const bool serverWitchHp = witch && serverHitgroup >= 0 && ListenReadWitchHealth(entity, &remainingHp, &maxHp);
    if (!serverWitchHp) {
        if (remainingHp < 0 && !EntRead(target, witch ? g_offHealthCommon : g_offHealth, &remainingHp)) return;
        if (witch) maxHp = CvarGetIntRange("z_witch_health", 1, 100000, 1000);
        else EntRead(target, g_offMaxHealth, &maxHp);
    }
    if (remainingHp >= 0 && maxHp > 0) {
        const int step = remainingHp == 0 ? 0 : std::clamp(static_cast<int>(20.f * remainingHp / maxHp + .5f), 1, 20);
        SetRing(entity, point, step, now);
    }
}

void DamageKillHudOnKill(DamageKillTier tier, int entity, const float* point, bool headshot, bool witch) {
    if (!DamageKillHudWanted() || g_optPauseSampling) return;
    if (tier == DamageKillTier::Common && entity <= 0) return;
    Kill k{{}, SkeetoAnimationMs(), entity, tier, headshot, witch};
    if (HasPoint(point)) memcpy(k.point, point, sizeof(k.point));
    AcquireSRWLockExclusive(&g_inboxLock);
    bool duplicate = false;
    // Common kills have a single event source. Do not drop a new kill
    // merely because a busy server recycled the same entity index.
    if (entity > 0 && tier != DamageKillTier::Common) {
        for (const Kill& previous : g_recentCounts) {
            if (previous.entity == entity && previous.tier == tier
                && k.at - previous.at < (tier == DamageKillTier::Boss ? 3000u : 250u)) {
                duplicate = true;
                break;
            }
        }
        if (!duplicate) g_recentCounts[g_nextCount++ % _countof(g_recentCounts)] = k;
    }
    if (!duplicate) {
        const auto index = static_cast<unsigned>(tier);
        // Preserve the event history when switching to Campaign mid-chapter.
        if (g_eventKills[index] < INT_MAX) ++g_eventKills[index];
        if (g_damageKillHud.counter && g_damageKillHud.counterMode != DamageKillCounterMode::Campaign)
            CollectKill(index);
    }
    const bool skipPopup = tier == DamageKillTier::Common && g_damageKillHud.specialOnly
        && g_damageKillHud.mode == DamageKillPopupMode::DamageOnly;
    if (!skipPopup && g_inboxCount < kMaxPops) g_inbox[g_inboxCount++] = k;
    ReleaseSRWLockExclusive(&g_inboxLock);
}

void DamageKillHudPaint(bool worldVisible, bool screenVisible) {
    const bool counterEnabled = DamageKillHudWanted() && g_damageKillHud.counter;
    const bool preview = screenVisible && (HudMenuPage(kMenuPageDamageKillHud)
        || HudLayoutPeer(counterEnabled, kMenuPageDamageKillHud));
    const bool liveSession = DamageKillHudWanted() && !g_optPauseSampling && FeedbackLocalSurvivorActive();
    if (!liveSession && !preview) return;
    const DWORD now = SkeetoAnimationMs();
    if (liveSession) {
        Kill deaths[kMaxPops];
        const unsigned count = DrainKills(deaths);
        for (unsigned i = 0; i < count; ++i) ApplyKill(deaths[i], now);
    }
    int sw = 0, sh = 0;
    worldVisible = worldVisible && liveSession;
    const bool showCounter = preview || (liveSession && screenVisible && counterEnabled);
    if ((!worldVisible || !g_paint.count) && !showCounter) return;
    if (!MenuEnsureSurf() || !SurfGetScreenSize(&sw, &sh)) return;
    const int glyphs = SurfHudMat(kGlyphMaterial);
    if (glyphs < 0) return;
    float eye[3]{};
    const bool haveEye = worldVisible && g_paint.count > 0 && LocalEyePos(eye);
    int live = 0;
    for (int i = 0; i < g_paint.count; ++i) {
        const Popup p = g_paint.pops[i];
        const bool commonHit = p.kind == PopKind::CommonDamage;
        const bool cumulative = p.handle != 0;
        // Delay only the first CI hit. Reapplying the hold on every hit would
        // hide the entire number for as long as hits are arriving.
        DWORD hold = commonHit ? kCommonImpactHoldMs : 0;
        if (cumulative) hold -= (std::min)(hold, p.at - p.firstAt);
        const DWORD life = cumulative ? kCumulativeMs - hold : commonHit || p.kind == PopKind::Damage ? kDamageMs
            : p.kind == PopKind::Combo ? kKillMs : p.value ? kRingMs : kEmptyRingMs;
        const DWORD age = now - p.at;
        if (age >= life + hold) continue;
        g_paint.pops[live++] = p;
        if (worldVisible && age >= hold) PaintPop(p, age - hold, life, glyphs, sw, sh, eye, haveEye);
    }
    g_paint.count = live;
    if (showCounter) PaintCounter(now, glyphs, sw, sh, preview);
}
