#include "view/skeeto_cf_xhair.h"
#include "shared/skeeto_animation_clock.h"

#include "view/skeeto_cf_crosshair.h"
#include "view/skeeto_cf_melee.h"
#include "view/skeeto_xhair_palette.h"
#include "view/skeeto_xhair_engine.h"
#include "view/skeeto_xhair_runtime.h"
#include "view/skeeto_xhair_runtime_state.h"
#include "bus/skeeto_host.h"
#include "bus/skeeto_proxy_bridge.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/helpers/skeeto_memread.h"
#include "hud/satellite/skeeto_hud.h"
#include "settings/skeeto_settings_registry.h"
#include "shared/skeeto_runtime.h"

#include <cmath>
#include <cstdio>
#include <cstring>

// ============================== 状态 ==============================
static bool g_optCfXhair = false;
static constexpr bool kCfXhairArtDefault = true;
static bool g_cfXhairArt = kCfXhairArtDefault;
static int g_cfXhairHold = 150;
static XhairTune g_cfXhairTune = {1, 100, 8, 4, 2, 0, 1, 100};
static int g_cfXhairSel = 1;
static int g_cfXhairStyle = 0;
static int g_cfXhairShotgunGap = 12;
static int g_cfXhairShotgunRing = 100;
static std::atomic<DWORD> g_cfXhairHitAt{0};
static skcfhair::HitTimeline g_cfXhairTimeline{};
static skcfhair::Motion g_cfXhairMotion{};
static std::atomic_int g_cfMeleeWeapon{0};
static std::atomic_bool g_cfMeleeReady{false};
// Paint requests the shared engine crosshair override only while CF can draw.
static bool g_cfXhairHideApplied = false;

// 样式名：0..4 复用静态准星前 5 个样式，5 为点状十字。
static const wchar_t* CfStyleDisplayName(int style) {
	switch (style) {
	case 0: return UiText(UiId::Text_c1adb402, L"十字");
	case 1: return UiText(UiId::Text_fabef1d2, L"十字+点");
	case 2: return UiText(UiId::Text_3b27f5aa, L"点");
	case 3: return UiText(UiId::CfXhairRing, L"圆环");
	case 4: return UiText(UiId::Text_02ead771, L"圆环+点");
	default: return UiText(UiId::CfXhairDotted, L"点状十字");
	}
}

// ============================== 几何辅助 ==============================
// 新结构无程序化白纹理，HudBox 直接走实心填充（旧版的回退路径）。
static void CfHudCol(COLORREF c, int a) {
	SurfColor(GetRValue(c), GetGValue(c), GetBValue(c), a);
}
static void CfHudBox(int x0, int y0, int x1, int y1) {
	if (x1 < x0) { int t = x0; x0 = x1; x1 = t; }
	if (y1 < y0) { int t = y0; y0 = y1; y1 = t; }
	if (x1 <= x0) x1 = x0 + 1;
	if (y1 <= y0) y1 = y0 + 1;
	SurfFill(x0, y0, x1, y1);
}
static void CfHudStroke(float x1, float y1, float x2, float y2, float thick, COLORREF rgb, int a) {
	CfHudCol(rgb, a);
	int t = (int)(thick + 0.5f);
	if (t < 1) t = 1;
	const int ix1 = (int)floorf(x1 + 0.5f);
	const int iy1 = (int)floorf(y1 + 0.5f);
	const int ix2 = (int)floorf(x2 + 0.5f);
	const int iy2 = (int)floorf(y2 + 0.5f);
	if (iy1 == iy2) {
		CfHudBox(ix1, iy1 - t / 2, ix2, iy1 - t / 2 + t);
		return;
	}
	if (ix1 == ix2) {
		CfHudBox(ix1 - t / 2, iy1, ix1 - t / 2 + t, iy2);
		return;
	}
	const float fx0 = (float)ix1, fy0 = (float)iy1, fx1 = (float)ix2, fy1 = (float)iy2;
	float dx = fx1 - fx0, dy = fy1 - fy0;
	const float len = sqrtf(dx * dx + dy * dy);
	if (len < 0.5f) {
		CfHudBox(ix1 - t / 2, iy1 - t / 2, ix1 - t / 2 + t, iy1 - t / 2 + t);
		return;
	}
	const float hx = -dy / len * (float)t * 0.5f;
	const float hy = dx / len * (float)t * 0.5f;
	const float cx[4] = {fx0 + hx, fx0 - hx, fx1 - hx, fx1 + hx};
	const float cy[4] = {fy0 + hy, fy0 - hy, fy1 - hy, fy1 + hy};
	float minY = cy[0], maxY = cy[0];
	for (int i = 1; i < 4; ++i) {
		if (cy[i] < minY) minY = cy[i];
		if (cy[i] > maxY) maxY = cy[i];
	}
	const int y0s = (int)floorf(minY);
	const int y1s = (int)ceilf(maxY);
	for (int y = y0s; y < y1s; ++y) {
		const float ys = (float)y + 0.5f;
		float xa = 1e9f, xb = -1e9f;
		int hits = 0;
		for (int i = 0; i < 4; ++i) {
			const int j = (i + 1) & 3;
			const float ya = cy[i], yb = cy[j];
			if ((ya <= ys && yb > ys) || (yb <= ys && ya > ys)) {
				const float u = (ys - ya) / (yb - ya);
				const float x = cx[i] + u * (cx[j] - cx[i]);
				if (x < xa) xa = x;
				if (x > xb) xb = x;
				++hits;
			}
		}
		if (hits < 2 || xb <= xa) continue;
		CfHudBox((int)floorf(xa + 0.5f), y, (int)floorf(xb + 0.5f), y + 1);
	}
}
static void CfHudArm(float cx, float cy, float dirX, float dirY, float length, float thick, float gap,
	COLORREF rgb, int a, float outline, COLORREF oc) {
	if (length <= 0.f || thick <= 0.f) return;
	float x1, y1, x2, y2;
	if (dirY == 0.f) {
		y1 = y2 = cy;
		if (dirX > 0.f) { x1 = cx + gap; x2 = cx + gap + length; }
		else { x1 = cx - gap; x2 = cx - gap - length; }
	} else {
		x1 = x2 = cx;
		if (dirY > 0.f) { y1 = cy + gap; y2 = cy + gap + length; }
		else { y1 = cy - gap; y2 = cy - gap - length; }
	}
	if (outline > 0.f)
		CfHudStroke(x1, y1, x2, y2, thick + outline * 2.f, oc, 255);
	CfHudStroke(x1, y1, x2, y2, thick, rgb, a);
}
static void CfHudDot(float cx, float cy, float sz, COLORREF rgb, int a, float outline, COLORREF oc) {
	if (sz <= 0.f) return;
	int r = (int)(sz * 0.5f + 0.5f);
	if (r < 1) r = 1;
	auto disc = [&](int rr, COLORREF c, int aa) {
		CfHudCol(c, aa);
		const int px = (int)floorf(cx + 0.5f);
		const int py = (int)floorf(cy + 0.5f);
		for (int y = -rr; y <= rr; ++y) {
			int w2 = rr * rr - y * y;
			if (w2 < 0) continue;
			int w = (int)(sqrtf((float)w2) + 0.5f);
			CfHudBox(px - w, py + y, px + w + 1, py + y + 1);
		}
	};
	if (outline > 0.f)
		disc(r + (int)(outline + 0.5f), oc, 255);
	disc(r, rgb, a);
}
static void CfHudCircle(float cx, float cy, float radius, float thick, COLORREF rgb, int a,
	float outline, COLORREF oc) {
	if (radius <= 0.f || thick <= 0.f) return;
	const int px = (int)floorf(cx + 0.5f);
	const int py = (int)floorf(cy + 0.5f);
	auto ring = [&](float r, float th, COLORREF c, int aa) {
		int ro = (int)floorf(r + th * 0.5f + 0.5f);
		int ri = (int)floorf(r - th * 0.5f + 0.5f);
		if (ro < 1) ro = 1;
		if (ri < 0) ri = 0;
		CfHudCol(c, aa);
		for (int y = -ro; y <= ro; ++y) {
			const int y2 = y * y;
			const int xo2 = ro * ro - y2;
			if (xo2 < 0) continue;
			const int xo = (int)(sqrtf((float)xo2) + 0.5f);
			const int xi2 = (ri > 0) ? (ri * ri - y2) : -1;
			if (xi2 <= 0) {
				CfHudBox(px - xo, py + y, px + xo + 1, py + y + 1);
				continue;
			}
			const int xi = (int)(sqrtf((float)xi2) + 0.5f);
			if (xo <= xi) continue;
			CfHudBox(px - xo, py + y, px - xi, py + y + 1);
			CfHudBox(px + xi + 1, py + y, px + xo + 1, py + y + 1);
		}
	};
	if (outline > 0.f)
		ring(radius, thick + outline * 2.f, oc, 255);
	ring(radius, thick, rgb, a);
}

// ============================== CF 缩放 ==============================
static int g_cfDrawH = 0;
static float CfHudMul(int drawH) {
	int ch = drawH;
	if (ch < 80) ch = 1080;
	return ((float)ch / 1080.f) * ((float)g_cfXhairTune.size / 100.f);
}
static float CfScaleF(int logical, float minv, float mul) {
	float x = (float)logical * mul;
	if (x < minv) x = minv;
	return x;
}

// ============================== CF 几何绘制 ==============================
static void CfDrawGeom(int cx, int cy, int drawH) {
	const XhairTune& t = g_cfXhairTune;
	int a = (t.alpha * 255) / 100;
	if (a < 16) a = 16;
	if (a > 255) a = 255;
	COLORREF rgb = kXhairColorRgb[(t.color >= 0 && t.color < kXhairColorCount) ? t.color : 2];
	const float fade = skcfhair::hitFade(SkeetoAnimationMs(), g_cfXhairHitAt.load(std::memory_order_relaxed), g_cfXhairHold);
	rgb = RGB((int)(GetRValue(rgb) + (255 - GetRValue(rgb)) * fade),
		(int)(GetGValue(rgb) * (1 - fade)), (int)(GetBValue(rgb) * (1 - fade)));
	const COLORREF oc = RGB(0, 0, 0);
	const float fcx = (float)cx, fcy = (float)cy;
	const float mul = CfHudMul(drawH);
	auto px = [&](int logical, float minv) -> float {
		float v = CfScaleF(logical, minv, mul);
		float r = floorf(v + 0.5f);
		if (r < minv) r = minv;
		return r;
	};
	const float length = px(t.length, 1.f);
	const float gap = skcfhair::baseGap((float)t.gap, g_cfXhairMotion.shotgun, (float)g_cfXhairShotgunGap) * mul
		+ g_cfXhairMotion.gap * mul;
	const float thick = px(t.thick, 1.f);
	const float outline = (t.outline <= 0) ? 0.f : px(t.outline, 1.f);
	float dot = (t.dot <= 0) ? 0.f : px(t.dot, 1.f);
	const int style = g_cfXhairStyle;
	dot = (style == 1 || style == 2 || style == 4 || style == 5) ? px(3, 1.f) : 0.f;
	auto cross = [&]() {
		CfHudArm(fcx, fcy, 1.f, 0.f, length, thick, gap, rgb, a, outline, oc);
		CfHudArm(fcx, fcy, -1.f, 0.f, length, thick, gap, rgb, a, outline, oc);
		CfHudArm(fcx, fcy, 0.f, 1.f, length, thick, gap, rgb, a, outline, oc);
		CfHudArm(fcx, fcy, 0.f, -1.f, length, thick, gap, rgb, a, outline, oc);
	};
	auto maybeDot = [&]() {
		if (dot > 0.f)
			CfHudDot(fcx, fcy, dot, rgb, a, outline, oc);
	};
	// style 5：点状十字（中心 + 上下左右四个点）。
	if (style == 5) {
		const float r = gap + length * .5f;
		CfHudDot(fcx, fcy, dot, rgb, a, outline, oc);
		CfHudDot(fcx + r, fcy, dot, rgb, a, outline, oc);
		CfHudDot(fcx - r, fcy, dot, rgb, a, outline, oc);
		CfHudDot(fcx, fcy + r, dot, rgb, a, outline, oc);
		CfHudDot(fcx, fcy - r, dot, rgb, a, outline, oc);
		return;
	}
	switch (style) {
	case 0: case 1:
		cross();
		maybeDot();
		break;
	case 2:
		if (dot <= 0.f) dot = px(4, 1.f);
		CfHudDot(fcx, fcy, dot, rgb, a, outline, oc);
		break;
	case 3: case 4: {
		// 散弹枪圆形准星独立大小：仅对圆环半径按百分比缩放，默认 100%。
		float ringRadius = length + gap;
		if (g_cfXhairMotion.shotgun) ringRadius *= g_cfXhairShotgunRing / 100.f;
		CfHudCircle(fcx, fcy, ringRadius, thick, rgb, a, outline, oc);
		maybeDot();
		break;
	}
	default:
		cross();
		maybeDot();
		break;
	}
}

// ============================== 主绘制 ==============================
// Called on the Paint thread even on UI-only frames so the native crosshair
// is released when CF stops owning the drawable view.
void CfXhairStatePump() {
	if (!g_optCfXhair && !g_cfXhairHideApplied) return;
	if (!CfXhairWanted() || !g_paintInGame.load(std::memory_order_relaxed)
		|| g_paintLoading.load(std::memory_order_relaxed) || g_paintGameUiVisible.load(std::memory_order_relaxed)
		|| g_hudPostMissionQuiet || g_xhairSettings.hideAll || SkeetoXhairSuppressed()
		|| g_xhairHideScene.load(std::memory_order_relaxed)
		|| g_dbgLifeState.load(std::memory_order_relaxed) != 0
		|| g_dbgLocalTeam.load(std::memory_order_relaxed) != 2
		|| g_dbgObsMode.load(std::memory_order_relaxed) != 0) {
		if (g_cfXhairHideApplied) CfXhairBoundaryReset();
	}
}

void CfXhairPaint() {
	if (!CfXhairWanted() || !g_paintInGame.load(std::memory_order_relaxed)
		|| g_paintLoading.load(std::memory_order_relaxed) || g_paintGameUiVisible.load(std::memory_order_relaxed)
		|| g_hudPostMissionQuiet || g_xhairSettings.hideAll || SkeetoXhairSuppressed()
		|| g_xhairHideScene.load(std::memory_order_relaxed)) return;
	if (!MenuEnsureSurf()) return;
	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh) || sw < 80 || sh < 80) return;
	g_cfDrawH = sh;
	if (g_dbgLifeState.load() != 0 || g_dbgLocalTeam.load() != 2 || g_dbgObsMode.load() != 0) {
		g_cfXhairMotion = {};
		g_cfXhairHitAt = 0;
		g_cfXhairTimeline = {};
		return;
	}
	if (!g_cfXhairHideApplied) {
		XhairEngineSetCfOverride(g_engine, true);
		g_cfXhairHideApplied = true;
	}
	void* player = EntGet(g_dbgLocalEnt.load(std::memory_order_relaxed));
	int handle = 0, ammo = -1;
	float velocity[3]{};
	EntRead(player, g_offActiveWeapon, &handle);
	EntReadBlock(player, g_offAbsVelocity, velocity, sizeof(velocity));
	void* weapon = EntFromHandle(handle);
	EntRead(weapon, g_offClip1, &ammo);
	if (handle != g_cfXhairMotion.classifiedWeapon) {
		int index = EntIndexFromHandle(handle);
		if (weapon && index > 0) {
			int kind = TeamHudWepKindCorrected(index, EntNetClassName(index));
			g_cfXhairMotion.shotgun = kind == TW_Pump || kind == TW_Chrome || kind == TW_Auto || kind == TW_Spas;
			g_cfXhairMotion.melee = kind == TW_Melee || kind == TW_Saw;
			g_cfXhairMotion.classifiedWeapon = handle;
		} else {
			g_cfXhairMotion.shotgun = false;
			g_cfXhairMotion.melee = false;
			if (!handle) g_cfXhairMotion.classifiedWeapon = 0;
		}
	}
	g_cfMeleeWeapon.store(g_cfXhairMotion.melee ? EntIndexFromHandle(handle) : 0, std::memory_order_relaxed);
	g_cfMeleeReady.store(true, std::memory_order_release);
	const DWORD now = SkeetoAnimationMs();
	g_cfXhairMotion.update(now, handle, ammo,
		sqrtf(velocity[0] * velocity[0] + velocity[1] * velocity[1]));
	auto visual = g_cfXhairTimeline.sample(now,
		g_cfXhairHitAt.load(std::memory_order_relaxed), g_cfXhairHold);
	if (g_cfXhairArt && skcfhair::hitFade(now,
		g_cfXhairHitAt.load(std::memory_order_relaxed), g_cfXhairHold) > 0) {
		int tex = SurfHudMat("cf_skeeto/crosshair/hit");
		if (tex >= 0) {
			int n = (int)(32.f * sh / 1080.f * g_cfXhairTune.size / 100.f * visual.scale);
			if (n < 8) n = 8;
			SurfColor(255, 255, 255, (int)(visual.alpha * 255));
			SurfDrawTextured(sw / 2 - n / 2, sh / 2 - n / 2, sw / 2 + (n + 1) / 2, sh / 2 + (n + 1) / 2, tex);
			return;
		}
	}
	CfDrawGeom(sw / 2, sh / 2, sh);
}

// ============================== 菜单读取 ==============================
bool CfXhairEnabled() { return g_optCfXhair; }
int CfXhairStyle() { return g_cfXhairStyle; }
XhairTune& CfXhairTuneRef() { return g_cfXhairTune; }
bool CfXhairArt() { return g_cfXhairArt; }
int CfXhairHold() { return g_cfXhairHold; }
int CfXhairShotgunGap() { return g_cfXhairShotgunGap; }
int CfXhairShotgunRing() { return g_cfXhairShotgunRing; }
int CfXhairSel() { return g_cfXhairSel; }
void CfXhairSetSel(int sel) { g_cfXhairSel = sel; }
const wchar_t* CfXhairStyleName(int style) { return CfStyleDisplayName(style); }

// ============================== 菜单动作 ==============================
void CfXhairToggle() {
	g_optCfXhair = !g_optCfXhair;
	if (!g_optCfXhair) CfXhairBoundaryReset();
}
void CfXhairCycleStyle() {
	g_cfXhairStyle = (g_cfXhairStyle + 1) % 6;
}
void CfXhairToggleArt() {
	g_cfXhairArt = !g_cfXhairArt;
}
void CfXhairCycleHold() {
	g_cfXhairHold = g_cfXhairHold == 100 ? 150
		: g_cfXhairHold == 150 ? 200
		: g_cfXhairHold == 200 ? 300 : 100;
}
void CfXhairReset() {
	g_cfXhairStyle = 0;
	g_cfXhairShotgunGap = 12;
	g_cfXhairShotgunRing = 100;
	g_cfXhairTune = {1, 100, 8, 4, 2, 0, 1, 100};
	g_cfXhairHold = 150;
	g_cfXhairArt = kCfXhairArtDefault;
	g_cfXhairMotion = {};
	g_cfXhairHitAt = 0;
	g_cfXhairTimeline = {};
}
void CfXhairAdjustField(CfXhairField field, int dir) {
	switch (field) {
	case CfXhairField::Color:
		g_cfXhairTune.color += dir;
		if (g_cfXhairTune.color < 0) g_cfXhairTune.color = kXhairColorCount - 1;
		if (g_cfXhairTune.color >= kXhairColorCount) g_cfXhairTune.color = 0;
		break;
	case CfXhairField::Size:
		g_cfXhairTune.size += dir * 5;
		if (g_cfXhairTune.size < 25) g_cfXhairTune.size = 25;
		if (g_cfXhairTune.size > 250) g_cfXhairTune.size = 250;
		break;
	case CfXhairField::Gap:
		g_cfXhairTune.gap += dir;
		if (g_cfXhairTune.gap < 0) g_cfXhairTune.gap = 0;
		if (g_cfXhairTune.gap > 24) g_cfXhairTune.gap = 24;
		break;
	case CfXhairField::ShotgunGap:
		g_cfXhairShotgunGap += dir;
		if (g_cfXhairShotgunGap < 0) g_cfXhairShotgunGap = 0;
		if (g_cfXhairShotgunGap > 32) g_cfXhairShotgunGap = 32;
		break;
	case CfXhairField::ShotgunRing:
		g_cfXhairShotgunRing += dir * 5;
		if (g_cfXhairShotgunRing < 50) g_cfXhairShotgunRing = 50;
		if (g_cfXhairShotgunRing > 250) g_cfXhairShotgunRing = 250;
		break;
	case CfXhairField::Length:
		g_cfXhairTune.length += dir;
		if (g_cfXhairTune.length < 1) g_cfXhairTune.length = 1;
		if (g_cfXhairTune.length > 30) g_cfXhairTune.length = 30;
		break;
	case CfXhairField::Thick:
		g_cfXhairTune.thick += dir;
		if (g_cfXhairTune.thick < 1) g_cfXhairTune.thick = 1;
		if (g_cfXhairTune.thick > 6) g_cfXhairTune.thick = 6;
		break;
	}
}

bool CfXhairWanted() {
	return g_optCfXhair && SkeetoFeaturesOn() && !g_optPauseSampling;
}
void CfXhairNoteHit() {
	if (CfXhairWanted())
		g_cfXhairHitAt.store(SkeetoAnimationMs(), std::memory_order_relaxed);
}
void CfXhairBoundaryReset() {
	g_cfMeleeReady.store(false, std::memory_order_release);
	g_cfMeleeWeapon.store(0, std::memory_order_relaxed);
	g_cfXhairMotion = {};
	g_cfXhairHitAt = 0;
	g_cfXhairTimeline = {};
	if (g_cfXhairHideApplied) {
		XhairEngineSetCfOverride(g_engine, false);
		g_cfXhairHideApplied = false;
	}
}

static const char* CfNormalizeSample(const char* sample) {
	if (!sample) return "";
	while (*sample == '!' || *sample == '*' || *sample == '?') ++sample;
	if (strncmp(sample, "sound/", 6) == 0) sample += 6;
	return sample;
}
void CfMeleeObserve(int source, const char* raw, int flags) {
	if (!g_cfMeleeReady.load(std::memory_order_acquire) || !g_run.load(std::memory_order_relaxed) || !raw) return;
	if (!skcfmelee::owned(source, g_dbgLocalEnt.load(std::memory_order_relaxed),
		g_cfMeleeWeapon.load(std::memory_order_relaxed), flags)) return;
	if (skcfmelee::flesh(CfNormalizeSample(raw)))
		g_cfXhairHitAt.store(SkeetoAnimationMs(), std::memory_order_relaxed);
}

// ============================== 设置持久化 ==============================
static void CfXhairSettingsSave(FILE* f) {
	fprintf(f, "cf_xhair=%d\n", g_optCfXhair ? 1 : 0);
	fprintf(f, "cf_xhair_art=%d\n", g_cfXhairArt ? 1 : 0);
	fprintf(f, "cf_xhair_hold=%d\n", g_cfXhairHold);
	fprintf(f, "cf_xhair_style=%d\n", g_cfXhairStyle);
	fprintf(f, "cf_xhair_shotgun_gap=%d\n", g_cfXhairShotgunGap);
	fprintf(f, "cf_xhair_shotgun_ring=%d\n", g_cfXhairShotgunRing);
	fprintf(f, "cf_xhair_tune=%d,%d,%d,%d,%d\n",
		g_cfXhairTune.color, g_cfXhairTune.size, g_cfXhairTune.length,
		g_cfXhairTune.gap, g_cfXhairTune.thick);
}
static void CfXhairSettingsLoad(const char* key, const char* value) {
	if (!key || !value) return;
	char line[128];
	const int n = snprintf(line, sizeof(line), "%s=%s", key, value);
	if (n <= 0 || n >= (int)sizeof(line)) return;
	int cf = 0;
	if (sscanf(line, "cf_xhair_style=%d", &cf) == 1) {
		if (cf < 0) cf = 0;
		if (cf > 5) cf = 5;
		g_cfXhairStyle = cf;
	} else if (sscanf(line, "cf_xhair_shotgun_gap=%d", &cf) == 1) {
		if (cf < 0) cf = 0;
		if (cf > 32) cf = 32;
		g_cfXhairShotgunGap = cf;
	} else if (sscanf(line, "cf_xhair_shotgun_ring=%d", &cf) == 1) {
		if (cf < 50) cf = 50;
		if (cf > 250) cf = 250;
		g_cfXhairShotgunRing = cf;
	} else if (sscanf(line, "cf_xhair_tune=%d,%d,%d,%d,%d",
		&g_cfXhairTune.color, &g_cfXhairTune.size, &g_cfXhairTune.length,
		&g_cfXhairTune.gap, &g_cfXhairTune.thick) == 5) {
		if (g_cfXhairTune.color < 0) g_cfXhairTune.color = 0;
		if (g_cfXhairTune.color >= kXhairColorCount) g_cfXhairTune.color = kXhairColorCount - 1;
		if (g_cfXhairTune.size < 25) g_cfXhairTune.size = 25;
		if (g_cfXhairTune.size > 250) g_cfXhairTune.size = 250;
		if (g_cfXhairTune.length < 1) g_cfXhairTune.length = 1;
		if (g_cfXhairTune.length > 30) g_cfXhairTune.length = 30;
		if (g_cfXhairTune.gap < 0) g_cfXhairTune.gap = 0;
		if (g_cfXhairTune.gap > 24) g_cfXhairTune.gap = 24;
		if (g_cfXhairTune.thick < 1) g_cfXhairTune.thick = 1;
		if (g_cfXhairTune.thick > 6) g_cfXhairTune.thick = 6;
	} else if (sscanf(line, "cf_xhair=%d", &cf) == 1) {
		g_optCfXhair = cf != 0;
	} else if (sscanf(line, "cf_xhair_art=%d", &cf) == 1) {
		g_cfXhairArt = cf != 0;
	} else if (sscanf(line, "cf_xhair_hold=%d", &cf) == 1) {
		g_cfXhairHold = (cf == 100 || cf == 150 || cf == 200 || cf == 300) ? cf : 150;
	}
}
static void CfXhairSettingsReset() {
	g_optCfXhair = false;
	g_cfXhairArt = kCfXhairArtDefault;
	g_cfXhairHold = 150;
	g_cfXhairTune = {1, 100, 8, 4, 2, 0, 1, 100};
	g_cfXhairStyle = 0;
	g_cfXhairShotgunGap = 12;
	g_cfXhairShotgunRing = 100;
	g_cfXhairMotion = {};
	g_cfXhairHitAt = 0;
	g_cfXhairTimeline = {};
}
namespace {
struct CfXhairSettingsReg {
	CfXhairSettingsReg() {
		SkeetoSettingsRegister({ "cf_xhair", &CfXhairSettingsSave, &CfXhairSettingsLoad, &CfXhairSettingsReset });
	}
};
static CfXhairSettingsReg g_cfXhairSettingsReg;
} // namespace
