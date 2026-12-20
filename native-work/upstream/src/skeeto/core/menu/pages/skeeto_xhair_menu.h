#pragma once
#include "clientux/scan/skeeto_clientux_scan.h"
#include "menu/shell/skeeto_menu_page.h"
#include "clientux/system/skeeto_no_corpse.h"
#include "bus/skeeto_proxy_bridge.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "shared/skeeto_tex_xhair.h"
#include "shared/skeeto_ui_text.h"
#include "skeeto_version.generated.h"
#include "view/skeeto_xhair_palette.h"
#include "view/skeeto_xhair_style.h"
#if !defined(SKEETO_CLIENT_RUNTIME_MENU_IDS)
#include "menu/shell/skeeto_menu_pages.h"
#endif
#include <Windows.h>

enum class CrosshairHubMenuAction : unsigned char {
	ToggleHideAll, OpenStatic, OpenRing, OpenTexture, OpenThirdPerson, ToggleHideOnReach,
};
struct CrosshairHubMenuItem { CrosshairHubMenuAction action; };
static constexpr CrosshairHubMenuItem kCrosshairHubMenuItems[] = {
	{CrosshairHubMenuAction::ToggleHideAll}, {CrosshairHubMenuAction::OpenStatic},
	{CrosshairHubMenuAction::OpenRing}, {CrosshairHubMenuAction::OpenTexture},
	{CrosshairHubMenuAction::OpenThirdPerson}, {CrosshairHubMenuAction::ToggleHideOnReach},
};
static_assert(_countof(kCrosshairHubMenuItems) == 6 && _countof(kCrosshairHubMenuItems) <= kMenuItemsPerPage,
	"crosshair hub settings must stay within one numbered page");
enum class StaticCrosshairMenuAction : unsigned char {
	Toggle, CycleStyle, CycleColor, CycleSize, CycleLength, CycleGap, CycleThick, CycleDot, CycleOutline,
	ResetStyle, AdjustAlpha,
};
struct StaticCrosshairMenuItem { StaticCrosshairMenuAction action; };
static constexpr StaticCrosshairMenuItem kStaticCrosshairMenuItems[] = {
	{StaticCrosshairMenuAction::Toggle}, {StaticCrosshairMenuAction::CycleStyle},
	{StaticCrosshairMenuAction::CycleColor}, {StaticCrosshairMenuAction::CycleSize},
	{StaticCrosshairMenuAction::CycleLength}, {StaticCrosshairMenuAction::CycleGap},
	{StaticCrosshairMenuAction::CycleThick}, {StaticCrosshairMenuAction::CycleDot},
	{StaticCrosshairMenuAction::CycleOutline},
	{StaticCrosshairMenuAction::AdjustAlpha}, {StaticCrosshairMenuAction::ResetStyle},
};
static_assert(_countof(kStaticCrosshairMenuItems) == 11, "static crosshair is a full page plus opacity and reset");
static_assert(kStaticCrosshairMenuItems[9].action == StaticCrosshairMenuAction::AdjustAlpha
	&& kStaticCrosshairMenuItems[10].action == StaticCrosshairMenuAction::ResetStyle,
	"static crosshair page 2 is opacity then reset");
static constexpr bool StaticCrosshairAdjustable(StaticCrosshairMenuAction action) {
	return action != StaticCrosshairMenuAction::Toggle && action != StaticCrosshairMenuAction::ResetStyle;
}
static const StaticCrosshairMenuItem* StaticCrosshairMenuItemAt(int subpage, int digit) {
	const int index = subpage * kMenuItemsPerPage + digit - 1;
	if (digit < 1 || index < 0 || index >= (int)_countof(kStaticCrosshairMenuItems)) return nullptr;
	return &kStaticCrosshairMenuItems[index];
}
enum class RingCrosshairMenuAction : unsigned char {
	Toggle, CycleColor, CycleMode, CycleAlpha, ToggleGunDebugSpread, OpenCf,
};
struct RingCrosshairMenuItem { RingCrosshairMenuAction action; };
static constexpr RingCrosshairMenuItem kRingCrosshairMenuItems[] = {
	{RingCrosshairMenuAction::Toggle}, {RingCrosshairMenuAction::OpenCf},
	{RingCrosshairMenuAction::CycleColor}, {RingCrosshairMenuAction::CycleMode},
	{RingCrosshairMenuAction::CycleAlpha}, {RingCrosshairMenuAction::ToggleGunDebugSpread},
};
static_assert(_countof(kRingCrosshairMenuItems) == 6 && _countof(kRingCrosshairMenuItems) <= kMenuItemsPerPage,
	"ring crosshair settings must stay within one numbered page");
enum class TextureCrosshairMenuAction : unsigned char { Toggle, CycleMaterial, ToggleFullScreen, CycleSize };
struct TextureCrosshairMenuItem { TextureCrosshairMenuAction action; };
static constexpr TextureCrosshairMenuItem kTextureCrosshairMenuItems[] = {
	{TextureCrosshairMenuAction::Toggle}, {TextureCrosshairMenuAction::CycleMaterial},
	{TextureCrosshairMenuAction::ToggleFullScreen}, {TextureCrosshairMenuAction::CycleSize},
};
static_assert(_countof(kTextureCrosshairMenuItems) == 4 && _countof(kTextureCrosshairMenuItems) <= kMenuItemsPerPage,
	"texture crosshair settings must stay within one numbered page");
enum class XhairTpMenuAction : unsigned char { Toggle, CycleStyle, CycleColor, CycleSize };
struct XhairTpMenuItem { UiId id; const wchar_t* text; XhairTpMenuAction action; };
static constexpr XhairTpMenuItem kXhairTpMenuItems[] = {
	{UiId::TextXhairTpToggle, L"[1] 第三人称准星 %s", XhairTpMenuAction::Toggle},
	{UiId::TextXhairTpStyleSub, L"[2] 样式 【%s】", XhairTpMenuAction::CycleStyle},
	{UiId::TextXhairTpColorSub, L"[3] 颜色 【%s】", XhairTpMenuAction::CycleColor},
	{UiId::TextXhairTpSizeSub, L"[4] 大小 【%d%%】", XhairTpMenuAction::CycleSize},
};
static constexpr int XhairTpMenuCount() { return (int)_countof(kXhairTpMenuItems); }
static_assert(XhairTpMenuCount() == 4 && XhairTpMenuCount() <= kMenuItemsPerPage,
	"third-person crosshair setup must stay one page");
static const XhairTpMenuItem* XhairTpMenuItemAt(int digit) {
	return digit >= 1 && digit <= XhairTpMenuCount() ? &kXhairTpMenuItems[digit - 1] : nullptr;
}

void XhairToggleHideOnReachFromMenu();
bool XhairMenuKey(int digit);
bool XhairMenuAdjust(int dir);

template <class Line, class Rule, class Footer, class OnOff, class Col>
void XhairHubMenuPaint(Line line, Rule rule, Footer footerNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, COLORREF cMuted, OnOff onoff, Col col) {
	if (g_menuPage != kMenuPageCrosshairHub) return;
	wchar_t buf[192]{};
swprintf_s(buf, 192, UiText(UiId::Text_2c98cb14, L"切换准星  v%s"), SKEETO_VERSION_W);
line(10, cTitle, buf);
rule();
int y = 48;
const int lh = MenuDesignLineH();
for (int i = 0; i < SinglePageMenuItemCount(kCrosshairHubMenuItems); ++i) {
	const int digit = i + 1;
	COLORREF rowColor = cText;
	switch (kCrosshairHubMenuItems[i].action) {
	case CrosshairHubMenuAction::ToggleHideAll:
		swprintf_s(buf, 192, UiText(UiId::Text_58228105, L"[1] 关闭所有 Skeeto 准星 %s"), onoff(g_xhairSettings.hideAll));
		rowColor = col(g_xhairSettings.hideAll);
		break;
	case CrosshairHubMenuAction::OpenStatic:
		swprintf_s(buf, 192, UiText(UiId::Text_0d802337, L"[2] 静态准星 【进入设置】 %s"), onoff(g_xhairSettings.enabled));
		break;
	case CrosshairHubMenuAction::OpenRing:
		swprintf_s(buf, 192, UiText(UiId::Text_94fa4530, L"[3] 动态准星 【进入设置】 %s"), onoff(g_xhairSettings.ringEnabled));
		break;
	case CrosshairHubMenuAction::OpenTexture:
		swprintf_s(buf, 192, UiText(UiId::Text_c1cf0221, L"[4] 贴图准星 【进入设置】 %s"), onoff(g_xhairSettings.textureEnabled));
		break;
	case CrosshairHubMenuAction::OpenThirdPerson:
		swprintf_s(buf, 192, UiText(UiId::TextXhairTpRow, L"[5] 第三人称准星 【进入设置】 %s"), onoff(g_xhairSettings.thirdPersonEnabled));
		break;
	case CrosshairHubMenuAction::ToggleHideOnReach:
		swprintf_s(buf, 192, UiText(UiId::XhairHideOnReach, L"[6] 伸手动画时隐藏 Skeeto 准星 %s"), onoff(g_xhairSettings.hideOnReach));
		rowColor = col(g_xhairSettings.hideOnReach);
		break;
	default:
		buf[0] = L'\0';
		rowColor = cMuted;
		break;
	}
	MenuRenumberItem(buf, _countof(buf), digit);
	line(y, rowColor, buf);
	y += lh;
	switch (kCrosshairHubMenuItems[i].action) {
	case CrosshairHubMenuAction::ToggleHideAll:
		line(y, RGB(255, 205, 72), UiText(UiId::Text_35c8efd7, L"    不改变三类准星的开关状态；控制台指令：skeeto_xhair_toggle"));
		y += lh;
		break;
	case CrosshairHubMenuAction::OpenStatic:
		line(y, cMuted, UiText(UiId::Text_bd47adde, L"    外置叠加层瞄准准星"));
		y += lh;
		break;
	case CrosshairHubMenuAction::OpenRing:
		line(y, cMuted, UiText(UiId::Text_ce05d245, L"    引擎散布圈"));
		y += lh;
		break;
	case CrosshairHubMenuAction::OpenTexture:
		line(y, cMuted, UiText(UiId::Text_dcd1eede, L"    VTF贴图，兼容工坊 / DIY"));
		y += lh;
		break;
	case CrosshairHubMenuAction::OpenThirdPerson:
		y = SurfWrapDesign(y, cHint, UiText(UiId::TextXhairTpHint, L"    按 5 进入子页：开关、样式、颜色、大小；与上面的动态准星互相独立"), MenuHintGap());
		break;
	case CrosshairHubMenuAction::ToggleHideOnReach:
		y = SurfWrapDesign(y, cHint, UiText(UiId::XhairHideOnReachHint, L"    仅支持引擎自动触发的伸手（捡物、扶起倒地队友）。不支持 Necola/L4N/模组主动检视。结束后约 100ms 恢复。默认关。"), MenuHintGap());
		break;
	default:
		break;
	}
}
footerNav();

}

template <class Line, class Rule, class Footer, class OnOff, class Col>
void XhairStaticMenuPaint(Line line, Rule rule, Footer footerNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, COLORREF cMuted, COLORREF cAdjust,
	OnOff onoff, Col col) {
	if (g_menuPage != kMenuPageStaticCrosshair) return;
	wchar_t buf[192]{};
swprintf_s(buf, 192, UiText(UiId::Text_ac7558ba, L"静态准星 (%d/%d)  v%s"),
	g_menuSub + 1, MenuPageSubCount(kMenuPageStaticCrosshair), SKEETO_VERSION_W);
line(10, cTitle, buf);
rule();
int y = 48;
const int lh = MenuDesignLineH();
const XhairTune& xt = XhairT();
if (g_menuSub == 0) {
	for (int i = 0; i < kMenuItemsPerPage; ++i) {
		const int digit = i + 1;
		const StaticCrosshairMenuAction action = kStaticCrosshairMenuItems[i].action;
		COLORREF rowColor = cText;
		switch (action) {
		case StaticCrosshairMenuAction::Toggle:
			swprintf_s(buf, 192, UiText(UiId::Text_aed6a59e, L"[1] 静态准星 %s"), onoff(g_xhairSettings.enabled));
			rowColor = col(g_xhairSettings.enabled);
			break;
		case StaticCrosshairMenuAction::CycleStyle:
			swprintf_s(buf, 192, UiText(UiId::Text_011e1a66, L"[2] 样式 【%s】"), XhairStyleName());
			break;
		case StaticCrosshairMenuAction::CycleColor:
			swprintf_s(buf, 192, UiText(UiId::Text_5a9428d1, L"[3] 颜色 【%s】"), kXhairColorNames[xt.color]);
			rowColor = kXhairColorRgb[xt.color];
			break;
		case StaticCrosshairMenuAction::CycleSize:
			swprintf_s(buf, 192, UiText(UiId::Text_5b90cefa, L"[4] 整体大小 【%d%%】"), xt.size);
			rowColor = RGB(180, 220, 255);
			break;
		case StaticCrosshairMenuAction::CycleLength:
			swprintf_s(buf, 192, UiText(UiId::Text_c99fa85b, L"[5] 长度 【%d】"), xt.length);
			break;
		case StaticCrosshairMenuAction::CycleGap:
			swprintf_s(buf, 192, UiText(UiId::Text_b46e7957, L"[6] 间隙 【%d】"), xt.gap);
			break;
		case StaticCrosshairMenuAction::CycleThick:
			swprintf_s(buf, 192, UiText(UiId::Text_0d357998, L"[7] 粗细 【%d】"), xt.thick);
			break;
		case StaticCrosshairMenuAction::CycleDot:
			swprintf_s(buf, 192, UiText(UiId::Text_f653934a, L"[8] 中心点 【%s%d】"),
				xt.dot <= 0 ? UiText(UiId::Text_e9ec4fe7, L"关 ") : L"", xt.dot);
			break;
		case StaticCrosshairMenuAction::CycleOutline:
			swprintf_s(buf, 192, UiText(UiId::Text_bd3375ef, L"[9] 描边 【%s%d】"),
				xt.outline <= 0 ? UiText(UiId::Text_e9ec4fe7, L"关 ") : L"", xt.outline);
			break;
		default:
			buf[0] = L'\0';
			rowColor = cMuted;
			break;
		}
		if (StaticCrosshairAdjustable(action))
			rowColor = MenuChoiceLabel(buf, _countof(buf), digit,
				action == StaticCrosshairMenuAction::CycleColor ? rowColor : cAdjust);
		MenuRenumberItem(buf, _countof(buf), digit);
		line(y, rowColor, buf);
		y += lh + 2;
		if (action == StaticCrosshairMenuAction::Toggle) {
			y = SurfWrapDesign(y, cHint, UiText(UiId::Text_f04d3d3e, L"    外置叠加层绘制，用来瞄准，可与其他模块同时开"), MenuHintGap());
			y = SurfWrapDesign(y, RGB(255, 80, 80),
				UiText(UiId::Text_fcaa5e5d, L"    全屏模式可能不会生效，建议采用无边框窗口游玩"), MenuHintGap());
		} else if (action == StaticCrosshairMenuAction::CycleSize) {
			y = SurfWrapDesign(y, cHint, UiText(UiId::Text_7b43ffd4, L"    会根据游戏分辨率自适应大小"), MenuHintGap());
		}
	}
} else if (g_menuSub == 1) {
	swprintf_s(buf, 192, UiText(UiId::Text_7ebc9656, L"[1] 透明度 【%d%%】"), xt.alpha);
	MenuRenumberItem(buf, _countof(buf), 1);
	line(y, MenuChoiceLabel(buf, _countof(buf), 1, cAdjust), buf);
	y += lh + 2;
	wcsncpy_s(buf, _countof(buf), UiText(UiId::Text_5e98c394, L"[2] 重置静态准星参数（仅当前样式）"), _TRUNCATE);
	MenuRenumberItem(buf, _countof(buf), 2);
	line(y, cText, buf);
}
footerNav();

}

template <class Line, class Rule, class Footer, class OnOff, class Col>
void XhairRingMenuPaint(Line line, Rule rule, Footer footerNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, COLORREF cMuted, COLORREF cAdjust,
	OnOff onoff, Col col) {
	if (g_menuPage != kMenuPageRingCrosshair) return;
	wchar_t buf[192]{};
swprintf_s(buf, 192, UiText(UiId::Text_d83f10f4, L"动态准星  v%s"), SKEETO_VERSION_W);
line(10, cTitle, buf);
rule();
int y = 48;
const int lh = MenuDesignLineH();
for (int i = 0; i < SinglePageMenuItemCount(kRingCrosshairMenuItems); ++i) {
	const int digit = i + 1;
	COLORREF rowColor = cText;
	switch (kRingCrosshairMenuItems[i].action) {
	case RingCrosshairMenuAction::Toggle:
		swprintf_s(buf, 192, UiText(UiId::Text_e04e43c1, L"[1] 动态准星 %s"), onoff(g_xhairSettings.ringEnabled));
		rowColor = col(g_xhairSettings.ringEnabled);
		break;
	case RingCrosshairMenuAction::CycleColor: {
		const int rc = (g_xhairSettings.ringColor >= 0 && g_xhairSettings.ringColor < kXhairColorCount) ? g_xhairSettings.ringColor : 1;
		swprintf_s(buf, 192, UiText(UiId::Text_8d76a889, L"[3] 颜色 【%s】"), kXhairColorNames[rc]);
		rowColor = kXhairColorRgb[rc];
		break;
	}
	case RingCrosshairMenuAction::CycleMode:
		swprintf_s(buf, 192, UiText(UiId::Text_eed6ce6f, L"[4] 范围 【%s】"), XhairRingModeName());
		break;
	case RingCrosshairMenuAction::CycleAlpha:
		swprintf_s(buf, 192, UiText(UiId::Text_5931784e, L"[5] 透明度 【%d%%】"), g_xhairSettings.ringAlpha);
		rowColor = RGB(180, 220, 255);
		break;
	case RingCrosshairMenuAction::ToggleGunDebugSpread:
		swprintf_s(buf, 192, UiText(UiId::Text_6bcb8876, L"[6] 枪械散布调试 %s"), onoff(g_optGunDebugSpread));
		rowColor = col(g_optGunDebugSpread);
		break;
	case RingCrosshairMenuAction::OpenCf:
		wcsncpy_s(buf, 192, UiText(UiId::CfXhairEnter, L"[2] CF 动态准星 【进入设置】"), _TRUNCATE);
		break;
	default:
		buf[0] = L'\0';
		rowColor = cMuted;
		break;
	}
	{
		const RingCrosshairMenuAction ringAction = kRingCrosshairMenuItems[i].action;
		if (ringAction == RingCrosshairMenuAction::CycleColor
			|| ringAction == RingCrosshairMenuAction::CycleMode
			|| ringAction == RingCrosshairMenuAction::CycleAlpha) {
			rowColor = MenuChoiceLabel(buf, _countof(buf), digit,
				ringAction == RingCrosshairMenuAction::CycleColor ? rowColor : cAdjust);
		}
	}
	MenuRenumberItem(buf, _countof(buf), digit);
	line(y, rowColor, buf);
	y += lh + 4;
	switch (kRingCrosshairMenuItems[i].action) {
	case RingCrosshairMenuAction::Toggle:
		y = SurfWrapDesign(y - 4, cHint, UiText(UiId::Text_21329731, L"    内置引擎层，用来判断散布"), MenuHintGap());
		y = SurfWrapDesign(y, cHint, UiText(UiId::Text_e866349b, L"    建议把原版十字线透明度调到 0（控制台 cl_crosshair_alpha 0）"), MenuHintGap());
		break;
	case RingCrosshairMenuAction::ToggleGunDebugSpread:
		y = SurfWrapDesign(y - 4, cHint, UiText(UiId::Text_813fbba1, L"    开枪后在控制台观察 spread / avg / max 输出"), MenuHintGap());
		y = SurfWrapDesign(y, cHint, UiText(UiId::Text_4dc365f8, L"    用于临时测试枪械实际散布，关闭后恢复原值"), MenuHintGap());
		break;
	default:
		break;
	}
}
footerNav();

}

template <class Line, class Rule, class Footer, class OnOff, class Col>
void XhairTextureMenuPaint(Line line, Rule rule, Footer footerNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, COLORREF cMuted, COLORREF cAdjust,
	OnOff onoff, Col col) {
	if (g_menuPage != kMenuPageTextureCrosshair) return;
	wchar_t buf[192]{};
swprintf_s(buf, 192, UiText(UiId::Text_0ab934ba, L"贴图准星  v%s"), SKEETO_VERSION_W);
line(10, cTitle, buf);
rule();
int y = 48;
const int lh = MenuDesignLineH();
y = SurfWrapDesign(y, cHint, UiText(UiId::Text_266fd4b0, L"    与工坊现有所有准星mod都兼容，也可自行DIY新增"), MenuHintGap());
for (int i = 0; i < SinglePageMenuItemCount(kTextureCrosshairMenuItems); ++i) {
	const int digit = i + 1;
	COLORREF rowColor = cText;
	switch (kTextureCrosshairMenuItems[i].action) {
	case TextureCrosshairMenuAction::Toggle:
		swprintf_s(buf, 192, UiText(UiId::Text_ff458f9b, L"[1] 贴图准星 %s"), onoff(g_xhairSettings.textureEnabled));
		rowColor = col(g_xhairSettings.textureEnabled);
		break;
	case TextureCrosshairMenuAction::CycleMaterial: {
		wchar_t matW[64]{};
		const char* m = g_xhairSettings.textureMaterial;
		const char* slash = strrchr(m, '/');
		MultiByteToWideChar(CP_UTF8, 0, slash ? slash + 1 : m, -1, matW, 64);
		if (!m[0]) wcsncpy_s(matW, UiText(UiId::NoSelection, L"(未选)"), _TRUNCATE);
		swprintf_s(buf, 192, UiText(UiId::Text_77999777, L"[2] 材质 【%s】"), matW);
		rowColor = cAdjust;
		break;
	}
	case TextureCrosshairMenuAction::ToggleFullScreen:
		swprintf_s(buf, 192, UiText(UiId::Text_90ff8d18, L"[3] 铺满屏幕 %s"), onoff(g_xhairSettings.textureFullscreen));
		rowColor = g_xhairSettings.textureEnabled ? col(g_xhairSettings.textureFullscreen) : cMuted;
		break;
	case TextureCrosshairMenuAction::CycleSize:
		if (g_xhairSettings.textureFullscreen)
			swprintf_s(buf, 192, UiText(UiId::Text_f80f9008, L"[4] 大小 【全屏时无效】"));
		else
			swprintf_s(buf, 192, UiText(UiId::Text_8e0efa9b, L"[4] 大小 【%d】"), g_xhairSettings.textureSize);
		rowColor = g_xhairSettings.textureFullscreen ? cMuted : cAdjust;
		break;
	default:
		buf[0] = L'\0';
		rowColor = cMuted;
		break;
	}
	{
		const TextureCrosshairMenuAction texAction = kTextureCrosshairMenuItems[i].action;
		const bool texAdjust = texAction == TextureCrosshairMenuAction::CycleMaterial
			|| (texAction == TextureCrosshairMenuAction::CycleSize && !g_xhairSettings.textureFullscreen);
		if (texAdjust) {
			rowColor = MenuChoiceLabel(buf, _countof(buf), digit, cAdjust);
		}
	}
	MenuRenumberItem(buf, _countof(buf), digit);
	line(y, rowColor, buf);
	y += lh + 4;
}
y = SurfWrapDesign(y, cMuted,
	UiText(UiId::Text_eda9d43f, L"    不依赖HUD的res文件，只需要把vmt/vtf放到 materials/skeeto/xhair/（松散或 VPK 均可）。同时开静态准星时，静态会画在贴图上面。"), MenuHintGap());
footerNav();

}

template <class Line, class Rule, class Footer, class OnOff, class Col>
void XhairTpMenuPaint(Line line, Rule rule, Footer footerNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, COLORREF cMuted, COLORREF cAdjust,
	OnOff onoff, Col col) {
	if (g_menuPage != kMenuPageXhairThirdPerson) return;
	wchar_t buf[192]{};
swprintf_s(buf, 192, UiText(UiId::TextXhairTpPage, L"第三人称准星  v%s"), SKEETO_VERSION_W);
line(10, cTitle, buf);
rule();
int y = 48;
y = SurfWrapDesign(y, cHint, UiText(UiId::TextXhairTpPageHint, L"    第三人称改用轻量射线静态瞄点，第一人称仍显示散布圈；与动态准星互相独立"), MenuHintGap());
for (int i = 0; i < XhairTpMenuCount(); ++i) {
	const int digit = i + 1;
	const XhairTpMenuItem& item = kXhairTpMenuItems[i];
	COLORREF color = cMuted;
	buf[0] = 0;
	switch (item.action) {
	case XhairTpMenuAction::Toggle:
		swprintf_s(buf, 192, UiText(item.id, item.text), onoff(g_xhairSettings.thirdPersonEnabled));
		color = col(g_xhairSettings.thirdPersonEnabled);
		break;
	case XhairTpMenuAction::CycleStyle:
		swprintf_s(buf, 192, UiText(item.id, item.text), XhairTpStyleName());
		color = cText;
		break;
	case XhairTpMenuAction::CycleColor: {
		const int tc = (g_xhairSettings.thirdPersonColor >= 0 && g_xhairSettings.thirdPersonColor < kXhairColorCount) ? g_xhairSettings.thirdPersonColor : 2;
		swprintf_s(buf, 192, UiText(item.id, item.text), kXhairColorNames[tc]);
		color = kXhairColorRgb[tc];
		break;
	}
	case XhairTpMenuAction::CycleSize:
		swprintf_s(buf, 192, UiText(item.id, item.text), g_xhairSettings.thirdPersonSize);
		color = RGB(180, 220, 255);
		break;
	default:
		break;
	}
	if (item.action != XhairTpMenuAction::Toggle) {
		color = MenuChoiceLabel(buf, _countof(buf), digit,
			item.action == XhairTpMenuAction::CycleColor ? color : cAdjust);
	}
	line(y, color, buf);
	y += MenuDesignLineH();
}
y = SurfWrapDesign(y, cHint, UiText(UiId::TextXhairTpStyleHint, L"    样式与比例参照静态准星：十字 / 十字+点 / 点 / 四角"), MenuHintGap());
footerNav();

}
