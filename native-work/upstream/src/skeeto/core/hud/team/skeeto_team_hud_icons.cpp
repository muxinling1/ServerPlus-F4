#include "hud/team/skeeto_team_hud_icons.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "hud/satellite/skeeto_hud.h"
#include "shared/skeeto_ui_text.h"
#include <cstdio>
#include <cstring>

namespace {
struct TeamHudSprite {
	const char* sheet;
	short x, y, w, h;
};
}

bool TeamHudIsNade(int k) { return k == TW_Molly || k == TW_Pipe || k == TW_Bile; }

bool TeamHudIsKit(int k) { return k == TW_Kit || k == TW_Defib || k == TW_Exp || k == TW_Inc; }

bool TeamHudIsPills(int k) { return k == TW_Pills || k == TW_Adren; }

static bool TeamHudIsItemKind(int kind) {
	return TeamHudIsNade(kind) || TeamHudIsKit(kind) || TeamHudIsPills(kind);
}

const wchar_t* TeamHudWepLabel(int k) {
	switch (k) {
	case TW_Pistol: return UiText(UiId::Text_7f1448b1, L"手枪");
	case TW_Magnum: return UiText(UiId::Text_a129e9f1, L"马格南");
	case TW_Melee: return UiText(UiId::Text_2283d3cc, L"近战");
	case TW_Saw: return UiText(UiId::Text_50b93562, L"电锯");
	case TW_Smg: return UiText(UiId::Text_93f3cca9, L"冲锋枪");
	case TW_SmgS: return UiText(UiId::Text_05f424aa, L"消音冲锋");
	case TW_Mp5: return L"MP5";
	case TW_Pump: return UiText(UiId::Text_49a41c07, L"木喷");
	case TW_Chrome: return UiText(UiId::Text_826b934e, L"铁喷");
	case TW_Auto: return UiText(UiId::Text_b6c25de4, L"连喷");
	case TW_Spas: return L"SPAS";
	case TW_M16: return L"M16";
	case TW_Ak: return L"AK47";
	case TW_Scar: return L"SCAR";
	case TW_Sg: return L"SG552";
	case TW_M60: return L"M60";
	case TW_Hunt: return UiText(UiId::Text_414e5dc6, L"猎枪");
	case TW_Mil: return UiText(UiId::Text_30aed739, L"军用狙击");
	case TW_Scout: return L"Scout";
	case TW_Awp: return L"AWP";
	case TW_GL: return UiText(UiId::Text_e20cacf7, L"榴弹");
	case TW_Molly: return UiText(UiId::Text_d5d47924, L"燃烧瓶");
	case TW_Pipe: return UiText(UiId::Text_64eedd37, L"土制");
	case TW_Bile: return UiText(UiId::Text_3341288f, L"胆汁");
	case TW_Kit: return UiText(UiId::Text_be7e1d54, L"医疗包");
	case TW_Defib: return UiText(UiId::Text_d9fa0654, L"电击器");
	case TW_Exp: return UiText(UiId::Text_5177aadc, L"高爆包");
	case TW_Inc: return UiText(UiId::Text_9ccc30d2, L"燃烧包");
	case TW_Pills: return UiText(UiId::Text_31585ad1, L"止痛药");
	case TW_Adren: return UiText(UiId::Text_d8df1ca7, L"肾上腺素");
	case TW_Carry: return UiText(UiId::Text_709c923b, L"携带物");
	default: return L"";
	}
}

static int TeamHudWepMatList(int k, const char** out, int maxOut) {
	if (!out || maxOut <= 0) return 0;
	const char* a = nullptr;
	const char* b = nullptr;
	const char* c = nullptr;
	const char* d = nullptr;
	switch (k) {
	case TW_Pistol: a = "vgui/hud/icon_pistol"; break;
	case TW_Magnum: a = "vgui/hud/icon_pistol_magnum"; b = "vgui/hud/icon_pistol"; break;
	case TW_Melee: a = "vgui/hud/icon_melee"; break;
	case TW_Saw: a = "vgui/hud/icon_chainsaw"; break;
	case TW_Smg: a = "vgui/hud/icon_smg"; break;
	case TW_SmgS: a = "vgui/hud/icon_smg_silenced"; break;
	case TW_Mp5: a = "vgui/hud/icon_smg_mp5"; break;
	case TW_Pump: a = "vgui/hud/icon_pumpshotgun"; break;
	case TW_Chrome: a = "vgui/hud/icon_shotgun_chrome"; break;
	case TW_Auto: a = "vgui/hud/icon_autoshotgun"; break;
	case TW_Spas: a = "vgui/hud/icon_shotgun_spas"; break;
	case TW_M16: a = "vgui/hud/icon_rifle"; break;
	case TW_Ak: a = "vgui/hud/icon_rifle_ak47"; b = "vgui/hud/icon_ak47"; break;
	case TW_Scar: a = "vgui/hud/icon_rifle_desert"; b = "vgui/hud/icon_desert_rifle"; break;
	case TW_Sg: a = "vgui/hud/icon_rifle_sg552"; b = "vgui/hud/icon_sg552"; break;
	case TW_M60: a = "vgui/hud/icon_rifle_m60"; b = "vgui/hud/icon_m60"; break;
	case TW_Hunt: a = "vgui/hud/icon_hunting_rifle"; b = "vgui/hud/icon_sniper_hunting"; break;
	case TW_Mil: a = "vgui/hud/icon_sniper_military"; break;
	case TW_Scout: a = "vgui/hud/icon_sniper_scout"; b = "vgui/hud/icon_scout"; break;
	case TW_Awp: a = "vgui/hud/icon_sniper_awp"; b = "vgui/hud/icon_awp"; break;
	case TW_GL: a = "vgui/hud/icon_grenade_launcher"; break;
	case TW_Molly: a = "vgui/hud/icon_molotov"; b = "vgui/hud/icon_molotov_small"; break;
	case TW_Pipe: a = "vgui/hud/icon_pipebomb"; b = "vgui/hud/icon_pipe_bomb"; break;
	case TW_Bile: a = "vgui/hud/icon_vomitjar"; b = "vgui/hud/icon_bile"; break;
	case TW_Kit: a = "vgui/hud/icon_first_aid_kit"; b = "vgui/hud/icon_first_aid"; c = "vgui/hud/icon_medkit"; break;
	case TW_Defib: a = "vgui/hud/icon_defibrillator"; b = "vgui/hud/icon_defib"; break;
	case TW_Exp: a = "vgui/hud/icon_upgradepack_explosive"; break;
	case TW_Inc: a = "vgui/hud/icon_upgradepack_incendiary"; break;
	case TW_Pills: a = "vgui/hud/icon_pills"; b = "vgui/hud/icon_pain_pills"; c = "vgui/hud/icon_painpills"; break;
	case TW_Adren: a = "vgui/hud/icon_adrenaline"; b = "vgui/hud/icon_adren"; break;
	default: return 0;
	}
	int n = 0;
	if (a && n < maxOut) out[n++] = a;
	if (b && n < maxOut) out[n++] = b;
	if (c && n < maxOut) out[n++] = c;
	if (d && n < maxOut) out[n++] = d;
	return n;
}

static bool TeamHudMeleeSprite(const char* stem, TeamHudSprite* out) {
	if (!stem || !stem[0] || !out) return false;
	struct MeleeMap { const char* stem; TeamHudSprite sp; };
	static const MeleeMap kMap[] = {
		{ "fireaxe", { "vgui/hud/iconsheet2", 0, 320, 128, 64 } },
		{ "baseball_bat", { "vgui/hud/iconsheet2", 128, 320, 128, 64 } },
		{ "frying_pan", { "vgui/hud/iconsheet2", 256, 320, 128, 64 } },
		{ "machete", { "vgui/hud/iconsheet2", 384, 320, 128, 64 } },
		{ "cricket_bat", { "vgui/hud/iconsheet2", 0, 384, 128, 64 } },
		{ "tonfa", { "vgui/hud/iconsheet2", 0, 448, 128, 64 } },
		{ "katana", { "vgui/hud/iconsheet2", 128, 448, 128, 64 } },
		{ "crowbar", { "vgui/hud/iconsheet2", 256, 448, 128, 64 } },
		{ "electric_guitar", { "vgui/hud/iconsheet2", 256, 256, 128, 64 } },
		{ "guitar", { "vgui/hud/iconsheet2", 256, 256, 128, 64 } },
		{ "knife", { "vgui/hud/iconsheet3", 392, 0, 128, 64 } },
		{ "golfclub", { "vgui/hud/iconsheet2", 128, 320, 128, 64 } },
		{ "pitchfork", { "vgui/hud/iconsheet2", 0, 320, 128, 64 } },
		{ "shovel", { "vgui/hud/iconsheet2", 0, 320, 128, 64 } },
	};
	for (int i = 0; i < (int)(sizeof(kMap) / sizeof(kMap[0])); ++i) {
		if (!_stricmp(stem, kMap[i].stem)) { *out = kMap[i].sp; return true; }
	}
	return false;
}

static bool TeamHudSpriteFor(int kind, const char* meleeStem, bool dualPistols, TeamHudSprite* out) {
	if (!out) return false;
	if (kind == TW_Melee) {
		// No stem → no sheet tile. Callers must use icon_melee / icon_<stem> mats.
		// Old default was katana UV, which made every unknown melee look like a katana.
		return TeamHudMeleeSprite(meleeStem, out);
	}
	switch (kind) {
	case TW_Pistol:
		if (dualPistols)
			*out = { "vgui/hud/iconsheet", 192, 320, 64, 64 };
		else
			*out = { "vgui/hud/iconsheet", 256, 320, 64, 64 };
		return true;
	case TW_Magnum: *out = { "vgui/hud/iconsheet", 320, 256, 64, 64 }; return true;
	case TW_Saw: *out = { "vgui/hud/iconsheet2", 384, 384, 128, 64 }; return true;
	case TW_Smg: *out = { "vgui/hud/iconsheet", 0, 384, 128, 64 }; return true;
	case TW_SmgS: *out = { "vgui/hud/iconsheet2", 256, 0, 128, 64 }; return true;
	case TW_Mp5: return false; // no distinct sheet tile (don't fake as uzi)
	case TW_Pump: *out = { "vgui/hud/iconsheet", 320, 320, 192, 64 }; return true;
	case TW_Chrome: *out = { "vgui/hud/iconsheet2", 192, 192, 192, 64 }; return true;
	case TW_Auto: *out = { "vgui/hud/iconsheet", 0, 448, 192, 64 }; return true;
	case TW_Spas: *out = { "vgui/hud/iconsheet2", 256, 64, 128, 64 }; return true;
	// L4D1 sheet names: equip_machinegun = M16, equip_rifle = hunting rifle.
	case TW_M16: *out = { "vgui/hud/iconsheet", 128, 384, 192, 64 }; return true;
	case TW_Ak: return false;
	case TW_Scar: *out = { "vgui/hud/iconsheet2", 128, 128, 128, 64 }; return true;
	case TW_Sg: return false;
	case TW_M60: return false;
	case TW_Hunt: *out = { "vgui/hud/iconsheet", 320, 384, 192, 64 }; return true;
	case TW_Mil: *out = { "vgui/hud/iconsheet2", 0, 192, 192, 64 }; return true;
	case TW_Scout: return false;
	case TW_Awp: return false;
	case TW_GL: *out = { "vgui/hud/iconsheet2", 0, 256, 191, 64 }; return true;
	case TW_Molly: *out = { "vgui/hud/iconsheet", 192, 256, 64, 64 }; return true;
	case TW_Pipe: *out = { "vgui/hud/iconsheet", 128, 256, 64, 64 }; return true;
	case TW_Bile: return false;
	// Current weapon script uses vgui/hud/icon_first_aid_kit (64x64). The older
	// base script used iconsheet 128,320; icon_medkit is a different UI texture.
	case TW_Kit: *out = { "vgui/hud/iconsheet", 128, 320, 64, 64 }; return true;
	case TW_Defib: *out = { "vgui/hud/iconsheet2", 192, 256, 64, 64 }; return true;
	case TW_Exp: *out = { "vgui/hud/iconsheet2", 448, 128, 64, 64 }; return true;
	case TW_Inc: *out = { "vgui/hud/iconsheet", 256, 448, 64, 64 }; return true;
	case TW_Pills: *out = { "vgui/hud/iconsheet", 0, 256, 64, 64 }; return true;
	case TW_Adren: *out = { "vgui/hud/iconsheet2", 384, 0, 64, 64 }; return true;
	default: return false;
	}
}

static bool TeamHudLooksLikeSheet(int tw, int th) {
	// iconsheet / iconsheet2 = 512²; iconsheet3 = 512×128.
	if (tw >= 480 && th >= 480) return true;
	if (tw >= 480 && th >= 96 && tw >= th * 2) return true;
	return false;
}

static int g_teamHudIconAlpha = 255;

void TeamHudSetIconAlpha(int a) {
	if (a < 0) a = 0;
	if (a > 255) a = 255;
	g_teamHudIconAlpha = a;
}

static bool g_teamHudIconMirror = false;

void TeamHudSetIconMirror(bool on) {
	g_teamHudIconMirror = on;
}

// All icon blits end here. Mirror = swap s0/s1; DrawTexturedSubRect and its clip remap texcoords
// linearly, so a reversed range flips the image without changing the rect.
static bool TeamHudBlitUv(int x0, int y0, int x1, int y1, int id, float s0, float t0, float s1, float t1) {
	if (g_teamHudIconMirror)
		return SurfDrawTexturedUv(x0, y0, x1, y1, id, s1, t0, s0, t1);
	return SurfDrawTexturedUv(x0, y0, x1, y1, id, s0, t0, s1, t1);
}

static bool TeamHudBlitIconFill(int x, int y, int w, int h, int id, float s0, float t0, float s1, float t1) {
	if (id < 0 || w < 1 || h < 1) return false;
	SurfColor(255, 255, 255, g_teamHudIconAlpha);
	return TeamHudBlitUv(x, y, x + w, y + h, id, s0, t0, s1, t1);
}

static bool TeamHudBlitIconContain(int x, int y, int w, int h, int id, float s0, float t0, float s1, float t1, float tileAr) {
	if (id < 0 || w < 1 || h < 1) return false;
	float ar = tileAr > 0.05f ? tileAr : 2.5f;
	int dw = w, dh = h;
	const float boxAr = (float)w / (float)h;
	if (ar > boxAr) {
		dh = (int)(w / ar + 0.5f);
		if (dh < 1) dh = 1;
		if (dh > h) dh = h;
	} else {
		dw = (int)(h * ar + 0.5f);
		if (dw < 1) dw = 1;
		if (dw > w) dw = w;
	}
	const int dx = x + (w - dw) / 2;
	const int dy = y + (h - dh) / 2;
	SurfColor(255, 255, 255, g_teamHudIconAlpha);
	return TeamHudBlitUv(dx, dy, dx + dw, dy + dh, id, s0, t0, s1, t1);
}

static bool TeamHudBlitSpriteVanilla(int x, int y, int w, int h, const TeamHudSprite& sp) {
	if (!sp.sheet || w < 1 || h < 1) return false;
	const int id = SurfHudMat(sp.sheet);
	if (id < 0) return false;
	int sheetW = 512, sheetH = 512;
	if (strstr(sp.sheet, "iconsheet3"))
		sheetH = 128;
	const float s0 = (float)sp.x / (float)sheetW;
	const float t0 = (float)sp.y / (float)sheetH;
	const float s1 = (float)(sp.x + sp.w) / (float)sheetW;
	const float t1 = (float)(sp.y + sp.h) / (float)sheetH;
	const float ar = (sp.h > 0) ? ((float)sp.w / (float)sp.h) : 2.f;
	int dw = w, dh = h;
	const float boxAr = (float)w / (float)h;
	if (ar > boxAr) {
		dh = (int)(w / ar + 0.5f);
		if (dh < 1) dh = 1;
		if (dh > h) dh = h;
	} else {
		dw = (int)(h * ar + 0.5f);
		if (dw < 1) dw = 1;
		if (dw > w) dw = w;
	}
	const int dx = x + (w - dw) / 2;
	const int dy = y + (h - dh) / 2;
	SurfColor(255, 255, 255, g_teamHudIconAlpha);
	return TeamHudBlitUv(dx, dy, dx + dw, dy + dh, id, s0, t0, s1, t1);
}

static bool TeamHudBlitSpriteFill(int x, int y, int w, int h, const TeamHudSprite& sp, int sheetIdOpt) {
	// Prefer vanilla path (hardcoded sheet UV). sheetIdOpt kept for mod-aliased sheets in non-primary slots.
	if (sheetIdOpt < 0)
		return TeamHudBlitSpriteVanilla(x, y, w, h, sp);
	int tw = 0, th = 0;
	if (!SurfHudMatSize(sheetIdOpt, &tw, &th) || tw < 1 || th < 1)
		return TeamHudBlitSpriteVanilla(x, y, w, h, sp);
	// If size isn't a real sheet, UV math would sliver — fall back to vanilla sheet.
	if (!TeamHudLooksLikeSheet(tw, th))
		return TeamHudBlitSpriteVanilla(x, y, w, h, sp);
	const float s0 = (float)sp.x / (float)tw;
	const float t0 = (float)sp.y / (float)th;
	const float s1 = (float)(sp.x + sp.w) / (float)tw;
	const float t1 = (float)(sp.y + sp.h) / (float)th;
	return TeamHudBlitIconFill(x, y, w, h, sheetIdOpt, s0, t0, s1, t1);
}

static float TeamHudSafeUvWidth(int kind, int tw, int th) {
	if (tw < 1 || th < 1) return 1.f;
	if (TeamHudLooksLikeSheet(tw, th))
		return 1.f; // caller uses sprite UV instead
	if (TeamHudIsItemKind(kind) || kind == TW_Pistol || kind == TW_Magnum) {
		if (tw > th + (th / 5))
			return (float)th / (float)tw; // left square only
		return 1.f;
	}
	// Guns / melee: only crop extreme dual-packs (left ≈2:1).
	if (tw >= th * 3 + th / 2)
		return (float)(th * 2) / (float)tw;
	return 1.f;
}

// Same path as teammate primary weapon icons: letterbox Contain + full/standalone mats.
// Do not use TeamHudDrawIconEx Fill here — small HUD slots + failed GetTextureSize
// used to crop to a barrel sliver or skip the mat entirely.
bool TeamHudTryDrawWepIconLetterbox(int x, int y, int w, int h, int kind, const char* meleeStem) {
	TeamHudSprite sp{};
	const bool haveSp = TeamHudSpriteFor(kind, meleeStem, false, &sp);

	const char* mats[8]{};
	char meleeMat[80]{};
	int nMat = 0;
	if (kind == TW_Melee && meleeStem && meleeStem[0]) {
		snprintf(meleeMat, sizeof(meleeMat), "vgui/hud/icon_%s", meleeStem);
		mats[nMat++] = meleeMat;
	}
	nMat += TeamHudWepMatList(kind, mats + nMat, 8 - nMat);

	for (int i = 0; i < nMat; ++i) {
		const int id = SurfHudMat(mats[i]);
		if (id < 0) continue;
		int tw = 0, th = 0;
		if (!SurfHudMatSize(id, &tw, &th) || tw <= 0 || th <= 0) continue;
		if (TeamHudLooksLikeSheet(tw, th)) {
			if (haveSp && TeamHudBlitSpriteFill(x, y, w, h, sp, id))
				return true;
			continue;
		}
		float s1 = 1.f;
		float ar = (float)tw / (float)th;
		if (TeamHudIsItemKind(kind)) {
			s1 = TeamHudSafeUvWidth(kind, tw, th);
			if (s1 > 0.05f) ar = (s1 * (float)tw) / (float)th;
		}
		if (TeamHudBlitIconContain(x, y, w, h, id, 0.f, 0.f, s1, 1.f, ar))
			return true;
	}

	if (haveSp && TeamHudBlitSpriteVanilla(x, y, w, h, sp))
		return true;
	return false;
}

void TeamHudDrawWepIconLetterbox(int x, int y, int w, int h, int kind, const char* meleeStem) {
	if (TeamHudTryDrawWepIconLetterbox(x, y, w, h, kind, meleeStem) || kind == TW_Melee) return;

	const wchar_t* lab = TeamHudWepLabel(kind);
	if (!lab || !lab[0] || !g_teamFontSm) return;
	SurfTextAt(g_teamFontSm, x + 2, y + (h > 16 ? 4 : 1), RGB(230, 230, 220), lab);
}

static void TeamHudDrawIconFallback(int x, int y, int w, int h, int kind) {
	const wchar_t* lab = TeamHudWepLabel(kind);
	if (!lab || !lab[0] || !g_teamFontSm) return;
	if (TeamHudIsKit(kind) || TeamHudIsPills(kind) || kind == TW_Carry) {
		SurfColor(20, 24, 32, 180);
		SurfFill(x, y, x + w, y + h);
	}
	SurfTextAt(g_teamFontSm, x + 2, y + (h > 16 ? 4 : 1), RGB(230, 230, 220), lab);
}

void TeamHudDrawIconEx(int x, int y, int w, int h, int kind, const char* meleeStem, bool dualPistols, bool vanillaOnly) {
	TeamHudSprite sp{};
	const bool haveSp = TeamHudSpriteFor(kind, meleeStem, dualPistols, &sp);

	if (vanillaOnly) {
		if (haveSp && TeamHudBlitSpriteVanilla(x, y, w, h, sp))
			return;
		if (kind == TW_Melee) {
			const int id = SurfHudMat("vgui/hud/icon_melee");
			int tw = 0, th = 0;
			if (id >= 0 && SurfHudMatSize(id, &tw, &th) && tw > 0 && th > 0)
				TeamHudBlitIconContain(x, y, w, h, id, 0.f, 0.f, 1.f, 1.f, (float)tw / (float)th);
			return;
		}
		TeamHudDrawIconFallback(x, y, w, h, kind);
		return;
	}

	const char* mats[8]{};
	char meleeMat[80]{};
	int nMat = 0;
	if (kind == TW_Melee && meleeStem && meleeStem[0]) {
		snprintf(meleeMat, sizeof(meleeMat), "vgui/hud/icon_%s", meleeStem);
		mats[nMat++] = meleeMat;
	}
	nMat += TeamHudWepMatList(kind, mats + nMat, 8 - nMat);

	for (int i = 0; i < nMat; ++i) {
		const int id = SurfHudMat(mats[i]);
		if (id < 0) continue;
		int tw = 0, th = 0;
		if (!SurfHudMatSize(id, &tw, &th) || tw < 1 || th < 1)
			continue;

		if (TeamHudLooksLikeSheet(tw, th)) {
			if (haveSp && TeamHudBlitSpriteFill(x, y, w, h, sp, id))
				return;
			continue;
		}

		const float s1 = TeamHudSafeUvWidth(kind, tw, th);
		if (TeamHudBlitIconFill(x, y, w, h, id, 0.f, 0.f, s1, 1.f))
			return;
	}

	if (haveSp && TeamHudBlitSpriteVanilla(x, y, w, h, sp))
		return;
	if (kind == TW_Melee) return;

	TeamHudDrawIconFallback(x, y, w, h, kind);
}

void TeamHudDrawIcon(int x, int y, int w, int h, int kind, const char* meleeStem) {
	TeamHudDrawIconEx(x, y, w, h, kind, meleeStem, false, false);
}
