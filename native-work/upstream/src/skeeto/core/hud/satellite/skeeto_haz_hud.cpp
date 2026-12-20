#include "hud/satellite/skeeto_haz_hud.h"
#include "hud/satellite/skeeto_haz_hud_bus_externs.h"
#include "clientux/system/skeeto_throw_land.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/helpers/skeeto_memread.h"
#include "clientux/listen/skeeto_listen_local_externs.h"
#include "hud/satellite/skeeto_hud.h"
#include "bus/skeeto_host.h"
#include "shared/skeeto_ui_text.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>

static unsigned long g_hazHudFontId = 0;
static int g_hazHudFontTall = 0;
static constexpr int kHazZoneMax = 8;
// kHazMolotov / kHazBileGround / kHazSpitGround — see skeeto_throw_land.h
struct HazZoneSlot {
	int type = 0;
	float end = 0.f;
	float start = 0.f;
};
static HazZoneSlot g_hazZones[kHazZoneMax]{};

namespace {
constexpr float kStockAcidLifetime = 7.f; // CInsectSwarm::GetFlameLifetime
constexpr float kStockFireLifetime = 15.f; // inferno_flame_lifetime stock default
constexpr int kGroundSlice = 256;
constexpr DWORD kGroundIntervalMs = 32;
struct GroundHazard {
	int kind;
	unsigned handle;
	float seenAt, duration;
	bool visible;
};
GroundHazard g_groundHazards[kHazZoneMax]{};
int g_groundCursor = 1;
DWORD g_groundScanAt = 0;

float GroundDuration(int kind) {
	if (kind == kHazSpitGround) return kStockAcidLifetime;
	// The server-only variable is valid in our listen process, not on a
	// client joined to a dedicated server. A duration is not an end timestamp.
	int n = 0;
	float f = 0.f;
	if (ListenIsHost() && CvarReadPair(CvarFind("inferno_flame_lifetime"), &n, &f)
		&& std::isfinite(f) && f > 0.f)
		return f;
	return kStockFireLifetime;
}

struct GroundClass {
	const char* name;
	int kind;
	ClientClass* known = nullptr;
	int fireCount = -1;
};
GroundClass* GroundHazardClass(ClientClass* cc) {
	static GroundClass classes[]{
		{"DT_Inferno", kHazMolotov}, {"DT_InsectSwarm", kHazSpitGround}
	};
	if (!cc) return nullptr;
	for (auto& entry : classes) {
		if (entry.known == cc) return &entry;
		if (!entry.known && cc->table && cc->table->name && !strcmp(cc->table->name, entry.name)) {
			entry.known = cc;
			entry.fireCount = FindOffset(cc->table, "m_fireCount");
			return &entry;
		}
	}
	return nullptr;
}

void UpdateGroundHazards(float now) {
	if (!g_entlist || (!g_optHazMolotov && !g_optHazSpitter) || !std::isfinite(now)) return;
	const DWORD tick = GetTickCount();
	if (g_groundScanAt && LONG(tick - g_groundScanAt) < 0) return;
	g_groundScanAt = tick + kGroundIntervalMs;
	for (auto& hazard : g_groundHazards) {
		if (!hazard.handle) continue;
		if (!EntFromHandleStrict(static_cast<int>(hazard.handle))) hazard = {};
		else hazard.visible = !EntNetDormant(hazard.handle & 0xfff);
	}
	const int highest = (std::min)(EntHighestIndex(), 2047);
	if (highest < 1) return;
	const int localIndex = g_optHazMolotov ? EngLocal() : 0;
	void* local = localIndex > 0 ? EntGet(localIndex) : nullptr;
	if (g_groundCursor > highest) g_groundCursor = 1;
	const int scans = (std::min)(highest, kGroundSlice);
	GroundHazard* free = nullptr;
	for (int i = 0; i < scans; ++i) {
		if (!free) {
			for (auto& hazard : g_groundHazards)
				if (!hazard.handle) { free = &hazard; break; }
			if (!free) break;
		}
		const int index = g_groundCursor;
		if (++g_groundCursor > highest) g_groundCursor = 1;
		const GroundClass* cls = GroundHazardClass(EntClientClass(index));
		if (!cls || (cls->kind == kHazMolotov ? !g_optHazMolotov : !g_optHazSpitter)
			|| EntNetDormant(index)) continue;
		void* entity = EntGet(index);
		int fireCount = 0;
		if (!EntRead(entity, cls->fireCount, &fireCount) || fireCount <= 0) continue;
		// Preserve the existing own-throw scope for the Molotov HUD.
		if (cls->kind == kHazMolotov) {
			int owner = 0;
			if (!local || !EntRead(entity, g_offOwnerEntity, &owner)
				|| EntFromHandleStrict(owner) != local) continue;
		}
		const unsigned handle = static_cast<unsigned>(EntGetRefHandle(entity));
		if (!handle || handle == ~0u || (handle & 0xfffu) != unsigned(index)) continue;
		bool tracked = false;
		for (const auto& hazard : g_groundHazards)
			if (hazard.handle == handle) { tracked = true; break; }
		if (!tracked) {
			*free = {cls->kind, handle, now, GroundDuration(cls->kind), true};
			free = nullptr;
		}
	}
}
} // namespace
void HazHudResetPos() {
	g_hazHudAlign = 3;
	g_hazHudOffX = 0;
	g_hazHudOffY = 300;
	g_hazHudAbs = false;
}
void HazHudClearZones() {
	for (auto& hazard : g_groundHazards) hazard = {};
	g_groundCursor = 1;
	g_groundScanAt = 0;
	for (int i = 0; i < kHazZoneMax; ++i)
		g_hazZones[i] = {};
}

void HazHudClearKind(int kind) {
	for (auto& hazard : g_groundHazards)
		if (hazard.kind == kind) hazard = {};
	for (int i = 0; i < kHazZoneMax; ++i) {
		if (g_hazZones[i].type == kind)
			g_hazZones[i] = {};
	}
}

void HazHudNudgeScreen(int dx, int dy) {
	HudNudgeAbs(&g_hazHudAbs, &g_hazHudOffX, &g_hazHudOffY, g_hazHudAlign, dx, dy);
}
void ClampHazHud() { ClampHud6(&g_hazHudAlign, &g_hazHudOffX, &g_hazHudOffY, &g_hazHudFont, g_hazHudAbs); }

bool HazHudThrowNotifyWanted() {
	return g_optHazBileJar;
}

static float HazBileJarLifetimeCvar() {
	// Ground lure ≈ 20s; no dedicated replicated cvar — use infected-bot duration as hint.
	int n = CvarGetIntRange("vomitjar_duration_infected_bot", 5, 60, 20);
	if (n < 5) n = 20;
	return (float)n;
}

void HazHudOnThrow(int kind, const float* land, float flightSec) {
	(void)land;
	if (kind != kHazBileGround || !g_optHazBileJar) return;
	if (flightSec < 0.f) flightSec = 0.f;
	if (flightSec > 8.f) flightSec = 8.f;
	const float now = EngClientCurTime();
	const float life = HazBileJarLifetimeCvar();
	if (life < 1.f) return;
	const float start = now + flightSec;
	// Shift FIFO when full.
	for (int i = kHazZoneMax - 1; i > 0; --i)
		g_hazZones[i] = g_hazZones[i - 1];
	g_hazZones[0].type = kind;
	g_hazZones[0].start = start;
	g_hazZones[0].end = start + life;
}

static void HazHudPruneZones(float now) {
	for (int i = 0; i < kHazZoneMax; ++i) {
		if (g_hazZones[i].type && g_hazZones[i].end <= now)
			g_hazZones[i] = {};
	}
}

void HazHudInvalidateFont() {
	g_hazHudFontId = 0;
	g_hazHudFontTall = 0;
}
static void HazHudEnsureFonts() {
	ClampHazHud();
	const int flags = kFontFlagAntiAlias | kFontFlagDropShadow | kFontFlagOutline;
	const int want = HudFontPx(g_hazHudFont);
	if (!g_hazHudFontId || g_hazHudFontTall != want) {
		static SurfOwnedHudFont damageFont;
		unsigned long f = SurfAcquireOwnedHudFont(damageFont, want, 600, flags);
		if (f) { g_hazHudFontId = f; g_hazHudFontTall = want; }
	}
}

static void HazHudDrawTagIcon(int x, int y, int kind, float frac) {
	const int s = 18;
	if (kind == kHazMolotov) {
		// Ember seal — hex-ish with inner spark.
		const int cr = 255, cg = 140, cb = 40;
		SurfColor(20, 10, 4, 200);
		SurfFill(x, y + 4, x + s, y + s - 2);
		SurfColor(cr, cg, cb, 220);
		SurfLine(x + s / 2, y + 2, x + s - 2, y + s / 2);
		SurfLine(x + s - 2, y + s / 2, x + s / 2, y + s - 2);
		SurfLine(x + s / 2, y + s - 2, x + 2, y + s / 2);
		SurfLine(x + 2, y + s / 2, x + s / 2, y + 2);
		const int fy = y + s - 3 - (int)((s - 6) * frac + 0.5f);
		SurfColor(255, 220, 120, 240);
		SurfFill(x + 4, fy, x + s - 4, fy + 2);
	} else if (kind == kHazBileGround) {
		const int cr = 120, cg = 230, cb = 70;
		SurfColor(8, 18, 6, 200);
		SurfFill(x + 3, y + 2, x + s - 3, y + s - 4);
		SurfColor(cr, cg, cb, 220);
		SurfLine(x + 3, y + 2, x + s - 3, y + 2);
		SurfLine(x + s - 3, y + 2, x + s - 3, y + s - 4);
		SurfLine(x + s - 3, y + s - 4, x + 3, y + s - 4);
		SurfLine(x + 3, y + s - 4, x + 3, y + 2);
		const int fillH = (int)((s - 8) * frac + 0.5f);
		if (fillH > 0)
			SurfFill(x + 5, y + s - 5 - fillH, x + s - 5, y + s - 5);
		SurfColor(cr, cg, cb, 200);
		SurfFill(x + s / 2 - 1, y + s - 3, x + s / 2 + 2, y + s);
	} else if (kind == kHazSpitGround) {
		// Acid vial: angular cyan-green frame with a draining core.
		const int cr = 78, cg = 238, cb = 190;
		SurfColor(3, 20, 17, 210);
		SurfFill(x + 2, y + 3, x + s - 2, y + s - 2);
		SurfColor(cr, cg, cb, 225);
		SurfLine(x + 5, y + 1, x + s - 5, y + 1);
		SurfLine(x + 2, y + 4, x + 5, y + 1);
		SurfLine(x + s - 5, y + 1, x + s - 2, y + 4);
		SurfLine(x + 2, y + 4, x + 2, y + s - 3);
		SurfLine(x + s - 2, y + 4, x + s - 2, y + s - 3);
		const int fillH = (int)((s - 8) * frac + 0.5f);
		if (fillH > 0) {
			SurfColor(cr, cg, cb, 210);
			SurfFill(x + 5, y + s - 4 - fillH, x + s - 5, y + s - 4);
		}
		SurfColor(205, 255, 238, 230);
		SurfFill(x + s / 2 - 1, y + 5, x + s / 2 + 1, y + 7);
	}
}

void HazHudPaint() {
	const bool hazOn = g_optHazMolotov || g_optHazBileJar || g_optHazSpitter;
	const bool preview = HudMenuPage(30);
	const bool layoutPeer = HudLayoutPeer(hazOn, 30);
	if (!preview && !HudWantsDraw(hazOn, 30)) return;
	if (!g_run.load(std::memory_order_relaxed)) return;
	if (!SkeetoFeaturesOn()) return;
	if (!g_engine || !EngInGame() || EngDrawingLoading()) return;
	if (!MenuEnsureSurf()) return;
	HazHudEnsureFonts();
	if (!g_hazHudFontId) return;

	const float now = EngClientCurTime();
	HazHudPruneZones(now);
	UpdateGroundHazards(now);

	struct Row { int kind; float rem; float dur; bool estimated; wchar_t label[16]; };
	Row rows[kHazZoneMax]{};
	int rowN = 0;

	auto addGroundRows = [&](int kind, bool enabled, const wchar_t* label, float previewLife) {
		const int first = rowN;
		if (enabled) {
			for (const auto& hazard : g_groundHazards) {
				if (rowN == kHazZoneMax) break;
				if (hazard.kind != kind || !hazard.visible) continue;
				auto& row = rows[rowN++];
				row.kind = kind;
				row.rem = hazard.duration - (now - hazard.seenAt);
				row.dur = hazard.duration;
				row.estimated = true;
				wcsncpy(row.label, label, 15);
			}
		}
		if ((preview || layoutPeer) && rowN == first && rowN < kHazZoneMax) {
			auto& row = rows[rowN++];
			row.kind = kind;
			row.rem = previewLife * .65f;
			row.dur = previewLife;
			row.estimated = true;
			wcsncpy(row.label, label, 15);
		}
	};
	if (g_optHazMolotov || preview || layoutPeer)
		addGroundRows(kHazMolotov, g_optHazMolotov, UiText(UiId::Text_46733245, L"地面燃烧"), kStockFireLifetime);
	if (g_optHazBileJar || preview || layoutPeer) {
		for (int i = 0; i < kHazZoneMax && rowN < kHazZoneMax; ++i) {
			if (g_hazZones[i].type != kHazBileGround) continue;
			if (now < g_hazZones[i].start) continue;
			float rem = g_hazZones[i].end - now;
			if (rem <= 0.03f) continue;
			float dur = g_hazZones[i].end - g_hazZones[i].start;
			if (dur < 0.5f) dur = HazBileJarLifetimeCvar();
			rows[rowN].kind = kHazBileGround;
			rows[rowN].rem = rem;
			rows[rowN].dur = dur;
			wcsncpy(rows[rowN].label, UiText(UiId::Text_bfc75a75, L"地面胆汁"), 15);
			++rowN;
		}
		if ((preview || layoutPeer) && rowN < kHazZoneMax) {
			bool have = false;
			for (int j = 0; j < rowN; ++j)
				if (rows[j].kind == kHazBileGround) have = true;
			if (!have) {
				rows[rowN].kind = kHazBileGround;
				rows[rowN].rem = 14.f;
				rows[rowN].dur = 20.f;
				wcsncpy(rows[rowN].label, UiText(UiId::Text_bfc75a75, L"地面胆汁"), 15);
				++rowN;
			}
		}
	}
	if (g_optHazSpitter || preview || layoutPeer)
		addGroundRows(kHazSpitGround, g_optHazSpitter, UiText(UiId::Text_95651b7a, L"酸液残留"), kStockAcidLifetime);
	if (!rowN) return;

	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh)) return;

	const int sc = g_hazHudScale;

	const int rowH = HudScalePx(30, sc);
	const int padX = HudScalePx(10, sc), padY = HudScalePx(8, sc);
	const int iconW = 22;
	const int barW = 88;
	const int panelW = padX * 2 + iconW + 8 + 72 + 8 + barW;
	const int panelH = padY * 2 + rowN * rowH + (rowN > 1 ? (rowN - 1) * 4 : 0);
	int x = 0, y = 0;
	HudFinalizePos(&g_hazHudAbs, &g_hazHudOffX, &g_hazHudOffY, g_hazHudAlign, sw, sh, panelW, panelH, &x, &y);

	// Ticket rail — colored spine, not glass stripe.
	SurfColor(6, 10, 14, 170);
	SurfFill(x + 3, y, x + panelW - 3, y + panelH);
	int ry = y + padY;
	for (int r = 0; r < rowN; ++r) {
		int cr = 200, cg = 200, cb = 200;
		if (rows[r].kind == kHazMolotov) { cr = 255; cg = 150; cb = 50; }
		else if (rows[r].kind == kHazBileGround) { cr = 140; cg = 230; cb = 80; }
		else if (rows[r].kind == kHazSpitGround) { cr = 78; cg = 238; cb = 190; }
		else { cr = 180; cg = 255; cb = 100; }
		SurfColor(cr, cg, cb, 200);
		SurfFill(x, ry, x + 4, ry + rowH - 2);
		float frac = (rows[r].dur > 0.01f) ? (rows[r].rem / rows[r].dur) : 0.f;
		if (frac < 0.f) frac = 0.f;
		if (frac > 1.f) frac = 1.f;
		HazHudDrawTagIcon(x + padX, ry + 4, rows[r].kind, frac);
		wchar_t sec[12]{};
		if (rows[r].estimated && rows[r].rem <= 0.03f)
			wcscpy_s(sec, L"…"); // Still present; the server's end timestamp is not replicated.
		else
			swprintf_s(sec, 12, rows[r].estimated ? L"~%.1f" : L"%.1f", rows[r].rem);
		SurfTextAt(g_hazHudFontId, x + padX + iconW + 4, ry + 4, RGB(cr, cg, cb), rows[r].label);
		if (g_hazHudFontTall > 0)
			SurfTextAt(g_hazHudFontId, x + padX + iconW + 4, ry + 4 + g_hazHudFontTall - 2, RGB(200, 210, 220), sec);
		const int bx = x + panelW - padX - barW;
		const int by = ry + rowH / 2;
		SurfColor(255, 255, 255, 28);
		SurfFill(bx, by, bx + barW, by + 3);
		const int fw = (int)(barW * frac + 0.5f);
		if (fw > 0)
			SurfFill(bx, by, bx + fw, by + 3);
		ry += rowH + 4;
	}
	if (preview) {
		SurfColor(200, 220, 255, 120);
		SurfOutline(x, y, x + panelW, y + panelH);
	}
}





