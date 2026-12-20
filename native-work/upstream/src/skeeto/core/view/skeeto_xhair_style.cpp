#include "view/skeeto_xhair_style.h"
#include "view/skeeto_xhair_palette.h"
#include "bus/skeeto_host.h"
#include "settings/skeeto_settings_registry.h"
#include "shared/skeeto_tex_xhair.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <gdiplus.h>

extern HWND g_gameHwnd;

bool g_optGunDebugSpread = false; // z_gun_debug_spread targets local player index

XhairSettings g_xhairSettings;
static int g_xhairDrawH = 0;

static constexpr UiTextList<kXhairStyleCount> kXhairStyleNames = {{
		{UiId::Text_c1adb402, L"十字"},
		{UiId::Text_fabef1d2, L"十字+点"},
		{UiId::Text_3b27f5aa, L"点"},
		{UiId::Text_3c9a35e5, L"圆环"},
		{UiId::Text_02ead771, L"圆环+点"},
		{UiId::Text_021696c7, L"圆环+十字"},
		{UiId::Text_42512f45, L"T字"},
		{UiId::Text_c183ba6c, L"T字+点"},
		{UiId::Text_4073da1a, L"方框"},
		{UiId::Text_a85e33af, L"方框+点"},
		{UiId::Text_f284ad89, L"菱形"},
		{UiId::Text_a8540134, L"人字"},
		{UiId::Text_bcf873e9, L"四角"},
		{UiId::Text_f3685d71, L"双环"},
		{UiId::Text_ff08f7db, L"横线"},
		{UiId::Text_8197cb27, L"三角"},
		{UiId::XhairStyleX, L"X字形"},
		{UiId::XhairStyleXDot, L"X字形+点"},
		{UiId::XhairStyleXRing, L"X字形+圆环"},
		{UiId::XhairStyleXRingDot, L"X字形+圆环+点"}
	}};
// color, size%, length, gap, thick, center-dot, outline, alpha
static const XhairTune kXhairFactory[kXhairStyleCount] = {
	{ 2, 100, 8, 4, 2, 0, 1, 100 }, // 十字
	{ 2, 100, 8, 4, 2, 3, 1, 100 }, // 十字+点
	{ 2, 100, 8, 0, 2, 4, 1, 100 }, // 点
	{ 2, 100, 7, 0, 2, 0, 1, 100 }, // 圆环
	{ 2, 100, 7, 0, 2, 3, 1, 100 }, // 圆环+点
	{ 2, 100, 7, 3, 2, 0, 1, 100 }, // 圆环+十字
	{ 2, 100, 8, 4, 2, 0, 1, 100 }, // T字
	{ 2, 100, 8, 4, 2, 3, 1, 100 }, // T字+点
	{ 2, 100, 6, 2, 2, 0, 1, 100 }, // 方框
	{ 2, 100, 6, 2, 2, 3, 1, 100 }, // 方框+点
	{ 2, 100, 7, 0, 2, 0, 1, 100 }, // 菱形
	{ 2, 100, 8, 2, 2, 0, 1, 100 }, // 人字
	{ 2, 100, 5, 6, 2, 0, 1, 100 }, // 四角
	{ 2, 100, 8, 3, 2, 0, 1, 100 }, // 双环
	{ 2, 100, 10, 4, 2, 0, 1, 100 }, // 横线
	{ 2, 100, 8, 0, 2, 0, 1, 100 }, // 三角
	{ 2, 100, 8, 4, 2, 0, 1, 100 }, // X字形
	{ 2, 100, 8, 4, 2, 3, 1, 100 }, // X字形+点
	{ 2, 100, 8, 3, 2, 0, 1, 100 }, // X字形+圆环
	{ 2, 100, 8, 3, 2, 3, 1, 100 }, // X字形+圆环+点
};
static XhairTune g_xhairTune[kXhairStyleCount]{};
static TexXhairTune g_texXhairTune[kTexXhairMax]{};
static int g_texXhairTuneCount = 0;

bool TexXhairIsVanillaTest(const char* mat) {
	return mat && _stricmp(mat, "vgui/gfx/vgui/crosshair") == 0;
}
static int TexXhairTuneFind(const char* mat) {
	if (!mat || !mat[0]) return -1;
	for (int i = 0; i < g_texXhairTuneCount; ++i) {
		if (_stricmp(g_texXhairTune[i].mat, mat) == 0)
			return i;
	}
	return -1;
}
void TexXhairRememberCurrent() {
	if (!g_xhairSettings.textureMaterial[0] || TexXhairIsVanillaTest(g_xhairSettings.textureMaterial)) return;
	int i = TexXhairTuneFind(g_xhairSettings.textureMaterial);
	if (i < 0) {
		if (g_texXhairTuneCount >= kTexXhairMax) return;
		i = g_texXhairTuneCount++;
		strncpy(g_texXhairTune[i].mat, g_xhairSettings.textureMaterial, 79);
		g_texXhairTune[i].mat[79] = 0;
	}
	g_texXhairTune[i].size = g_xhairSettings.textureSize;
	g_texXhairTune[i].full = g_xhairSettings.textureFullscreen ? 1 : 0;
}
void TexXhairApplyCurrent() {
	const int i = TexXhairTuneFind(g_xhairSettings.textureMaterial);
	if (i < 0) return;
	g_xhairSettings.textureSize = g_texXhairTune[i].size;
	g_xhairSettings.textureFullscreen = g_texXhairTune[i].full != 0;
}
void TexXhairApplyCurrentOrDefault() {
	if (TexXhairTuneFind(g_xhairSettings.textureMaterial) >= 0) {
		TexXhairApplyCurrent();
		return;
	}
	g_xhairSettings.textureSize = 80;
	g_xhairSettings.textureFullscreen = false;
}

const wchar_t* XhairRingModeName() {
	if (g_xhairSettings.ringMode == 0) return UiText(UiId::Text_76bd9035, L"瞄准误差+散布（偏大）");
	return UiText(UiId::Text_109694c3, L"严格贴合散布");
}

int XhairRingAlphaEngine() {
	int p = g_xhairSettings.ringAlpha;
	if (p < 10) p = 10;
	if (p > 100) p = 100;
	return (p * 255 + 50) / 100;
}
// Third-person aim marker: its own style, colour and size, deliberately independent of the dynamic
// crosshair (it used to reuse the ring's colour and to require the ring switch to be on). Styles and
// their proportions follow the static crosshair's vocabulary, and none of them is a circle.
static constexpr UiTextList<kXhairTpStyleCount> kXhairTpStyleNames = {{
	{UiId::Text_c1adb402, L"十字"},
	{UiId::Text_fabef1d2, L"十字+点"},
	{UiId::Text_3b27f5aa, L"点"},
	{UiId::Text_bcf873e9, L"四角"}
}};
// length, gap, thick, centre dot — same units and the same factory values as the static crosshair,
// where "dot" is the side length of a small centred square (not a radius).
static constexpr XhairTpTune kXhairTpFactory[kXhairTpStyleCount] = {
	{ 8, 4, 2, 0 }, // 十字
	{ 8, 4, 2, 3 }, // 十字+点
	{ 0, 0, 2, 4 }, // 点
	{ 5, 6, 2, 0 }, // 四角
};
const wchar_t* XhairTpStyleName() {
	const int i = (g_xhairSettings.thirdPersonStyle >= 0 && g_xhairSettings.thirdPersonStyle < kXhairTpStyleCount) ? g_xhairSettings.thirdPersonStyle : 0;
	return kXhairTpStyleNames[i];
}
const XhairTpTune& XhairTpT() {
	const int i = (g_xhairSettings.thirdPersonStyle >= 0 && g_xhairSettings.thirdPersonStyle < kXhairTpStyleCount) ? g_xhairSettings.thirdPersonStyle : 0;
	return kXhairTpFactory[i];
}
XhairTune& XhairT() {
	if (g_xhairSettings.style < 0) g_xhairSettings.style = 0;
	if (g_xhairSettings.style >= kXhairStyleCount) g_xhairSettings.style = kXhairStyleCount - 1;
	return g_xhairTune[g_xhairSettings.style];
}

static void XhairLoadFactoryAll() {
	for (int i = 0; i < kXhairStyleCount; ++i)
		g_xhairTune[i] = kXhairFactory[i];
}

void XhairResetCurrentStyle() {
	if (g_xhairSettings.style < 0 || g_xhairSettings.style >= kXhairStyleCount) g_xhairSettings.style = 0;
	g_xhairTune[g_xhairSettings.style] = kXhairFactory[g_xhairSettings.style];
}

static void ClampXhairTune(XhairTune& t) {
	if (t.color < 0) t.color = 0;
	if (t.color >= kXhairColorCount) t.color = kXhairColorCount - 1;
	if (t.size < 50) t.size = 50;
	if (t.size > 200) t.size = 200;
	if (t.length < 2) t.length = 2;
	if (t.length > 24) t.length = 24;
	if (t.gap < 0) t.gap = 0;
	if (t.gap > 16) t.gap = 16;
	if (t.thick < 1) t.thick = 1;
	if (t.thick > 8) t.thick = 8;
	if (t.dot < 0) t.dot = 0;
	if (t.dot > 12) t.dot = 12;
	if (t.outline < 0) t.outline = 0;
	if (t.outline > 4) t.outline = 4;
	if (t.alpha < 10) t.alpha = 10;
	if (t.alpha > 100) t.alpha = 100;
}

void ClampXhair() {
	if (g_xhairSettings.style < 0) g_xhairSettings.style = 0;
	if (g_xhairSettings.style >= kXhairStyleCount) g_xhairSettings.style = kXhairStyleCount - 1;
	if (g_xhairSettings.ringColor < 0) g_xhairSettings.ringColor = 0;
	if (g_xhairSettings.ringColor >= kXhairColorCount) g_xhairSettings.ringColor = kXhairColorCount - 1;
	if (g_xhairSettings.ringMode != 0 && g_xhairSettings.ringMode != 2)
		g_xhairSettings.ringMode = 2;
	if (g_xhairSettings.ringAlpha < 10) g_xhairSettings.ringAlpha = 10;
	if (g_xhairSettings.ringAlpha > 100) g_xhairSettings.ringAlpha = 100;
	if (g_xhairSettings.textureSize < kTexXhairSizeMin) g_xhairSettings.textureSize = kTexXhairSizeMin;
	if (g_xhairSettings.textureSize > kTexXhairSizeMax) g_xhairSettings.textureSize = kTexXhairSizeMax;
	if (g_xhairSettings.thirdPersonStyle < 0) g_xhairSettings.thirdPersonStyle = 0;
	if (g_xhairSettings.thirdPersonStyle >= kXhairTpStyleCount) g_xhairSettings.thirdPersonStyle = kXhairTpStyleCount - 1;
	if (g_xhairSettings.thirdPersonColor < 0) g_xhairSettings.thirdPersonColor = 0;
	if (g_xhairSettings.thirdPersonColor >= kXhairColorCount) g_xhairSettings.thirdPersonColor = kXhairColorCount - 1;
	if (g_xhairSettings.thirdPersonSize < 60) g_xhairSettings.thirdPersonSize = 60;
	if (g_xhairSettings.thirdPersonSize > 320) g_xhairSettings.thirdPersonSize = 320;
	for (int i = 0; i < g_texXhairTuneCount; ++i) {
		if (g_texXhairTune[i].size < kTexXhairSizeMin) g_texXhairTune[i].size = kTexXhairSizeMin;
		if (g_texXhairTune[i].size > kTexXhairSizeMax) g_texXhairTune[i].size = kTexXhairSizeMax;
	}
	for (int i = 0; i < kXhairStyleCount; ++i)
		ClampXhairTune(g_xhairTune[i]);
}

static bool LoadXhairPerTune(const char* line, XhairTune* out, int* outIdx) {
	int idx = -1;
	XhairTune pt{};
	if (sscanf(line, "xhair_p%d=%d,%d,%d,%d,%d,%d,%d,%d",
		&idx, &pt.color, &pt.size, &pt.length, &pt.gap,
		&pt.thick, &pt.dot, &pt.outline, &pt.alpha) == 9
		&& idx >= 0 && idx < kXhairStyleCount) {
		if (out) *out = pt;
		if (outIdx) *outIdx = idx;
		return true;
	}
	return false;
}

static void LoadSettingsXhairLine(const char* line, int v, XhairLoadContext& ctx) {
	if (sscanf(line, "xhair_color=%d", &v) == 1) { ctx.xhairOldShare.color = v; ctx.hadXhairOldShare = true; return; }
	if (sscanf(line, "xhair_size=%d", &v) == 1) { ctx.xhairOldShare.size = v; ctx.hadXhairOldShare = true; return; }
	if (sscanf(line, "xhair_length=%d", &v) == 1) { ctx.xhairOldShare.length = v; ctx.hadXhairOldShare = true; return; }
	if (sscanf(line, "xhair_gap=%d", &v) == 1) { ctx.xhairOldShare.gap = v; ctx.hadXhairOldShare = true; return; }
	if (sscanf(line, "xhair_thick=%d", &v) == 1) { ctx.xhairOldShare.thick = v; ctx.hadXhairOldShare = true; return; }
	if (sscanf(line, "xhair_dot=%d", &v) == 1) { ctx.xhairOldShare.dot = v; ctx.hadXhairOldShare = true; return; }
	if (sscanf(line, "xhair_outline=%d", &v) == 1) { ctx.xhairOldShare.outline = v; ctx.hadXhairOldShare = true; return; }
	if (sscanf(line, "xhair_alpha=%d", &v) == 1) { ctx.xhairOldShare.alpha = v; ctx.hadXhairOldShare = true; return; }
	if (strncmp(line, "xhair_p", 7) == 0) {
		XhairTune pt{};
		int idx = -1;
		if (LoadXhairPerTune(line, &pt, &idx) && idx >= 0 && idx < kXhairStyleCount) {
			g_xhairTune[idx] = pt;
			ctx.hadXhairPer = true;
		}
	}
}

static void LoadSettingsTexTuneLine(const char* line) {
	int v = 0, tSize = 0, tFull = 0;
	char tMat[80]{};
	if (sscanf(line, "xhair_tex_t%d=%79[^,],%d,%d", &v, tMat, &tSize, &tFull) == 4) {
		if (tMat[0] && !TexXhairIsVanillaTest(tMat) && g_texXhairTuneCount < kTexXhairMax
			&& TexXhairTuneFind(tMat) < 0) {
			TexXhairTune& t = g_texXhairTune[g_texXhairTuneCount++];
			strncpy(t.mat, tMat, 79);
			t.mat[79] = 0;
			t.size = tSize;
			t.full = tFull ? 1 : 0;
		}
	}
}

bool XhairLoadSetting(const char* line, XhairLoadContext& ctx) {
	int v = 0;
	if (sscanf(line, "xhair=%d", &v) == 1) { g_xhairSettings.enabled = v != 0; return true; }
	if (sscanf(line, "xhair_hide_all=%d", &v) == 1) { g_xhairSettings.hideAll = v != 0; return true; }
	if (sscanf(line, "xhair_hide_on_reach=%d", &v) == 1) { g_xhairSettings.hideOnReach = v != 0; return true; }
	if (sscanf(line, "xhair_ring=%d", &v) == 1) { g_xhairSettings.ringEnabled = v != 0; return true; }
	if (sscanf(line, "xhair_ring_color=%d", &v) == 1) { g_xhairSettings.ringColor = v; return true; }
	if (sscanf(line, "xhair_ring_mode=%d", &v) == 1) { g_xhairSettings.ringMode = v; return true; }
	if (sscanf(line, "xhair_ring_alpha=%d", &v) == 1) { g_xhairSettings.ringAlpha = v; return true; }
	if (sscanf(line, "xhair_thirdperson_fix=%d", &v) == 1) { g_xhairSettings.thirdPersonEnabled = v != 0; return true; }
	if (sscanf(line, "xhair_tp_style=%d", &v) == 1) { g_xhairSettings.thirdPersonStyle = v; return true; }
	if (sscanf(line, "xhair_tp_color=%d", &v) == 1) { g_xhairSettings.thirdPersonColor = v; return true; }
	if (sscanf(line, "xhair_tp_size=%d", &v) == 1) { g_xhairSettings.thirdPersonSize = v; return true; }
	if (sscanf(line, "xhair_gun_debug_spread=%d", &v) == 1) { g_optGunDebugSpread = v != 0; return true; }
	if (sscanf(line, "xhair_style=%d", &v) == 1) { g_xhairSettings.style = v; return true; }
	if (sscanf(line, "xhair_tex=%d", &v) == 1) { g_xhairSettings.textureEnabled = v != 0; return true; }
	if (sscanf(line, "xhair_tex_full=%d", &v) == 1) { g_xhairSettings.textureFullscreen = v != 0; return true; }
	if (sscanf(line, "xhair_tex_size=%d", &v) == 1) { g_xhairSettings.textureSize = v; return true; }
	if (sscanf(line, "xhair_tex_mat=%79s", g_xhairSettings.textureMaterial) == 1) return true;
	if (strncmp(line, "xhair_tex_t", 11) == 0) { LoadSettingsTexTuneLine(line); return true; }
	if (strncmp(line, "xhair_", 6) == 0) { LoadSettingsXhairLine(line, v, ctx); return true; }
	return false;
}

XhairLoadContext::XhairLoadContext() : xhairOldShare(kXhairFactory[1]) {}

void XhairResetSettingsDefaults() {
	g_xhairSettings.enabled = false;
	g_xhairSettings.ringEnabled = false;
	g_xhairSettings.hideAll = false;
	g_xhairSettings.hideOnReach = false;
	g_xhairSettings.thirdPersonEnabled = false;
	g_xhairSettings.thirdPersonStyle = 0;
	g_xhairSettings.thirdPersonColor = 2;
	g_xhairSettings.thirdPersonSize = 100;
	g_optGunDebugSpread = false;
	g_xhairSettings.textureEnabled = false;
	g_xhairSettings.textureFullscreen = false;
	g_xhairSettings.textureSize = 80;
	g_xhairSettings.textureMaterial[0] = 0;
	g_texXhairTuneCount = 0;
	memset(g_texXhairTune, 0, sizeof(g_texXhairTune));
	g_xhairSettings.ringColor = 1;
	g_xhairSettings.ringMode = 2;
	g_xhairSettings.ringAlpha = 70;
	g_xhairSettings.style = 1;
	XhairLoadFactoryAll();
}

void XhairFinishLoading(const XhairLoadContext& ctx) {
	if (!ctx.hadXhairPer && ctx.hadXhairOldShare) {
		for (int i = 0; i < kXhairStyleCount; ++i) {
			g_xhairTune[i] = ctx.xhairOldShare;
			g_xhairTune[i].dot = kXhairFactory[i].dot;
		}
	}
	if (TexXhairIsVanillaTest(g_xhairSettings.textureMaterial)) {
		g_xhairSettings.textureMaterial[0] = 0;
		g_xhairSettings.textureSize = 80;
		g_xhairSettings.textureFullscreen = false;
	} else {
		TexXhairApplyCurrent();
	}
}

void XhairSavePrimarySettings(FILE* f) {
	fprintf(f,
		"xhair=%d\n"
		"xhair_ring=%d\n"
		"xhair_ring_color=%d\n"
		"xhair_ring_mode=%d\n"
		"xhair_ring_alpha=%d\n"
		"xhair_thirdperson_fix=%d\n"
		"xhair_tp_style=%d\n"
		"xhair_tp_color=%d\n"
		"xhair_tp_size=%d\n"
		"xhair_style=%d\n"
		"xhair_tex=%d\n"
		"xhair_tex_full=%d\n"
		"xhair_tex_size=%d\n"
		"xhair_tex_mat=%s\n",
		g_xhairSettings.enabled ? 1 : 0,
		g_xhairSettings.ringEnabled ? 1 : 0,
		g_xhairSettings.ringColor,
		g_xhairSettings.ringMode,
		g_xhairSettings.ringAlpha,
		g_xhairSettings.thirdPersonEnabled ? 1 : 0,
		g_xhairSettings.thirdPersonStyle,
		g_xhairSettings.thirdPersonColor,
		g_xhairSettings.thirdPersonSize,
		g_xhairSettings.style,
		g_xhairSettings.textureEnabled ? 1 : 0,
		g_xhairSettings.textureFullscreen ? 1 : 0,
		g_xhairSettings.textureSize,
		g_xhairSettings.textureMaterial[0] ? g_xhairSettings.textureMaterial : "");
}

void XhairSaveDebugSpreadSetting(FILE* f) {
	fprintf(f, "xhair_gun_debug_spread=%d\n", g_optGunDebugSpread ? 1 : 0);
}

void XhairSaveVisibilitySettings(FILE* f) {
	fprintf(f,
		"xhair_hide_all=%d\n"
		"xhair_hide_on_reach=%d\n",
		g_xhairSettings.hideAll ? 1 : 0,
		g_xhairSettings.hideOnReach ? 1 : 0);
}

void XhairSaveStyleSettings(FILE* f) {
	for (int i = 0; i < kXhairStyleCount; ++i) {
		const XhairTune& t = g_xhairTune[i];
		fprintf(f, "xhair_p%d=%d,%d,%d,%d,%d,%d,%d,%d\n",
			i, t.color, t.size, t.length, t.gap, t.thick, t.dot, t.outline, t.alpha);
	}
	for (int i = 0; i < g_texXhairTuneCount; ++i) {
		const TexXhairTune& t = g_texXhairTune[i];
		if (!t.mat[0] || TexXhairIsVanillaTest(t.mat)) continue;
		fprintf(f, "xhair_tex_t%d=%s,%d,%d\n", i, t.mat, t.size, t.full ? 1 : 0);
	}
}

const wchar_t* XhairStyleName() { return kXhairStyleNames[g_xhairSettings.style]; }

void XhairSetDrawHeight(int height) { g_xhairDrawH = height; }
int XhairDrawHeight() { return g_xhairDrawH; }

static float XhairHudMul() {
	int ch = g_xhairDrawH;
	if (ch < 80) {
		RECT crc{};
		ch = 1080;
		if (g_gameHwnd && GetClientRect(g_gameHwnd, &crc)) {
			const int h = crc.bottom - crc.top;
			if (h >= 80) ch = h;
		}
	}
	return ((float)ch / 1080.f) * ((float)XhairT().size / 100.f);
}

float XhairScaleF(int logical, float minv) {
	float x = (float)logical * XhairHudMul();
	if (x < minv) x = minv;
	return x;
}

int XhairWantWin() {
	const XhairTune& t = XhairT();
	const float length = XhairScaleF(t.length, 1.f);
	const float gap = (t.gap <= 0) ? 0.f : XhairScaleF(t.gap, 0.f);
	const float thick = XhairScaleF(t.thick, 1.f);
	const float outline = (t.outline <= 0) ? 0.f : XhairScaleF(t.outline, 1.f);
	const float dot = (t.dot <= 0) ? 0.f : XhairScaleF(t.dot, 1.f);
	// Circle/diamond radius is length+gap+thick; keep padding for AA + outline.
	float reach = length + gap + thick * 2.f + outline * 2.f + dot + 16.f;
	if (reach < 28.f) reach = 28.f;
	int win = (int)ceilf(reach * 2.f + 8.f);
	if (win > 512) win = 512;
	if (win < 32) win = 32;
	return win;
}

static Gdiplus::Color XhairArgb(COLORREF c, BYTE a) {
	return Gdiplus::Color(a, GetRValue(c), GetGValue(c), GetBValue(c));
}

static void XhairStrokeLine(Gdiplus::Graphics& g, float x1, float y1, float x2, float y2,
	float thick, const Gdiplus::Color& col) {
	if (thick <= 0.f) return;
	Gdiplus::Pen pen(col, thick);
	pen.SetLineCap(Gdiplus::LineCapFlat, Gdiplus::LineCapFlat, Gdiplus::DashCapFlat);
	pen.SetLineJoin(Gdiplus::LineJoinRound);
	g.DrawLine(&pen, x1, y1, x2, y2);
}

static void XhairArmAA(Gdiplus::Graphics& g, float cx, float cy, float dirX, float dirY,
	float length, float thick, float gap, const Gdiplus::Color& col, float outline,
	const Gdiplus::Color& oc) {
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
		XhairStrokeLine(g, x1, y1, x2, y2, thick + outline * 2.f, oc);
	XhairStrokeLine(g, x1, y1, x2, y2, thick, col);
}

static void XhairDotAA(Gdiplus::Graphics& g, float cx, float cy, float sz,
	const Gdiplus::Color& col, float outline, const Gdiplus::Color& oc) {
	if (sz <= 0.f) return;
	const float x = cx - sz * 0.5f;
	const float y = cy - sz * 0.5f;
	if (outline > 0.f) {
		Gdiplus::SolidBrush ob(oc);
		g.FillEllipse(&ob, x - outline, y - outline, sz + outline * 2.f, sz + outline * 2.f);
	}
	Gdiplus::SolidBrush br(col);
	g.FillEllipse(&br, x, y, sz, sz);
}

static void XhairCircleAA(Gdiplus::Graphics& g, float cx, float cy, float radius, float thick,
	const Gdiplus::Color& col, float outline, const Gdiplus::Color& oc) {
	if (radius <= 0.f || thick <= 0.f) return;
	const float x = cx - radius;
	const float y = cy - radius;
	const float d = radius * 2.f;
	if (outline > 0.f) {
		Gdiplus::Pen op(oc, thick + outline * 2.f);
		g.DrawEllipse(&op, x, y, d, d);
	}
	Gdiplus::Pen pen(col, thick);
	g.DrawEllipse(&pen, x, y, d, d);
}

static void XhairRectAA(Gdiplus::Graphics& g, float l, float t, float w, float h, float thick,
	const Gdiplus::Color& col, float outline, const Gdiplus::Color& oc) {
	if (thick <= 0.f) return;
	if (outline > 0.f) {
		Gdiplus::Pen op(oc, thick + outline * 2.f);
		g.DrawRectangle(&op, l, t, w, h);
	}
	Gdiplus::Pen pen(col, thick);
	g.DrawRectangle(&pen, l, t, w, h);
}

void XhairDrawAll(Gdiplus::Graphics& g, float cx, float cy) {
	const XhairTune& t = XhairT();
	int a = (t.alpha * 255) / 100;
	if (a < 16) a = 16;
	if (a > 255) a = 255;
	const COLORREF cr = kXhairColorRgb[(t.color >= 0 && t.color < kXhairColorCount) ? t.color : 2];
	const Gdiplus::Color col = XhairArgb(cr, (BYTE)a);
	const Gdiplus::Color oc = XhairArgb(RGB(0, 0, 0), (BYTE)a);
	const float length = XhairScaleF(t.length, 1.f);
	const float gap = (t.gap <= 0) ? 0.f : XhairScaleF(t.gap, 0.f);
	const float thick = XhairScaleF(t.thick, 1.f);
	const float outline = (t.outline <= 0) ? 0.f : XhairScaleF(t.outline, 1.f);
	float dot = (t.dot <= 0) ? 0.f : XhairScaleF(t.dot, 1.f);
	const int style = g_xhairSettings.style;

	auto cross = [&]() {
		XhairArmAA(g, cx, cy, 1.f, 0.f, length, thick, gap, col, outline, oc);
		XhairArmAA(g, cx, cy, -1.f, 0.f, length, thick, gap, col, outline, oc);
		XhairArmAA(g, cx, cy, 0.f, 1.f, length, thick, gap, col, outline, oc);
		XhairArmAA(g, cx, cy, 0.f, -1.f, length, thick, gap, col, outline, oc);
	};
	auto tee = [&]() {
		XhairArmAA(g, cx, cy, 1.f, 0.f, length, thick, gap, col, outline, oc);
		XhairArmAA(g, cx, cy, -1.f, 0.f, length, thick, gap, col, outline, oc);
		XhairArmAA(g, cx, cy, 0.f, 1.f, length, thick, gap, col, outline, oc);
	};
	auto xCross = [&]() {
		const float diag = 0.70710678f;
		auto arm = [&](float dx, float dy) {
			const float x1 = cx + dx * gap * diag;
			const float y1 = cy + dy * gap * diag;
			const float x2 = cx + dx * (gap + length) * diag;
			const float y2 = cy + dy * (gap + length) * diag;
			if (outline > 0.f)
				XhairStrokeLine(g, x1, y1, x2, y2, thick + outline * 2.f, oc);
			XhairStrokeLine(g, x1, y1, x2, y2, thick, col);
		};
		arm(-1.f, -1.f);
		arm(1.f, -1.f);
		arm(-1.f, 1.f);
		arm(1.f, 1.f);
	};
	auto maybeDot = [&]() {
		if (dot > 0.f)
			XhairDotAA(g, cx, cy, dot, col, outline, oc);
	};

	switch (style) {
	case 0: // 十字
		cross();
		maybeDot();
		break;
	case 1: // 十字+点
		cross();
		maybeDot();
		break;
	case 2: // 点
		if (dot <= 0.f) dot = XhairScaleF(4, 1.f);
		XhairDotAA(g, cx, cy, dot, col, outline, oc);
		break;
	case 3: // 圆环
		XhairCircleAA(g, cx, cy, length + gap, thick, col, outline, oc);
		maybeDot();
		break;
	case 4: // 圆环+点
		XhairCircleAA(g, cx, cy, length + gap, thick, col, outline, oc);
		maybeDot();
		break;
	case 5: // 圆环+十字
		XhairCircleAA(g, cx, cy, length + gap + thick, thick, col, outline, oc);
		cross();
		maybeDot();
		break;
	case 6: // T字
		tee();
		maybeDot();
		break;
	case 7: // T字+点
		tee();
		maybeDot();
		break;
	case 8: { // 方框
		const float r = length + gap;
		XhairRectAA(g, cx - r, cy - r, r * 2.f, r * 2.f, thick, col, outline, oc);
		maybeDot();
		break;
	}
	case 9: { // 方框+点
		const float r = length + gap;
		XhairRectAA(g, cx - r, cy - r, r * 2.f, r * 2.f, thick, col, outline, oc);
		maybeDot();
		break;
	}
	case 10: { // 菱形
		const float r = length + gap;
		if (outline > 0.f) {
			XhairStrokeLine(g, cx, cy - r, cx + r, cy, thick + outline * 2.f, oc);
			XhairStrokeLine(g, cx + r, cy, cx, cy + r, thick + outline * 2.f, oc);
			XhairStrokeLine(g, cx, cy + r, cx - r, cy, thick + outline * 2.f, oc);
			XhairStrokeLine(g, cx - r, cy, cx, cy - r, thick + outline * 2.f, oc);
		}
		XhairStrokeLine(g, cx, cy - r, cx + r, cy, thick, col);
		XhairStrokeLine(g, cx + r, cy, cx, cy + r, thick, col);
		XhairStrokeLine(g, cx, cy + r, cx - r, cy, thick, col);
		XhairStrokeLine(g, cx - r, cy, cx, cy - r, thick, col);
		maybeDot();
		break;
	}
	case 11: { // 人字
		const float r = length + gap;
		if (outline > 0.f) {
			XhairStrokeLine(g, cx, cy - r, cx - r, cy + r * 0.5f, thick + outline * 2.f, oc);
			XhairStrokeLine(g, cx, cy - r, cx + r, cy + r * 0.5f, thick + outline * 2.f, oc);
		}
		XhairStrokeLine(g, cx, cy - r, cx - r, cy + r * 0.5f, thick, col);
		XhairStrokeLine(g, cx, cy - r, cx + r, cy + r * 0.5f, thick, col);
		maybeDot();
		break;
	}
	case 12: { // 四角
		const float inn = gap;
		const float arm = length;
		auto corner = [&](float ix, float iy, float hx, float vy) {
			XhairArmAA(g, ix, iy, hx, 0.f, arm, thick, 0.f, col, outline, oc);
			XhairArmAA(g, ix, iy, 0.f, vy, arm, thick, 0.f, col, outline, oc);
		};
		corner(cx - inn, cy - inn, -1.f, -1.f);
		corner(cx + inn, cy - inn, 1.f, -1.f);
		corner(cx - inn, cy + inn, -1.f, 1.f);
		corner(cx + inn, cy + inn, 1.f, 1.f);
		maybeDot();
		break;
	}
	case 13: { // 双环
		const float outer = length + gap;
		float inner = outer - thick * 3.f - 2.f;
		if (inner < thick + 1.f) inner = outer * 0.55f;
		XhairCircleAA(g, cx, cy, outer, thick, col, outline, oc);
		XhairCircleAA(g, cx, cy, inner, thick, col, outline, oc);
		maybeDot();
		break;
	}
	case 14: // 横线
		XhairArmAA(g, cx, cy, 1.f, 0.f, length, thick, gap, col, outline, oc);
		XhairArmAA(g, cx, cy, -1.f, 0.f, length, thick, gap, col, outline, oc);
		maybeDot();
		break;
	case 15: { // 三角
		const float r = length + gap;
		const float x1 = cx, y1 = cy - r;
		const float x2 = cx - r * 0.86f, y2 = cy + r * 0.5f;
		const float x3 = cx + r * 0.86f, y3 = cy + r * 0.5f;
		if (outline > 0.f) {
			const float ot = thick + outline * 2.f;
			XhairStrokeLine(g, x1, y1, x2, y2, ot, oc);
			XhairStrokeLine(g, x2, y2, x3, y3, ot, oc);
			XhairStrokeLine(g, x3, y3, x1, y1, ot, oc);
		}
		XhairStrokeLine(g, x1, y1, x2, y2, thick, col);
		XhairStrokeLine(g, x2, y2, x3, y3, thick, col);
		XhairStrokeLine(g, x3, y3, x1, y1, thick, col);
		maybeDot();
		break;
	}
	case 16: // X字形
		xCross();
		maybeDot();
		break;
	case 17: // X字形+点
		xCross();
		maybeDot();
		break;
	case 18: // X字形+圆环
		xCross();
		XhairCircleAA(g, cx, cy, length + gap, thick, col, outline, oc);
		maybeDot();
		break;
	case 19: // X字形+圆环+点
		xCross();
		XhairCircleAA(g, cx, cy, length + gap, thick, col, outline, oc);
		maybeDot();
		break;
	default:
		cross();
		maybeDot();
		break;
	}
}

int XhairStyleSig() {
	const XhairTune& t = XhairT();
	int s = g_xhairSettings.style + 1;
	s = s * 131 + t.color;
	s = s * 131 + t.size;
	s = s * 131 + t.length;
	s = s * 131 + t.gap;
	s = s * 131 + t.thick;
	s = s * 131 + t.dot;
	s = s * 131 + t.outline;
	s = s * 131 + t.alpha;
	return s;
}

static XhairLoadContext g_xhairSettingsLoadCtx;

void XhairSettingsLoadBegin() {
	g_xhairSettingsLoadCtx = XhairLoadContext();
}

void XhairSettingsLoadEnd() {
	XhairFinishLoading(g_xhairSettingsLoadCtx);
}

static void XhairSettingsSave(FILE* f) {
	XhairSavePrimarySettings(f);
	XhairSaveDebugSpreadSetting(f);
	XhairSaveVisibilitySettings(f);
	XhairSaveStyleSettings(f);
}

static void XhairSettingsLoad(const char* key, const char* value) {
	if (!key || !key[0] || !value) return;
	if (strncmp(key, "xhair", 5) != 0) return;
	char line[512];
	const int n = snprintf(line, sizeof(line), "%s=%s", key, value);
	if (n <= 0 || n >= (int)sizeof(line)) return;
	XhairLoadSetting(line, g_xhairSettingsLoadCtx);
}

struct XhairSettingsReg {
	XhairSettingsReg() {
		SkeetoSettingsRegister({ "xhair", &XhairSettingsSave, &XhairSettingsLoad });
	}
};
static XhairSettingsReg g_xhairSettingsReg;
