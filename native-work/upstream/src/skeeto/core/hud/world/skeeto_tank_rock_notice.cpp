#include "hud/world/skeeto_tank_rock_notice.h"
#include "shared/skeeto_animation_clock.h"
#include "hud/satellite/skeeto_notice_hud_externs.h"
#include "clientux/combat/skeeto_stagger_hud.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "bus/skeeto_host.h"
#include "menu/shell/skeeto_menu_pages.h"
#include "clientux/system/skeeto_netvars.h"
#include "shared/skeeto_ui_text.h"
#include <Windows.h>
#include <cstdio>
#include <cstring>

static constexpr int kTankRockNoticeMax = 4;
struct TankRockNoticeSlot {
	int userId = 0;
	DWORD t0 = 0;
	DWORD until = 0;
	int kind = 0;
};
static TankRockNoticeSlot g_tankRockNotice[kTankRockNoticeMax]{};
static unsigned long g_tankRockNoticeFontId = 0;
static int g_tankRockNoticeFontTall = 0;
static int g_tankRockActByKind[4]{};
static int g_tankRockKindLogLeft = 8;

int g_tankRockNoticeMs = 2200;
int g_tankRockNoticeHudAlign = 4;
bool g_tankRockNoticeHudAbs = false;
int g_tankRockNoticeHudOffX = 0;
int g_tankRockNoticeHudOffY = 56;
int g_tankRockNoticeHudFont = 18;
int g_tankRockNoticeHudScale = 100;

void TankRockNoticeClear() {
	for (int i = 0; i < kTankRockNoticeMax; ++i)
		g_tankRockNotice[i] = {};
}

void NoticeHudOnTankRockDisabled() {
	if (!g_optTankRockNotice) TankRockNoticeClear();
}

void NoticeHudClampTankRockNoticeMs() {
	ClampTankRockNoticeHud();
}

void TankRockNoticeClearUser(int userId) {
	if (userId <= 0) return;
	for (int i = 0; i < kTankRockNoticeMax; ++i) {
		if (g_tankRockNotice[i].userId == userId)
			g_tankRockNotice[i] = {};
	}
}

bool TankRockNoticeAnyLive() {
	const DWORD now = SkeetoAnimationMs();
	bool any = false;
	for (int i = 0; i < kTankRockNoticeMax; ++i) {
		if (!g_tankRockNotice[i].until) continue;
		if (now >= g_tankRockNotice[i].until) {
			g_tankRockNotice[i] = {};
			continue;
		}
		any = true;
	}
	return any;
}

static int TankRockNoticeLiveCount() {
	const DWORD now = SkeetoAnimationMs();
	int n = 0;
	for (int i = 0; i < kTankRockNoticeMax; ++i) {
		if (g_tankRockNotice[i].until && now < g_tankRockNotice[i].until)
			++n;
		else if (g_tankRockNotice[i].until)
			g_tankRockNotice[i] = {};
	}
	return n;
}

// L4D2 SelectTankAttack throw sequences (left4dhooks / competitive plugins):
// 49 one-hand overhand = 右键砖, 50 underhand = E砖, 51 two-hand overhand = R砖.
static const wchar_t* TankRockKindLabel(int kind) {
	switch (kind) {
	case 1: return UiText(UiId::Text_1f610c18, L"右键砖");
	case 2: return UiText(UiId::Text_a41bfbee, L"E砖");
	case 3: return UiText(UiId::Text_76dbb07c, L"R砖");
	default: return L"Rock!";
	}
}

static int TankRockKindFromSeq(int seq) {
	if (seq == 49) return 1;
	if (seq == 50) return 2;
	if (seq == 51) return 3;
	return 0;
}

static int TankRockNoticeActivityOf(void* animating, int seq) {
	if (!g_staggerActivityFn || !animating || seq < 0 || seq > 4096) return 0;
	int activity = 0;
	__try {
		activity = g_staggerActivityFn(animating, seq);
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		g_staggerActivityFn = nullptr;
		return 0;
	}
	return activity > 0 ? activity : 0;
}

static int TankRockNoticeKindFromAnim(void* ent, int seq) {
	const int fromSeq = TankRockKindFromSeq(seq);
	if (fromSeq) {
		const int act = TankRockNoticeActivityOf(ent, seq);
		if (act)
			g_tankRockActByKind[fromSeq] = act;
		return fromSeq;
	}
	if (!g_tankRockActByKind[1] && !g_tankRockActByKind[2] && !g_tankRockActByKind[3])
		return 0;
	const int act = TankRockNoticeActivityOf(ent, seq);
	if (!act) return 0;
	for (int k = 1; k <= 3; ++k) {
		if (g_tankRockActByKind[k] && g_tankRockActByKind[k] == act)
			return k;
	}
	return 0;
}

static void TankRockNoticeFill(TankRockNoticeSlot& s, int userId, DWORD now, DWORD until) {
	s.userId = userId;
	s.t0 = now;
	s.until = until;
	s.kind = 0;
}

static void TankRockNoticeSampleKinds() {
	if (g_offAnimSequence < 0 || g_offAnimSequence > 0x3FF0) return;
	StaggerHudResolveActivityFn();
	const DWORD now = SkeetoAnimationMs();
	for (int i = 0; i < kTankRockNoticeMax; ++i) {
		TankRockNoticeSlot& s = g_tankRockNotice[i];
		if (!s.until || now >= s.until || s.kind) continue;
		const int ent = EngPlayerForUserID(s.userId);
		void* e = ent > 0 ? EntGet(ent) : nullptr;
		if (!EntReadable(e)) continue;
		if (g_offZombieClass >= 0 && g_offZombieClass <= 0x4000) {
			const int* zc = (const int*)((const uint8_t*)e + g_offZombieClass);
			if (!PtrCommitted(zc) || *zc != 8) continue;
		}
		const int* seqP = (const int*)((const uint8_t*)e + g_offAnimSequence);
		if (!PtrCommitted(seqP)) continue;
		const int seq = *seqP;
		const int kind = TankRockNoticeKindFromAnim(e, seq);
		if (!kind) continue;
		s.kind = kind;
		if (g_tankRockKindLogLeft > 0) {
			--g_tankRockKindLogLeft;
			Log("tank-rock: userid=%d seq=%d kind=%d", s.userId, seq, kind);
		}
	}
}

static void TankRockNoticeArmUser(int userId) {
	if (!g_optTankRockNotice || !SkeetoFeaturesOn() || userId <= 0) return;
	const DWORD now = SkeetoAnimationMs();
	int ms = g_tankRockNoticeMs;
	if (ms < 400) ms = 400;
	if (ms > 10000) ms = 10000;
	const DWORD until = now + (DWORD)ms;
	for (int i = 0; i < kTankRockNoticeMax; ++i) {
		if (g_tankRockNotice[i].userId == userId && g_tankRockNotice[i].until) {
			TankRockNoticeFill(g_tankRockNotice[i], userId, now, until);
			return;
		}
	}
	for (int i = 0; i < kTankRockNoticeMax; ++i) {
		if (!g_tankRockNotice[i].until || now >= g_tankRockNotice[i].until) {
			TankRockNoticeFill(g_tankRockNotice[i], userId, now, until);
			return;
		}
	}
	int oldest = 0;
	for (int i = 1; i < kTankRockNoticeMax; ++i) {
		if (g_tankRockNotice[i].t0 < g_tankRockNotice[oldest].t0)
			oldest = i;
	}
	TankRockNoticeFill(g_tankRockNotice[oldest], userId, now, until);
}

void TankRockNoticeOnAbilityUse(void* ev) {
	if (!g_optTankRockNotice || !ev) return;
	const char* ability = EvStr(ev, "ability");
	if (!ability || strcmp(ability, "ability_throw") != 0) return;
	TankRockNoticeArmUser(EvInt(ev, "userid"));
}


void TankRockNoticeOnRockKilled() {
	if (!g_optTankRockNotice) return;
	if (TankRockNoticeLiveCount() == 1)
		TankRockNoticeClear();
}

static void TankRockNoticeHudEnsureFonts() {
	ClampTankRockNoticeHud();
	const int flags = kFontFlagAntiAlias | kFontFlagDropShadow | kFontFlagOutline;
	const int want = HudFontPx(g_tankRockNoticeHudFont);
	if (!g_tankRockNoticeFontId || g_tankRockNoticeFontTall != want) {
		static SurfOwnedHudFont noticeFont;
		unsigned long f = SurfAcquireOwnedHudFont(noticeFont, want, 700, flags);
		if (f) { g_tankRockNoticeFontId = f; g_tankRockNoticeFontTall = want; }
	}
}

void TankRockNoticePaint() {
	const bool preview = HudMenuPage(kMenuPageTankRockNotice);
	if (!preview && !g_optTankRockNotice) return;
	if (!g_run.load(std::memory_order_relaxed) || !SkeetoFeaturesOn()) return;
	if (!g_engine || !EngInGame() || EngDrawingLoading()) return;

	struct Row {
		float rem;
		float dur;
		int kind;
	};
	Row rows[kTankRockNoticeMax]{};
	int rowN = 0;
	const DWORD now = SkeetoAnimationMs();
	if (preview) {
		const float dur = (float)(g_tankRockNoticeMs < 400 ? 400 : g_tankRockNoticeMs) / 1000.f;
		rows[0] = { 1.6f, dur, 2 };
		rows[1] = { 1.1f, dur, 1 };
		rows[2] = { 0.7f, dur, 3 };
		rowN = 3;
	} else {
		TankRockNoticeSampleKinds();
		for (int i = 0; i < kTankRockNoticeMax; ++i) {
			if (!g_tankRockNotice[i].until) continue;
			if (now >= g_tankRockNotice[i].until) {
				g_tankRockNotice[i] = {};
				continue;
			}
			const DWORD durMs = g_tankRockNotice[i].until > g_tankRockNotice[i].t0
				? (g_tankRockNotice[i].until - g_tankRockNotice[i].t0) : 1;
			const DWORD remMs = g_tankRockNotice[i].until - now;
			rows[rowN].dur = (float)durMs / 1000.f;
			rows[rowN].rem = (float)remMs / 1000.f;
			rows[rowN].kind = g_tankRockNotice[i].kind;
			++rowN;
		}
	}
	if (!rowN && HudLayoutPeer(g_optTankRockNotice, kMenuPageTankRockNotice)) {
		const float dur = (float)(g_tankRockNoticeMs < 400 ? 400 : g_tankRockNoticeMs) / 1000.f;
		rows[0] = { 1.6f, dur, 2 };
		rows[1] = { 1.1f, dur, 1 };
		rows[2] = { 0.7f, dur, 3 };
		rowN = 3;
	}
	if (!rowN) return;
	if (!MenuEnsureSurf()) return;
	TankRockNoticeHudEnsureFonts();
	if (!g_tankRockNoticeFontId) return;

	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh)) return;
	const int sc = g_tankRockNoticeHudScale;
	const int rowH = HudScalePx(30, sc);
	const int padX = HudScalePx(10, sc), padY = HudScalePx(8, sc);
	const int barW = 88;
	const int gap = HudScalePx(8, sc);
	int textCol = 0;
	for (int r = 0; r < rowN; ++r) {
		wchar_t sec[12]{};
		swprintf_s(sec, 12, L"%.1f", rows[r].rem);
		const int w = SurfTextWFont(g_tankRockNoticeFontId, TankRockKindLabel(rows[r].kind))
			+ gap + SurfTextWFont(g_tankRockNoticeFontId, sec);
		if (w > textCol) textCol = w;
	}
	const int panelW = padX * 2 + textCol + gap + barW;
	const int panelH = padY * 2 + rowN * rowH + (rowN > 1 ? (rowN - 1) * 4 : 0);
	int x = 0, y = 0;
	HudFinalizePos(&g_tankRockNoticeHudAbs, &g_tankRockNoticeHudOffX, &g_tankRockNoticeHudOffY,
		g_tankRockNoticeHudAlign, sw, sh, panelW, panelH, &x, &y);

	const int cr = 255, cg = 72, cb = 64;
	SurfColor(6, 10, 14, 170);
	SurfFill(x + 3, y, x + panelW - 3, y + panelH);
	int ry = y + padY;
	for (int r = 0; r < rowN; ++r) {
		SurfColor(cr, cg, cb, 200);
		SurfFill(x, ry, x + 4, ry + rowH - 2);
		float frac = (rows[r].dur > 0.01f) ? (rows[r].rem / rows[r].dur) : 0.f;
		if (frac < 0.f) frac = 0.f;
		if (frac > 1.f) frac = 1.f;
		wchar_t sec[12]{};
		swprintf_s(sec, 12, L"%.1f", rows[r].rem);
		const wchar_t* label = TankRockKindLabel(rows[r].kind);
		const int labelWpx = SurfTextWFont(g_tankRockNoticeFontId, label);
		const int textY = ry + (rowH - 2 - (g_tankRockNoticeFontTall > 0 ? g_tankRockNoticeFontTall : 16)) / 2;
		SurfTextAt(g_tankRockNoticeFontId, x + padX, textY, RGB(cr, cg, cb), label);
		SurfTextAt(g_tankRockNoticeFontId, x + padX + labelWpx + gap, textY,
			RGB(220, 210, 205), sec);
		const int bx = x + panelW - padX - barW;
		const int by = ry + rowH / 2;
		SurfColor(255, 255, 255, 28);
		SurfFill(bx, by, bx + barW, by + 3);
		const int fw = (int)(barW * frac + 0.5f);
		if (fw > 0) {
			SurfColor(cr, cg, cb, 220);
			SurfFill(bx, by, bx + fw, by + 3);
		}
		ry += rowH + 4;
	}
	if (preview) {
		SurfColor(cr, cg, cb, 120);
		SurfOutline(x, y, x + panelW, y + panelH);
	}
}

void TankRockNoticeHudNudgeScreen(int dx, int dy) {
	HudNudgeAbs(&g_tankRockNoticeHudAbs, &g_tankRockNoticeHudOffX, &g_tankRockNoticeHudOffY,
		g_tankRockNoticeHudAlign, dx, dy);
}

void TankRockNoticeHudResetPos() {
	g_tankRockNoticeHudAlign = 4;
	g_tankRockNoticeHudOffX = 0;
	g_tankRockNoticeHudOffY = 56;
	g_tankRockNoticeHudAbs = false;
}

void ClampTankRockNoticeHud() {
	ClampHud6(&g_tankRockNoticeHudAlign, &g_tankRockNoticeHudOffX, &g_tankRockNoticeHudOffY,
		&g_tankRockNoticeHudFont, g_tankRockNoticeHudAbs);
	g_tankRockNoticeHudScale = HudClampScale(g_tankRockNoticeHudScale);
	if (g_tankRockNoticeMs < 400) g_tankRockNoticeMs = 400;
	if (g_tankRockNoticeMs > 10000) g_tankRockNoticeMs = 10000;
}

void TankRockNoticeHudInvalidateFont() {
	g_tankRockNoticeFontId = 0;
	g_tankRockNoticeFontTall = 0;
}
