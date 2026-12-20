#include "clientux/listen/skeeto_listen_director.h"
#include "shared/skeeto_animation_clock.h"
#include "hud/ammo/skeeto_overlay_frame.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "shared/skeeto_ui_text.h"
#include "hud/satellite/skeeto_hud.h"
#include "hud/team/skeeto_team_hud_icons.h"
#include "settings/skeeto_cap_hud_settings.h"
#include "bus/helpers/skeeto_memread.h"
#include "hud/world/skeeto_director_phase_hud.h"
#include "bus/skeeto_host.h"
#include "shared/skeeto_runtime.h"
#include <cstring>
#include <cstdio>

// Nest screen HUD leftovers: BwSelf / Item / Director / WitchStartle. Settings: team_world + satellite + ammo_map.

void WitchStartleHudResetPos() {
	g_witchStartleHudAlign = 4;
	g_witchStartleHudOffX = 0;
	g_witchStartleHudOffY = 90;
	g_witchStartleHudAbs = false;
}
void BwSelfHudResetPos() {
	g_bwSelfHudAbs = false;
	g_bwSelfHudAlign = 4;
	g_bwSelfHudOffX = 0;
	g_bwSelfHudOffY = 0;
}

void ItemHudResetPos() {
	g_itemHudAlign = 4;
	g_itemHudAbs = false;
	g_itemHudOffX = 150;
	g_itemHudOffY = 90;
}
void WitchStartleHudInvalidateFont() { g_witchStartleFontId = 0; g_witchStartleFontTall = 0; }
void WitchStartleHudNudgeScreen(int dx, int dy) {
	HudNudgeAbs(&g_witchStartleHudAbs, &g_witchStartleHudOffX, &g_witchStartleHudOffY,
		g_witchStartleHudAlign, dx, dy);
}
void BwSelfHudNudgeScreen(int dx, int dy) {
	HudNudgeAbs(&g_bwSelfHudAbs, &g_bwSelfHudOffX, &g_bwSelfHudOffY,
		g_bwSelfHudAlign, dx, dy);
}

void ItemHudNudgeScreen(int dx, int dy) {
	HudNudgeAbs(&g_itemHudAbs, &g_itemHudOffX, &g_itemHudOffY, g_itemHudAlign, dx, dy);
}
// Local black-and-white (third-strike) screen badge — same cracked-heart ECG as world HUD.
void BwSelfHudPaint() {
	const bool preview = HudMenuPage(kMenuPageBwSelfHud);
	if (!HudWantsDraw(g_optBwSelfHud, kMenuPageBwSelfHud)) return;
	if (!g_run.load(std::memory_order_relaxed) || !SkeetoFeaturesOn()) return;
	if (!g_engine || !EngInGame() || EngDrawingLoading()) return;
	if (!MenuEnsureSurf()) return;
	if (!preview && IdleSwapHudQuietActive()) return;

	bool show = preview;
	if (!preview) {
		if (TeamHudLocalIsSpectating()) return;
		const int local = EngLocal();
		if (local <= 0) return;
		void* me = EntGet(local);
		if (!EntReadable(me)) return;
		if (g_offLifeState >= 0 && g_offLifeState <= 0x4000) {
			const unsigned char* pl = (const unsigned char*)me + g_offLifeState;
			if (PtrCommitted(pl) && *pl != 0) return;
		}
		if (g_offIsIncapacitated >= 0 && g_offIsIncapacitated <= 0x4000) {
			const unsigned char* pi = (const unsigned char*)me + g_offIsIncapacitated;
			if (PtrCommitted(pi) && *pi != 0) return;
		}
		if (g_offThirdStrike >= 0 && g_offThirdStrike <= 0x4000) {
			const unsigned char* pt = (const unsigned char*)me + g_offThirdStrike;
			if (PtrCommitted(pt)) show = (*pt != 0);
		}
	}
	if (!show && HudLayoutPeer(g_optBwSelfHud, kMenuPageBwSelfHud))
		show = true;
	if (!show) return;

	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh) || sw < 160 || sh < 120) return;
	const int sc = HudClampScale(g_bwSelfHudScale);
	// Base geometry is 2× menu scale so 100% matches the previous barely-readable 200%.
	const int drawSc = sc * 2;
	const int halfW = HudScalePx(14, sc) * 2;
	const int halfH = HudScalePx(12, sc) * 2;
	const int panelW = halfW * 2 + HudScalePx(4, sc) * 2;
	const int panelH = halfH * 2 + HudScalePx(4, sc) * 2;
	if (!g_bwSelfHudAbs) {
		g_bwSelfHudOffX = sw / 2 - panelW / 2;
		g_bwSelfHudOffY = sh / 2 + HudScalePx(72, sc);
		if (g_bwSelfHudOffX < 0) g_bwSelfHudOffX = 0;
		if (g_bwSelfHudOffY < 0) g_bwSelfHudOffY = 0;
		g_bwSelfHudAbs = true;
	}
	int x = 0, y = 0;
	HudPlaceAbs(sw, sh, panelW, panelH, g_bwSelfHudOffX, g_bwSelfHudOffY, &x, &y);
	const int cx = x + panelW / 2;
	const int cy = y + panelH / 2;
	const int pulse = 220 + (int)(((GetTickCount() / 110u) % 2u) * 28);
	WorldNoticeDrawBlackWhite(cx, cy, pulse, drawSc, WorldNoticeBadge::SelfBlackWhite);
}

void ItemHudSample() {
	const DWORD now = GetTickCount();
	if (g_itemHudSampleAt && now - g_itemHudSampleAt < 100u) return;
	g_itemHudSampleAt = now;
	g_itemHudNade = g_itemHudKit = g_itemHudPills = TW_None;
	const int local = EngLocal();
	if (local <= 0) return;
	void* me = EntGet(local);
	if (!EntReadable(me) || TeamHudLocalIsSpectating()) return;
	TeamHudSlot tmp{};
	// Same 100 ms cadence as before, but share the local inventory snapshot with
	// Team/Ammo HUD consumers instead of doing a second 16-handle walk.
	if (local <= 32)
		TeamHudReadWepsCached(me, local, &tmp, 100u);
	else
		TeamHudReadWeps(me, &tmp);
	g_itemHudNade = tmp.nade;
	g_itemHudKit = tmp.kit;
	g_itemHudPills = tmp.pills;
}

void ItemHudPaint() {
	const bool preview = HudMenuPage(kMenuPageItemHud);
	if (!preview && IdleSwapHudQuietActive()) return;
	if (!HudWantsDraw(g_optItemHud, kMenuPageItemHud)) return;
	if (!g_run.load(std::memory_order_relaxed) || !SkeetoFeaturesOn()) return;
	if (!g_engine || !EngInGame() || EngDrawingLoading() || !MenuEnsureSurf()) return;
	ItemHudSample();
	int items[3] = { g_itemHudNade, g_itemHudKit, g_itemHudPills };
	if (preview) {
		if (!items[0]) items[0] = TW_Molly;
		if (!items[1]) items[1] = TW_Kit;
		if (!items[2]) items[2] = TW_Pills;
	}
	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh)) return;
	const int sc = HudClampScale(g_itemHudScale);
	const int pad = HudScalePx(6, sc);
	const int cell = HudScalePx(42, sc);
	const int gap = HudScalePx(4, sc);
	const int icon = HudScalePx(30, sc);
	const int panelW = pad * 2 + cell;
	const int panelH = pad * 2 + cell * 3 + gap * 2;
	int x = 0, y = 0;
	HudFinalizePos(&g_itemHudAbs, &g_itemHudOffX, &g_itemHudOffY, g_itemHudAlign,
		sw, sh, panelW, panelH, &x, &y);
	HudPanelShadow(x, y, panelW, panelH);
	HudGlassBody(x, y, panelW, panelH);
	const COLORREF accents[3] = { RGB(255, 166, 62), RGB(86, 220, 178), RGB(115, 190, 255) };
	for (int i = 0; i < 3; ++i) {
		const int cy = y + pad + i * (cell + gap);
		const COLORREF c = accents[i];
		SurfColor(255, 255, 255, items[i] ? 18 : 8);
		SurfFill(x + pad, cy, x + pad + cell, cy + cell);
		SurfColor(GetRValue(c), GetGValue(c), GetBValue(c), items[i] ? 210 : 65);
		SurfFill(x + pad, cy, x + pad + HudScalePx(2, sc), cy + cell);
		SurfOutline(x + pad, cy, x + pad + cell, cy + cell);
		if (items[i]) {
			const int ix = x + pad + (cell - icon) / 2;
			const int iy = cy + (cell - icon) / 2;
			TeamHudDrawIconEx(ix, iy, icon, icon, items[i], nullptr, false, false);
		} else {
			const int mid = cy + cell / 2;
			SurfColor(150, 160, 170, 80);
			SurfFill(x + pad + cell / 3, mid, x + pad + cell * 2 / 3, mid + 1);
		}
	}
	HudCornerBrackets(x, y, panelW, panelH, HudScalePx(8, sc), RGB(110, 220, 205), preview ? 200 : 105);
}

void DirectorHudPaint() {
	const bool preview = HudMenuPage(17);
	if (IdleSwapDeferEntityHud(preview)) return;
	if (!HudWantsDraw(g_optCustomDirectorHud, 17)) return;
	if (!g_run.load(std::memory_order_relaxed) || !SkeetoFeaturesOn()) return;
	if (!g_engine || !EngInGame() || EngDrawingLoading()) return;
	if (!MenuEnsureSurf()) return;
	TeamHudEnsureFonts();
	SurfEnsureSpeedTimerFonts();
	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh)) return;

	const TeamHudSlot* cols[kTeamHudMax + 1]{};
	int nCols = 0;
	auto pushCol = [&](const TeamHudSlot& sl) {
		if (!sl.present || nCols >= kTeamHudMax + 1) return;
		cols[nCols++] = &sl;
	};
	pushCol(g_teamHudLocal);
	for (int i = 0; i < kTeamHudMax; ++i)
		pushCol(g_teamHudSlots[i]);
	for (int a = 1; a < nCols; ++a) {
		const TeamHudSlot* t = cols[a];
		int j = a;
		while (j > 0 && cols[j - 1]->ent > t->ent) {
			cols[j] = cols[j - 1];
			--j;
		}
		cols[j] = t;
	}
	int n = nCols;
	if (n <= 0) {
		if (!preview && !HudLayoutPeer(g_optCustomDirectorHud, 17)) return;
		n = 4;
		for (int i = 0; i < n; ++i) cols[i] = nullptr;
	}
	const int sc = g_dirHudScale;
	const int colW = HudScalePx(54, sc);
	const int barH = HudScalePx(92, sc);
	const int face = HudScalePx(36, sc);
	const int pad = HudScalePx(12, sc);
	const int headerH = HudScalePx(22, sc);
	const int headerGap = HudScalePx(9, sc);
	const int panelW = n * colW + pad * 2;
	const int panelH = pad + headerH + headerGap + barH + HudScalePx(8, sc) + face + HudScalePx(28, sc);
	int x = 0, y = 0;
	HudFinalizePos(&g_dirHudAbs, &g_dirHudX, &g_dirHudY, 4, sw, sh, panelW, panelH, &x, &y);

	const COLORREF accent = RGB(80, 210, 230);
	HudPanelShadow(x, y, panelW, panelH);
	HudGlassBody(x, y, panelW, panelH);
	HudTopAccent(x, y, panelW, accent, 2);
	HudCornerBrackets(x, y, panelW, panelH, HudScalePx(10, sc), accent, preview ? 200 : 110);

	if (g_hudSubFont) {
		int tempo = 0;
		bool haveTempo = DirectorTempoRead(&tempo);
		if (preview && !haveTempo) {
			haveTempo = true;
			tempo = 0;
		}
		const wchar_t* mood = haveTempo ? DirectorTempoName(tempo) : nullptr;
		if (mood && mood[0])
			HudTagPill(x + pad, y + pad + 2, g_hudSubFont, mood, RGB(255, 244, 236), DirectorTempoColor(tempo));
	}

	const int barTop = y + pad + headerH + headerGap;
	for (int c = 0; c < n; ++c) {
		const TeamHudSlot* sp = cols[c];
		const TeamHudSlot& s = sp ? *sp : g_teamHudSlots[c];
		const int cx = x + pad + c * colW;
		const int barX = cx + HudScalePx(12, sc);
		const int barW = HudScalePx(26, sc);
		const int barY = barTop;
		SurfColor(6, 8, 12, 220);
		SurfFill(barX, barY, barX + barW, barY + barH);
		SurfColor(255, 255, 255, 30);
		SurfOutline(barX, barY, barX + barW, barY + barH);
		const int y50 = barY + barH - barH * 50 / 100;
		const int y85 = barY + barH - barH * 85 / 100;
		SurfColor(255, 255, 255, 40);
		SurfFill(barX, y50, barX + barW, y50 + 1);
		SurfFill(barX, y85, barX + barW, y85 + 1);
		int h = (sp && sp->present) ? (sp->intensity * barH / 100) : (preview ? (40 + c * 12) * barH / 100 : 0);
		if (h < 0) h = 0;
		if (h > barH) h = barH;
		int iv = (sp && sp->present) ? sp->intensity : (preview ? (40 + c * 12) : 0);
		int cr = 80, cg = 220, cb = 120;
		HudIntensityColor(iv, &cr, &cg, &cb);
		if (h > 0) {
			SurfColor(cr, cg, cb, 240);
			SurfFill(barX + 1, barY + barH - h, barX + barW - 1, barY + barH - 1);
			SurfColor(255, 255, 255, 50);
			SurfFill(barX + 2, barY + barH - h, barX + barW - 2, barY + barH - h + 1);
		}
		wchar_t ivBuf[8]{};
		swprintf_s(ivBuf, 8, L"%d", iv);
		if (g_hudSubFont) {
			const int iw = SurfTextWFont(g_hudSubFont, ivBuf);
			SurfTextAt(g_hudSubFont, barX + (barW - iw) / 2, barY - HudScalePx(14, sc), RGB(cr, cg, cb), ivBuf);
		}
		const int fx = cx + (colW - face) / 2;
		const int fy = barY + barH + HudScalePx(8, sc);
		const bool present = sp && sp->present;
		const bool dead = present && sp->dead;
		const int idFace = TeamHudBindPlayerFace(present ? sp->steamAccount : 0,
			present ? sp->character : c, present && sp->incap);
		if (idFace >= 0) {
			const int brightness = dead ? 110 : 255;
			SurfColor(brightness, brightness, brightness, present ? 255 : 90);
			SurfDrawTextured(fx, fy, fx + face, fy + face, idFace);
		} else {
			SurfColor(30, 36, 46, 200);
			SurfFill(fx, fy, fx + face, fy + face);
		}
		if (dead) {
			const int inset = face / 4;
			const int right = fx + face - inset - 1;
			const int bottom = fy + face - inset - 1;
			SurfColor(255, 128, 128, 255);
			SurfLine(fx + inset, fy + inset, right, bottom);
			SurfLine(fx + inset, bottom, right, fy + inset);
		}
	}
	if (preview) {
		SurfColor(80, 210, 230, 170);
		SurfOutline(x, y, x + panelW, y + panelH);
	}
}

void WitchStartleHudClear() {
	g_witchStartleUntil = 0;
	g_witchStartleT0 = 0;
	g_witchStartleName[0] = 0;
}

void WitchStartleFillName(int entIdx, void* e, wchar_t* out, int cap) {
	if (!out || cap <= 0) return;
	out[0] = 0;
	int character = -1;
	if (e && g_offSurvivorCharacter >= 0 && g_offSurvivorCharacter <= 0x4000) {
		const int* pc = (const int*)((const uint8_t*)e + g_offSurvivorCharacter);
		if (PtrCommitted(pc) && *pc >= 0 && *pc <= 7)
			character = *pc;
	}
	// L4D1 survivors reuse the raw 0..3 values used by the L4D2 cast. Resolve
	// the generation from this survivor's model/name before selecting a custom
	// BOT name; this is one event entity lookup and does not add a scan.
	character = TeamHudResolveProp(entIdx, e, character);
	PlayerInfo pi{};
	const bool havePi = entIdx > 0 && EngPlayerInfo(entIdx, &pi);
	if (havePi && PlayerInfoIsBot(pi) && g_optClientBotNames
		&& character >= 0 && character < kBotNameCount
		&& g_clientBotNames[character][0]) {
		wcsncpy(out, g_clientBotNames[character], cap - 1);
		out[cap - 1] = 0;
		return;
	}
	if (havePi && pi.name[0]) {
		MultiByteToWideChar(CP_UTF8, 0, pi.name, -1, out, cap);
		out[cap - 1] = 0;
		if (out[0]) return;
	}
	wcsncpy(out, TeamHudCharName(character), cap - 1);
	out[cap - 1] = 0;
	if (!out[0] || (out[0] == L'?' && !out[1]))
		wcsncpy(out, UiText(UiId::Text_d455cf05, L"幸存者"), cap - 1);
	out[cap - 1] = 0;
}

void WitchStartleHudEnsureFonts() {
	ClampWitchStartleHud();
	const int flags = kFontFlagAntiAlias | kFontFlagDropShadow | kFontFlagOutline;
	const int want = HudFontPx(g_witchStartleHudFont);
	if (!g_witchStartleFontId || g_witchStartleFontTall != want) {
		static SurfOwnedHudFont witchStartleFont;
		unsigned long f = SurfAcquireOwnedHudFont(witchStartleFont, want, 800, flags);
		if (f) { g_witchStartleFontId = f; g_witchStartleFontTall = want; }
	}
}

void WitchStartleHudPaint() {
	bool preview = HudMenuPage(kMenuPageWitchStartleHud);
	const bool peer = HudLayoutPeer(g_optWitchStartleHud, kMenuPageWitchStartleHud);
	if (!HudWantsDraw(g_optWitchStartleHud, kMenuPageWitchStartleHud)
		&& !(g_optWitchStartleHud && g_witchStartleUntil))
		return;
	if (!g_run.load(std::memory_order_relaxed) || !SkeetoFeaturesOn()) return;
	if (!g_engine || !EngInGame() || EngDrawingLoading()) return;
	const DWORD now = SkeetoAnimationMs();
	const bool live = g_optWitchStartleHud && g_witchStartleUntil && now < g_witchStartleUntil;
	if (!preview && !live) {
		if (g_witchStartleUntil)
			WitchStartleHudClear();
		if (!peer) return;
		preview = true;
	}
	if (!MenuEnsureSurf()) return;
	WitchStartleHudEnsureFonts();
	if (!g_witchStartleFontId) return;

	int alpha = 255;
	if (!preview) {
		alpha = SkeetoNoticeAlpha(now - g_witchStartleT0, 4500u);
		if (alpha < 12) return;
	}

	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh) || sw < 160 || sh < 120) return;
	const int sc = g_witchStartleHudScale;
	wchar_t text[96]{};
	if (preview)
		wcsncpy(text, UiText(UiId::Text_3eb17d28, L"Ellis 惊扰了 Witch"), 95);
	else if (g_witchStartleName[0])
		swprintf_s(text, 96, UiText(UiId::Text_391e1347, L"%s 惊扰了 Witch"), g_witchStartleName);
	else
		wcsncpy(text, UiText(UiId::Text_265aa3d6, L"幸存者 惊扰了 Witch"), 95);
	text[95] = 0;
	const int textW = SurfTextWFont(g_witchStartleFontId, text);
	const int textH = g_witchStartleFontTall > 0 ? g_witchStartleFontTall + 2 : 20;
	const int stripe = HudScalePx(4, sc);
	const int icon = HudScalePx(22, sc);
	const int padX = HudScalePx(12, sc);
	const int padY = HudScalePx(8, sc);
	const int panelW = stripe + padX + icon + padX + textW + padX;
	const int panelH = padY * 2 + (textH > icon ? textH : icon);
	int x = 0, y = 0;
	HudFinalizePos(&g_witchStartleHudAbs, &g_witchStartleHudOffX, &g_witchStartleHudOffY,
		g_witchStartleHudAlign, sw, sh, panelW, panelH, &x, &y);
	const COLORREF accent = RGB(255, 72, 58);
	HudPanelShadow(x, y, panelW, panelH);
	SurfColor(12, 8, 10, alpha * 118 / 255);
	SurfFill(x, y, x + panelW, y + panelH);
	SurfColor(255, 255, 255, alpha * 16 / 255);
	SurfFill(x + stripe + 1, y + 1, x + panelW - 1, y + 2);
	SurfColor(255, 72, 58, alpha * 235 / 255);
	SurfFill(x, y, x + stripe, y + panelH);
	HudCornerBrackets(x, y, panelW, panelH, 8, accent, preview ? alpha * 190 / 255 : alpha * 150 / 255);

	const int icx = x + stripe + padX + icon / 2;
	const int icy = y + panelH / 2;
	const int ih = icon, iHalf = icon / 2;
	for (int iy = 0; iy < ih; ++iy) {
		const int span = (iHalf * iy + ih / 2) / ih;
		SurfColor(255, 56, 48, alpha);
		SurfFill(icx - span, icy - ih / 2 + iy, icx + span + 1, icy - ih / 2 + iy + 1);
	}
	SurfColor(18, 6, 6, alpha);
	for (int iy = 3; iy < ih - 3; ++iy) {
		int span = (iHalf * iy + ih / 2) / ih - 2;
		if (span < 1) continue;
		SurfFill(icx - span, icy - ih / 2 + iy, icx + span + 1, icy - ih / 2 + iy + 1);
	}
	WorldNoticeThickLine(icx - 5, icy - 1, icx + 6, icy + 5, 2, 236, 228, 214, alpha);
	WorldNoticeThickLine(icx - 6, icy + 2, icx + 5, icy + 8, 2, 236, 228, 214, alpha);
	SurfColor(255, 236, 220, alpha);
	SurfFill(icx - 1, icy - ih / 2 + 4, icx + 2, icy - ih / 2 + 10);
	SurfFill(icx - 1, icy - ih / 2 + 12, icx + 2, icy - ih / 2 + 14);

	const int tx = x + stripe + padX + icon + padX;
	const int ty = y + (panelH - textH) / 2;
	SurfTextAt(g_witchStartleFontId, tx, ty, RGB(255, 232, 224), text);
	if (preview) {
		SurfColor(255, 72, 58, alpha * 130 / 255);
		SurfOutline(x, y, x + panelW, y + panelH);
	}
}

void WitchStartleOnEvent(void* ev) {
	if (!g_optWitchStartleHud && !g_optWorldWitchStartle) return;
	if (!ev || !SkeetoFeaturesOn()) return;
	if (!EvBool(ev, "first", true)) return;
	const int ent = WorldNoticeEventPlayer(ev, "userid");
	if (ent <= 0) return;
	void* e = EntGet(ent);
	if (!EntReadable(e) || g_offTeam < 0 || g_offTeam > 0x4000) return;
	const int* team = (const int*)((const uint8_t*)e + g_offTeam);
	if (!PtrCommitted(team) || *team != 2) return;

	wchar_t name[24]{};
	WitchStartleFillName(ent, e, name, 24);
	const DWORD now = SkeetoAnimationMs();
	if (g_optWitchStartleHud) {
		g_witchStartleT0 = now;
		g_witchStartleUntil = now + 4500u;
		wcsncpy(g_witchStartleName, name[0] ? name : UiText(UiId::Text_d455cf05, L"幸存者"), 23);
		g_witchStartleName[23] = 0;
	}
	if (g_optWorldWitchStartle && WorldNoticeSurvivorEnt(ent)) {
		int slot = -1;
		for (int i = 0; i < kTeamHudMax; ++i) {
			if (g_worldWitchStartleNotice[i].ent == ent) { slot = i; break; }
			if (slot < 0 && !g_worldWitchStartleNotice[i].until) slot = i;
		}
		if (slot < 0) slot = 0;
		g_worldWitchStartleNotice[slot].ent = ent;
		g_worldWitchStartleNotice[slot].born = now;
		g_worldWitchStartleNotice[slot].until = now + 5000u;
		g_worldWitchStartleAny = true;
	}
	Log("witch_harasser_set first=1 ent=%d", ent);
}
