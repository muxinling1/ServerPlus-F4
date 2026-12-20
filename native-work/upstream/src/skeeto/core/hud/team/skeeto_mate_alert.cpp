#include "hud/team/skeeto_mate_alert.h"
#include "shared/skeeto_animation_clock.h"
#include "hud/team/skeeto_mate_alert_card.h"
#include "hud/team/skeeto_mate_alert_externs.h"
#include "settings/skeeto_settings_registry.h"
#include "bus/skeeto_proxy_bridge.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "bus/skeeto_host.h"
#include "shared/skeeto_runtime.h"
#include "shared/skeeto_ui_text.h"
#include "hud/satellite/skeeto_hud.h"
#include "killfeed/skeeto_killfeed_mod.h"
#include "menu/shell/skeeto_menu_pages.h"
#include <Windows.h>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <cstdint>

// =============================================================================
// Mate alert HUD (last life / low HP / rescue). Menu stays on the bus.
// =============================================================================

bool g_optMateLastLife = false;
bool g_optMateSave = false;
bool g_optMateLowHp = false;
bool g_mateAlertTexture[3] = {true, true, true};
const int kMateDefY[3] = { 40, 180, 320 };
MatePlace g_matePlace[3] = {
	{ false, 0, 18, 40, 100 },
	{ false, 0, 18, 180, 100 },
	{ false, 0, 18, 320, 100 },
};

static constexpr int kMateAlertMax = 6;
static constexpr DWORD kMateAlertLifeMs = 5000;
static constexpr int kMateLast = 0, kMateLow = 1, kMateSave = 2;
struct MateAlertRow {
	int kind;
	wchar_t name[24];
	DWORD born;
};
static MateAlertRow g_mateAlert[kMateAlertMax]{};
static int g_mateAlertN = 0;
static int g_mateSeenEnt[kTeamHudMax]{};
static bool g_mateSeenThird[kTeamHudMax]{};
static int g_mateSeenHp[kTeamHudMax]{};
static bool g_mateSeen[kTeamHudMax]{};
static DWORD g_mateLowSince[kTeamHudMax]{};
static bool g_mateLowTold[kTeamHudMax]{};
static unsigned long g_mateFontMain[3]{};
static unsigned long g_mateFontTag[3]{};
static int g_mateFontMainPx[3]{};
static int g_mateFontTagPx[3]{};


void ClampMateAlert() {
	for (int i = 0; i < 3; ++i) {
		MatePlace& p = g_matePlace[i];
		if (p.align < 0) p.align = 0;
		if (p.align > 5) p.align = 5;
		ClampHudAbsCoord(p.abs, &p.ox, &p.oy, -400, 600);
		p.scale = HudClampScale(p.scale);
	}
}

void MateAlertResetKind(int kind) {
	if (kind < 0 || kind > 2) return;
	MatePlace& p = g_matePlace[kind];
	p.abs = false;
	p.align = 0;
	p.ox = 18;
	p.oy = kMateDefY[kind];
}


void MateAlertInvalidateFont() {
	for (int i = 0; i < 3; ++i) {
		g_mateFontMain[i] = 0;
		g_mateFontTag[i] = 0;
	}
}

void MateAlertClear() {
	memset(g_mateAlert, 0, sizeof(g_mateAlert));
	g_mateAlertN = 0;
	memset(g_mateSeenEnt, 0, sizeof(g_mateSeenEnt));
	memset(g_mateSeenThird, 0, sizeof(g_mateSeenThird));
	memset(g_mateSeenHp, 0, sizeof(g_mateSeenHp));
	memset(g_mateSeen, 0, sizeof(g_mateSeen));
	memset(g_mateLowSince, 0, sizeof(g_mateLowSince));
	memset(g_mateLowTold, 0, sizeof(g_mateLowTold));
}

void MateAlertResetPos() {
	for (int i = 0; i < 3; ++i) {
		MateAlertResetKind(i);
		g_matePlace[i].scale = 100;
	}
}

void MateAlertDropKind(int kind) {
	if (kind < 0 || kind > 2) return;
	int w = 0;
	for (int i = 0; i < g_mateAlertN; ++i) {
		if (g_mateAlert[i].kind == kind) continue;
		if (w != i) g_mateAlert[w] = g_mateAlert[i];
		++w;
	}
	for (int i = w; i < g_mateAlertN; ++i)
		g_mateAlert[i] = MateAlertRow{};
	g_mateAlertN = w;
}

void MateAlertNudgeScreen(int kind, int dx, int dy) {
	if (kind < 0 || kind > 2) return;
	MatePlace& p = g_matePlace[kind];
	HudNudgeAbs(&p.abs, &p.ox, &p.oy, p.align, dx, dy);
}

static void MateAlertPush(int kind, const wchar_t* name) {
	if (!name || !name[0]) name = UiText(UiId::Text_5778ab6e, L"队友");
	MateAlertRow row{};
	row.kind = kind;
	row.born = SkeetoAnimationMs();
	wcsncpy(row.name, name, 23);
	row.name[23] = 0;
	if (g_mateAlertN < kMateAlertMax)
		++g_mateAlertN;
	for (int i = g_mateAlertN - 1; i > 0; --i)
		g_mateAlert[i] = g_mateAlert[i - 1];
	g_mateAlert[0] = row;
}

void MateAlertOnRescue(int helper) {
	if (!g_optMateSave || helper <= 0) return;
	if (!g_run.load(std::memory_order_relaxed) || !SkeetoFeaturesOn()) return;
	static int s_helper = 0;
	static DWORD s_at = 0;
	const DWORD now = GetTickCount();
	if (helper == s_helper && s_at && (LONG)(now - s_at) < 1200)
		return;
	s_helper = helper;
	s_at = now;
	wchar_t name[24]{};
	wcsncpy_s(name, UiText(UiId::Text_5778ab6e, L"队友"), _TRUNCATE);
	bool named = false;
	for (int i = 0; i < kTeamHudMax; ++i) {
		if (g_teamHudSlots[i].ent == helper && g_teamHudSlots[i].name[0]) {
			wcsncpy(name, g_teamHudSlots[i].name, 23);
			name[23] = 0;
			named = true;
			break;
		}
	}
	if (!named) {
		PlayerInfo pi{};
		if (EngPlayerInfo(helper, &pi) && pi.name[0])
			KillFeedCopyUtf8(name, 24, pi.name);
	}
	MateAlertPush(kMateSave, name);
}

static void MateAlertSample() {
	if (!g_optMateLastLife && !g_optMateLowHp) {
		memset(g_mateSeen, 0, sizeof(g_mateSeen));
		memset(g_mateLowSince, 0, sizeof(g_mateLowSince));
		memset(g_mateLowTold, 0, sizeof(g_mateLowTold));
		return;
	}
	static bool s_lowTrack = false;
	if (!g_optMateLowHp) {
		if (s_lowTrack) {
			memset(g_mateLowSince, 0, sizeof(g_mateLowSince));
			memset(g_mateLowTold, 0, sizeof(g_mateLowTold));
			s_lowTrack = false;
		}
	} else {
		s_lowTrack = true;
	}
	const DWORD now = GetTickCount();
	for (int i = 0; i < kTeamHudMax; ++i) {
		const TeamHudSlot& s = g_teamHudSlots[i];
		const bool low = g_optMateLowHp && !s.incap && s.hp > 0 && s.hp <= 39;
		if (!s.present || s.isLocal || s.dead || s.ent <= 0) {
			g_mateSeen[i] = false;
			g_mateLowSince[i] = 0;
			g_mateLowTold[i] = false;
			continue;
		}
		if (!g_mateSeen[i] || g_mateSeenEnt[i] != s.ent) {
			g_mateSeen[i] = true;
			g_mateSeenEnt[i] = s.ent;
			g_mateSeenThird[i] = s.third;
			g_mateSeenHp[i] = s.hp;
			g_mateLowSince[i] = low ? now : 0;
			g_mateLowTold[i] = false;
			continue;
		}
		if (g_optMateLastLife && s.third && !g_mateSeenThird[i] && s.name[0])
			MateAlertPush(kMateLast, s.name);
		if (!low) {
			g_mateLowSince[i] = 0;
			g_mateLowTold[i] = false;
		} else if (!g_mateLowTold[i]) {
			if (!g_mateLowSince[i])
				g_mateLowSince[i] = now;
			else if (s.name[0] && (LONG)(now - g_mateLowSince[i]) >= 10000) {
				MateAlertPush(kMateLow, s.name);
				g_mateLowTold[i] = true;
			}
		}
		g_mateSeenThird[i] = s.third;
		g_mateSeenHp[i] = s.hp;
	}
}

static void MateAlertTone(int kind, int* r, int* g, int* b) {
	if (kind == kMateLow) { *r = 255; *g = 196; *b = 64; return; }
	if (kind == kMateSave) { *r = 90; *g = 220; *b = 255; return; }
	*r = 255; *g = 72; *b = 84;
}

static const wchar_t* MateAlertTag(int kind) {
	// These short alert tags intentionally remain English in Chinese mode too:
	// they are the compact semantic labels for the three alert designs.
	if (kind == kMateLow) return UiText(UiId::Text_5b7e4c19, L"Movement Slowed");
	if (kind == kMateSave) return UiText(UiId::Text_8e4fa2c6, L"Saved You");
	return UiText(UiId::Text_c7d91a53, L"Last Life");
}

static void MateAlertMain(wchar_t* dst, int cap, int kind, const wchar_t* name) {
	if (!name || !name[0]) name = UiText(UiId::Text_5778ab6e, L"队友");
	if (kind == kMateLow)
		swprintf_s(dst, (size_t)cap, UiText(UiId::Text_6f2c8b47, L"%s：Pills Here?"), name);
	else if (kind == kMateSave)
		swprintf_s(dst, (size_t)cap, UiText(UiId::Text_dc090d42, L"%s暂时取消了你的观战资格"), name);
	else
		swprintf_s(dst, (size_t)cap, UiText(UiId::Text_4a2f9073, L"%s即将抵达观战席"), name);
}

static bool MateAlertKindOn(int kind) {
	if (kind == kMateLow) return g_optMateLowHp;
	if (kind == kMateSave) return g_optMateSave;
	return kind == kMateLast && g_optMateLastLife;
}

static int MateAlertKindPage(int kind) {
	if (kind == kMateLow) return kMenuPageMateLow;
	if (kind == kMateSave) return kMenuPageMateSave;
	return kMenuPageMateLast;
}

static void MateAlertFillEllipse(int cx, int cy, int rx, int ry, int red, int gr, int bl, int a) {
	if (rx < 1 || ry < 1 || a <= 0) return;
	for (int dy = -ry; dy <= ry; ++dy) {
		const int yy = ry * ry - dy * dy;
		if (yy <= 0) continue;
		int span = rx;
		while (span > 0 && (long long)span * span * ry * ry > (long long)rx * rx * yy)
			--span;
		if (span <= 0) continue;
		SurfColor(red, gr, bl, a);
		SurfFill(cx - span, cy + dy, cx + span + 1, cy + dy + 1);
	}
}

static void MateAlertIcon(int kind, int cx, int cy, int a, int sc) {
	int u = HudScalePx(1, sc);
	if (u < 1) u = 1;
	if (kind == kMateLast) {
		const int rx = 16 * u;
		const int ry = 9 * u;
		MateAlertFillEllipse(cx, cy, rx, ry, 245, 246, 248, a);
		MateAlertFillEllipse(cx, cy, rx - 3 * u, ry - 3 * u, 14, 16, 20, a);
		MateAlertFillEllipse(cx + u, cy, 4 * u, 4 * u, 245, 246, 248, a);
		return;
	}
	if (kind == kMateLow) {
		const int r = 8 * u;
		const int half = 11 * u;
		MateAlertFillEllipse(cx - half, cy, r, r, 255, 186, 48, a);
		MateAlertFillEllipse(cx + half, cy, r, r, 255, 186, 48, a);
		SurfColor(255, 186, 48, a);
		SurfFill(cx - half, cy - r, cx + half + 1, cy + r + 1);
		MateAlertFillEllipse(cx + half, cy, r, r, 255, 248, 230, a);
		SurfColor(255, 248, 230, a);
		SurfFill(cx, cy - r, cx + half + 1, cy + r + 1);
		SurfColor(48, 32, 8, a);
		SurfFill(cx - u, cy - r + 2 * u, cx + u + 1, cy + r - u);
		return;
	}
	const int top = cy - 14 * u;
	const int bot = cy + 14 * u;
	const int shoulder = cy - u;
	const int hw = 12 * u;
	for (int y = top; y <= bot; ++y) {
		int half = hw;
		if (y <= shoulder) {
			const int domeH = 5 * u;
			if (y < top + domeH)
				half = hw - (top + domeH - y) * hw / (domeH * 3);
		} else if (bot > shoulder) {
			half = hw * (bot - y) / (bot - shoulder);
		}
		if (half < 1) half = 1;
		SurfColor(245, 246, 248, a);
		SurfFill(cx - half, y, cx + half + 1, y + 1);
	}
}

static int MateAlertCardTexture(int kind) {
	if (!g_mateAlertTexture[kind]) return -1;
	static constexpr const char* materials[] = {
		"skeeto/mate_alert/last_life", "skeeto/mate_alert/low_health",
		"skeeto/mate_alert/key_protection"
	};
	const int id = SurfHudMat(materials[kind]);
	int w = 0, h = 0;
	return SurfHudMatSize(id, &w, &h) && w == mate_card::TextureWidth
		&& h == mate_card::TextureHeight ? id : -1;
}

static bool MateAlertDrawCard(int texture, int x, int y, int height, mate_card::Layout card, int alpha) {
	constexpr float u0 = float(mate_card::LeftPixels) / mate_card::TextureWidth;
	constexpr float u1 = 1.f - float(mate_card::RightPixels) / mate_card::TextureWidth;
	constexpr float v1 = float(mate_card::ArtHeight) / mate_card::TextureHeight;
	SurfColor(255, 255, 255, alpha);
	const int x1 = x + card.left;
	const int x2 = x + card.width - card.right;
	const int y2 = y + height;
	return SurfDrawTexturedUv(x, y, x1, y2, texture, 0.f, 0.f, u0, v1)
		&& SurfDrawTexturedUv(x1, y, x2, y2, texture, u0, 0.f, u1, v1)
		&& SurfDrawTexturedUv(x2, y, x + card.width, y2, texture, u1, 0.f, 1.f, v1);
}

void MateAlertPaint() {
	const int previewKind = HudMenuPage(kMenuPageMateLast) ? kMateLast
		: HudMenuPage(kMenuPageMateLow) ? kMateLow
		: HudMenuPage(kMenuPageMateSave) ? kMateSave : -1;
	const bool live = g_run.load(std::memory_order_relaxed) && SkeetoFeaturesOn()
		&& g_engine && EngInGame() && !EngDrawingLoading();
	if (g_optMateSave && live)
		WorldNoticeRescuePump();
	if (live && (g_optMateLastLife || g_optMateLowHp))
		MateAlertSample();
	bool any = false;
	for (int kind = 0; kind < 3; ++kind) {
		if (HudWantsDraw(MateAlertKindOn(kind), MateAlertKindPage(kind)))
			any = true;
	}
	if (!any) {
		if (g_mateAlertN) MateAlertClear();
		return;
	}
	if (previewKind < 0 && !live) return;

	const DWORD now = SkeetoAnimationMs();
	int w = 0;
	for (int i = 0; i < g_mateAlertN; ++i) {
		const MateAlertRow& r = g_mateAlert[i];
		if ((LONG)(now - r.born) >= (LONG)kMateAlertLifeMs) continue;
		if (!MateAlertKindOn(r.kind)) continue;
		if (w != i) g_mateAlert[w] = r;
		++w;
	}
	for (int i = w; i < g_mateAlertN; ++i)
		g_mateAlert[i] = MateAlertRow{};
	g_mateAlertN = w;

	if (!MenuEnsureSurf()) return;
	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh) || sw < 160 || sh < 120) return;
	ClampMateAlert();

	for (int kind = 0; kind < 3; ++kind) {
		const bool preview = previewKind == kind;
		if (!HudWantsDraw(MateAlertKindOn(kind), MateAlertKindPage(kind)))
			continue;
		MateAlertRow show[kMateAlertMax]{};
		int n = 0;
		if (preview) {
			const wchar_t* names[3] = { L"Nick", L"Zoey", L"Ellis" };
			wcsncpy(show[0].name, names[kind], 23);
			show[0].name[23] = 0;
			show[0].kind = kind;
			show[0].born = now;
			n = 1;
		} else {
			for (int i = 0; i < g_mateAlertN && n < kMateAlertMax; ++i) {
				if (g_mateAlert[i].kind != kind) continue;
				show[n++] = g_mateAlert[i];
			}
		}
		if (n <= 0 && HudLayoutPeer(MateAlertKindOn(kind), MateAlertKindPage(kind))) {
			const wchar_t* names[3] = { L"Nick", L"Zoey", L"Ellis" };
			wcsncpy(show[0].name, names[kind], 23);
			show[0].name[23] = 0;
			show[0].kind = kind;
			show[0].born = now;
			n = 1;
		}
		if (n <= 0) continue;

		const int sc = HudClampScale(g_matePlace[kind].scale);
		const int mainPx = HudScalePx(16, sc);
		const int tagPx = HudScalePx(11, sc);
		if (mainPx < 8 || tagPx < 8) continue;
		if (!g_mateFontMain[kind] || g_mateFontMainPx[kind] != mainPx) {
			static SurfOwnedHudFont mateMainFonts[3];
			g_mateFontMain[kind] = SurfAcquireOwnedHudFont(mateMainFonts[kind], mainPx, 700, kFontFlagAntiAlias | kFontFlagDropShadow);
			g_mateFontMainPx[kind] = mainPx;
		}
		if (!g_mateFontTag[kind] || g_mateFontTagPx[kind] != tagPx) {
			static SurfOwnedHudFont mateTagFonts[3];
			g_mateFontTag[kind] = SurfAcquireOwnedHudFont(mateTagFonts[kind], tagPx, 700, kFontFlagAntiAlias | kFontFlagDropShadow);
			g_mateFontTagPx[kind] = tagPx;
		}
		if (!g_mateFontMain[kind] || !g_mateFontTag[kind]) continue;

		const int padT = HudScalePx(16, sc);
		const int lineGap = HudScalePx(14, sc);
		const int padB = HudScalePx(16, sc);
		const int rowH = padT + tagPx + lineGap + mainPx + padB;
		const int gap = HudScalePx(10, sc);
		const int iconW = HudScalePx(64, sc);
		const int cardPad = HudScalePx(10, sc);
		const int cardLimit = sw - HudScalePx(12, sc);
		int texture = MateAlertCardTexture(kind);
		if (!mate_card::Measure(rowH, 0, cardPad, cardLimit).width) texture = -1;
		wchar_t mains[kMateAlertMax][72]{};
		int rowW[kMateAlertMax]{};
		mate_card::Layout cards[kMateAlertMax]{};
		const wchar_t* tag = MateAlertTag(kind);
		const auto mainWidth = [kind](const wchar_t* s) { return SurfTextWFont(g_mateFontMain[kind], s); };
		const auto tagWidth = [kind](const wchar_t* s) { return SurfTextWFont(g_mateFontTag[kind], s); };
		const int tagW = tagWidth(tag);
		int maxW = texture >= 0 ? 0 : iconW + HudScalePx(160, sc);
		for (int i = 0; i < n; ++i) {
			MateAlertMain(mains[i], 72, show[i].kind, show[i].name);
			const int tw = mainWidth(mains[i]);
			const int textW = tw > tagW ? tw : tagW;
			if (texture >= 0) {
				cards[i] = mate_card::Measure(rowH, textW, cardPad, cardLimit);
				rowW[i] = cards[i].width;
				if (tw > cards[i].textWidth) mate_card::FitText(mains[i], cards[i].textWidth, mainWidth);
			} else {
				rowW[i] = iconW + HudScalePx(16, sc) + textW + HudScalePx(18, sc);
			}
			if (rowW[i] > maxW) maxW = rowW[i];
		}
		MatePlace& place = g_matePlace[kind];
		if (!place.abs) {
			place.ox = HudScalePx(18, sc);
			place.oy = HudScalePx(kMateDefY[kind], sc);
			place.align = 0;
			place.abs = true;
		}
		int ax = 0, ay = 0;
		HudPlaceAbs(sw, sh, maxW, n * rowH + (n - 1) * gap, place.ox, place.oy, &ax, &ay);
		for (int i = 0; i < n; ++i) {
			int alpha = 235;
			if (!preview) {
				const DWORD age = now - show[i].born;
				if (age > kMateAlertLifeMs - 400)
					alpha = (int)(235 * (kMateAlertLifeMs - age) / 400);
			}
			if (alpha < 8) continue;
			int cr = 255, cg = 80, cb = 90;
			MateAlertTone(show[i].kind, &cr, &cg, &cb);
			const int x = ax;
			const int y = ay + i * (rowH + gap);
			const int rw = rowW[i];
			const int tagY = y + padT;
			const int mainY = tagY + tagPx + lineGap;
			if (texture >= 0 && MateAlertDrawCard(texture, x, y, rowH, cards[i], alpha)) {
				const int tx = x + cards[i].left + cardPad;
				wchar_t fittedTag[40]{};
				wcscpy_s(fittedTag, tag);
				if (tagW > cards[i].textWidth)
					mate_card::FitText(fittedTag, cards[i].textWidth, tagWidth);
				SurfTextAt(g_mateFontTag[kind], tx, tagY, RGB(cr, cg, cb), fittedTag);
				SurfTextAt(g_mateFontMain[kind], tx, mainY, RGB(245, 246, 248), mains[i]);
				continue;
			}
			SurfColor(cr, cg, cb, alpha * 28 / 255);
			SurfFill(x - 2, y - 2, x + rw + 2, y + rowH + 2);
			SurfColor(14, 16, 20, alpha * 210 / 255);
			SurfFill(x, y, x + rw, y + rowH);
			SurfColor(cr, cg, cb, alpha);
			SurfFill(x, y, x + HudScalePx(3, sc), y + rowH);
			SurfFill(x, y, x + rw, y + HudScalePx(2, sc));
			SurfColor(255, 255, 255, alpha * 36 / 255);
			SurfFill(x + iconW, tagY, x + iconW + 1, mainY + mainPx);
			MateAlertIcon(show[i].kind, x + iconW / 2, y + rowH / 2, alpha, sc);
			const int tx = x + iconW + HudScalePx(14, sc);
			SurfColor(cr, cg, cb, alpha * 50 / 255);
			const int chipW = SurfTextWFont(g_mateFontTag[kind], MateAlertTag(show[i].kind)) + HudScalePx(10, sc);
			SurfFill(tx - HudScalePx(4, sc), tagY - HudScalePx(3, sc),
				tx + chipW, tagY + tagPx + HudScalePx(3, sc));
			SurfTextAt(g_mateFontTag[kind], tx, tagY, RGB(cr, cg, cb), MateAlertTag(show[i].kind));
			SurfTextAt(g_mateFontMain[kind], tx, mainY, RGB(245, 246, 248), mains[i]);
		}
	}
}


void MateAlertSettingsResetDefaults() {
	g_optMateLastLife = false;
	g_optMateSave = false;
	g_optMateLowHp = false;
	for (bool& texture : g_mateAlertTexture) texture = true;
	MateAlertClear();
	MateAlertResetPos();
}

static void MateAlertSettingsSave(FILE* f) {
	if (!f) return;
	fprintf(f,
		"mate_alert_last=%d\n"
		"mate_alert_save=%d\n"
		"mate_alert_lowhp=%d\n"
		"mate_last_texture=%d\nmate_low_texture=%d\nmate_save_texture=%d\n"
		"mate_last_abs=%d\n"
		"mate_last_align=%d\n"
		"mate_last_offset_x=%d\n"
		"mate_last_offset_y=%d\n"
		"mate_last_scale=%d\n"
		"mate_low_abs=%d\n"
		"mate_low_align=%d\n"
		"mate_low_offset_x=%d\n"
		"mate_low_offset_y=%d\n"
		"mate_low_scale=%d\n"
		"mate_save_abs=%d\n"
		"mate_save_align=%d\n"
		"mate_save_offset_x=%d\n"
		"mate_save_offset_y=%d\n"
		"mate_save_scale=%d\n",
		g_optMateLastLife ? 1 : 0,
		g_optMateSave ? 1 : 0,
		g_optMateLowHp ? 1 : 0,
		g_mateAlertTexture[0] ? 1 : 0, g_mateAlertTexture[1] ? 1 : 0, g_mateAlertTexture[2] ? 1 : 0,
		g_matePlace[0].abs ? 1 : 0, g_matePlace[0].align, g_matePlace[0].ox, g_matePlace[0].oy, g_matePlace[0].scale,
		g_matePlace[1].abs ? 1 : 0, g_matePlace[1].align, g_matePlace[1].ox, g_matePlace[1].oy, g_matePlace[1].scale,
		g_matePlace[2].abs ? 1 : 0, g_matePlace[2].align, g_matePlace[2].ox, g_matePlace[2].oy, g_matePlace[2].scale);
}
static void MateAlertSettingsLoad(const char* key, const char* value) {
	if (!key || !value) return;
	int v = 0;
	if (!_stricmp(key, "mate_alert_last") && sscanf(value, "%d", &v) == 1)
		g_optMateLastLife = v != 0;
	else if (!_stricmp(key, "mate_alert_save") && sscanf(value, "%d", &v) == 1)
		g_optMateSave = v != 0;
	else if (!_stricmp(key, "mate_alert_lowhp") && sscanf(value, "%d", &v) == 1)
		g_optMateLowHp = v != 0;
	else if (!_stricmp(key, "mate_last_texture") && sscanf(value, "%d", &v) == 1)
		g_mateAlertTexture[0] = v != 0;
	else if (!_stricmp(key, "mate_low_texture") && sscanf(value, "%d", &v) == 1)
		g_mateAlertTexture[1] = v != 0;
	else if (!_stricmp(key, "mate_save_texture") && sscanf(value, "%d", &v) == 1)
		g_mateAlertTexture[2] = v != 0;
	else if (!_stricmp(key, "mate_last_abs") && sscanf(value, "%d", &v) == 1)
		g_matePlace[0].abs = v != 0;
	else if (!_stricmp(key, "mate_last_align") && sscanf(value, "%d", &v) == 1)
		g_matePlace[0].align = v;
	else if (!_stricmp(key, "mate_last_offset_x") && sscanf(value, "%d", &v) == 1)
		g_matePlace[0].ox = v;
	else if (!_stricmp(key, "mate_last_offset_y") && sscanf(value, "%d", &v) == 1)
		g_matePlace[0].oy = v;
	else if (!_stricmp(key, "mate_last_scale") && sscanf(value, "%d", &v) == 1)
		g_matePlace[0].scale = v;
	else if (!_stricmp(key, "mate_low_abs") && sscanf(value, "%d", &v) == 1)
		g_matePlace[1].abs = v != 0;
	else if (!_stricmp(key, "mate_low_align") && sscanf(value, "%d", &v) == 1)
		g_matePlace[1].align = v;
	else if (!_stricmp(key, "mate_low_offset_x") && sscanf(value, "%d", &v) == 1)
		g_matePlace[1].ox = v;
	else if (!_stricmp(key, "mate_low_offset_y") && sscanf(value, "%d", &v) == 1)
		g_matePlace[1].oy = v;
	else if (!_stricmp(key, "mate_low_scale") && sscanf(value, "%d", &v) == 1)
		g_matePlace[1].scale = v;
	else if (!_stricmp(key, "mate_save_abs") && sscanf(value, "%d", &v) == 1)
		g_matePlace[2].abs = v != 0;
	else if (!_stricmp(key, "mate_save_align") && sscanf(value, "%d", &v) == 1)
		g_matePlace[2].align = v;
	else if (!_stricmp(key, "mate_save_offset_x") && sscanf(value, "%d", &v) == 1)
		g_matePlace[2].ox = v;
	else if (!_stricmp(key, "mate_save_offset_y") && sscanf(value, "%d", &v) == 1)
		g_matePlace[2].oy = v;
	else if (!_stricmp(key, "mate_save_scale") && sscanf(value, "%d", &v) == 1)
		g_matePlace[2].scale = v;
}
struct MateAlertSettingsReg {
	MateAlertSettingsReg() {
		SkeetoSettingsRegister({ "mate_alert", &MateAlertSettingsSave, &MateAlertSettingsLoad });
	}
};
static MateAlertSettingsReg g_mateAlertSettingsReg;
