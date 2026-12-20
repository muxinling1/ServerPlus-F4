#pragma once
#include "menu/shell/skeeto_menu_page.h"
#include "bus/skeeto_proxy_bridge.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "shared/skeeto_ui_text.h"
#include "skeeto_version.generated.h"
#if !defined(SKEETO_CLIENT_RUNTIME_MENU_IDS)
#include "menu/shell/skeeto_menu_pages.h"
#endif
#include <Windows.h>

#include "settings/skeeto_overlay_hud_settings.h"
#include "hud/ammo/skeeto_overlay_render.h"
enum class OverlayHudEditAction : unsigned char {
	ToggleReloadHideXhair,
	ToggleEnabled,
	AdjustSize,
	Reset,
	CycleColor,
	ToggleAmmoText,
	CycleAmmoSide,
	CycleFireSide,
	ToggleFireReload,
	ToggleFireRecovery,
};
struct OverlayHudEditMenuItem { OverlayHudEditAction action; };
inline constexpr OverlayHudEditMenuItem kOverlayAmmoEditItems[] = {
	{OverlayHudEditAction::ToggleEnabled}, {OverlayHudEditAction::AdjustSize},
	{OverlayHudEditAction::Reset}, {OverlayHudEditAction::CycleColor},
	{OverlayHudEditAction::ToggleAmmoText}, {OverlayHudEditAction::CycleAmmoSide},
};
inline constexpr OverlayHudEditMenuItem kOverlayReloadEditItems[] = {
	{OverlayHudEditAction::ToggleEnabled}, {OverlayHudEditAction::AdjustSize},
	{OverlayHudEditAction::Reset}, {OverlayHudEditAction::CycleColor},
	{OverlayHudEditAction::ToggleReloadHideXhair},
};
inline constexpr OverlayHudEditMenuItem kOverlayFireEditItems[] = {
	{OverlayHudEditAction::ToggleEnabled}, {OverlayHudEditAction::AdjustSize},
	{OverlayHudEditAction::Reset}, {OverlayHudEditAction::CycleFireSide},
	{OverlayHudEditAction::ToggleFireReload}, {OverlayHudEditAction::ToggleFireRecovery},
};
template <size_t N>
inline constexpr int OverlayHudEditItemCount(const OverlayHudEditMenuItem (&items)[N]) {
	return static_cast<int>(N);
}
static_assert(OverlayHudEditItemCount(kOverlayAmmoEditItems) == 6
	&& OverlayHudEditItemCount(kOverlayReloadEditItems) == 5
	&& OverlayHudEditItemCount(kOverlayFireEditItems) == 6
	&& OverlayHudEditItemCount(kOverlayAmmoEditItems) <= kMenuItemsPerPage
	&& OverlayHudEditItemCount(kOverlayReloadEditItems) <= kMenuItemsPerPage
	&& OverlayHudEditItemCount(kOverlayFireEditItems) <= kMenuItemsPerPage,
	"overlay HUD edit rows must stay within one numbered page");
enum class OverlayHudRootAction : unsigned char { OpenAmmoArc, OpenReloadRing, OpenFireGate };
struct OverlayHudMenuPlacement {
	bool& enabled;
	int& size;
	int& offsetX;
	int& offsetY;
	OverlayHudSizeRange range;
};
struct OverlayHudRootMenuItem {
	OverlayHudRootAction action;
	int targetPage;
	UiId labelId;
	const wchar_t* label;
	OverlayHudMenuPlacement placement;
	const OverlayHudEditMenuItem* editItems;
	int editCount;
};
int OverlayHudRootMenuItemCount();
const OverlayHudRootMenuItem* OverlayHudRootMenuItemAt(int subpage, int digit);
const OverlayHudRootMenuItem* OverlayHudRootMenuItemForPage(int page);
bool OverlayHudEditPage(int page);
int OverlayHudEditMenuItemCountForPage(int page);
const OverlayHudEditMenuItem* OverlayHudEditMenuItemAt(const OverlayHudRootMenuItem& page, int digit);



bool OverlayHudHubMenuKey(int digit);
bool OverlayHudHubMenuAdjust(int direction);

template <class Line, class Rule, class Footer, class OnOff, class Col>
void OverlayHudHubMenuPaint(Line line, Rule rule, Footer footerNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, COLORREF cMuted, OnOff onoff, Col col, COLORREF cAdjust) {
	if (g_menuPage != kMenuPageOverlayHud && !OverlayHudEditPage(g_menuPage)) return;
	wchar_t buf[192]{};

const auto* editPage = OverlayHudRootMenuItemForPage(g_menuPage);
const bool ammo = g_menuPage == kMenuPageOverlayAmmo;
const bool reload = g_menuPage == kMenuPageOverlayReload;
const bool fire = g_menuPage == kMenuPageOverlayFireGate;
const wchar_t* name = ammo ? UiText(UiId::OverlayHudAmmoTarget, L"弹药弧")
    : reload ? UiText(UiId::OverlayHudReloadTarget, L"换弹环")
    : fire ? UiText(UiId::OverlayHudFireTarget, L"换弹 / 开火后摇环") : L"";
swprintf_s(buf, 192, UiText(UiId::OverlayHudPageTitle, L"叠加层 HUD %s  v%s"), name, SKEETO_VERSION_W);
line(10, cTitle, buf); rule();
int y = 48;
const int lh = MenuDesignLineH();
y = SurfWrapDesign(y, cHint, UiText(UiId::OverlayHudHint,
    L"独立透明窗口绘制，与游戏内 HUD 模块的开关、大小和位置分别设置。"), MenuHintGap());
if (!editPage) {
    for (int digit = 1; digit <= OverlayHudRootMenuItemCount(); ++digit) {
        const OverlayHudRootMenuItem* item = OverlayHudRootMenuItemAt(g_menuSub, digit);
        if (!item) break;
        wcsncpy_s(buf, _countof(buf), UiText(item->labelId, item->label), _TRUNCATE);
        MenuRenumberItem(buf, _countof(buf), digit);
        line(y, cText, buf); y += lh;
    }
} else {
    for (int digit = 1; digit <= editPage->editCount; ++digit) {
        const OverlayHudEditMenuItem* item = OverlayHudEditMenuItemAt(*editPage, digit);
        if (!item) break;
        switch (item->action) {
        case OverlayHudEditAction::ToggleEnabled: {
            const bool enabled = editPage->placement.enabled;
            swprintf_s(buf, 192, UiText(UiId::OverlayHudEnabled, L"[1] 启用 %s"), onoff(enabled));
            MenuRenumberItem(buf, _countof(buf), digit);
            line(y, col(enabled), buf); y += lh;
            break;
        }
        case OverlayHudEditAction::AdjustSize: {
            const int size = editPage->placement.size;
            swprintf_s(buf, 192, UiText(UiId::OverlayHudPageSize, L"[2] 大小：%d%s（-/+ 调节）"), size, ammo ? L"%" : L"px");
            MenuRenumberItem(buf, _countof(buf), digit);
            line(y, cAdjust, buf); y += lh;
            break;
        }
        case OverlayHudEditAction::Reset:
            wcsncpy_s(buf, _countof(buf), UiText(UiId::OverlayHudPageReset, L"[3] 重置位置与大小"), _TRUNCATE);
            MenuRenumberItem(buf, _countof(buf), digit);
            line(y, cText, buf); y += lh;
            break;
        case OverlayHudEditAction::CycleColor: {
            const int color = ammo ? g_overlayHudSettings.ammo.cursorColor : g_overlayHudSettings.reload.color;
            const wchar_t* names[] = { UiText(UiId::OverlayColorWhite,L"白色"), UiText(UiId::OverlayColorCyan,L"青色"),
                UiText(UiId::OverlayColorGold,L"金色"), UiText(UiId::OverlayColorGreen,L"绿色"),
                UiText(UiId::OverlayColorPurple,L"紫色"), UiText(UiId::OverlayColorCoral,L"珊瑚红") };
            static_assert(_countof(names) == kOverlayHudColorCount);
            swprintf_s(buf, 192, ammo ? UiText(UiId::OverlayCursorColor,L"[4] 余量光标颜色：%s")
                : UiText(UiId::OverlayProgressColor,L"[4] 换弹进度颜色：%s"), names[color]);
            MenuRenumberItem(buf, _countof(buf), digit);
            line(y, OverlayHudColor(color), buf); y += lh;

            break;
        }
        case OverlayHudEditAction::ToggleReloadHideXhair:
            swprintf_s(buf, 192, UiText(UiId::OverlayReloadHideXhair,
                L"[5] 显示时隐藏 Skeeto 准星 %s"), onoff(g_overlayHudSettings.reload.hideCrosshair));
            MenuRenumberItem(buf, _countof(buf), digit);
            line(y, col(g_overlayHudSettings.reload.hideCrosshair), buf); y += lh;
            y = SurfWrapDesign(y, cHint, UiText(UiId::OverlayReloadHideHint,
                L"开启此选项后，换弹环显示期间暂时隐藏全部 Skeeto 准星，结束后恢复。"), MenuHintGap());
            break;
        case OverlayHudEditAction::ToggleAmmoText:
            swprintf_s(buf, 192, UiText(UiId::OverlayAmmoText,L"[5] 显示弹药数量文字 %s"),onoff(g_overlayHudSettings.ammo.showText));
            MenuRenumberItem(buf, _countof(buf), digit);
            line(y,col(g_overlayHudSettings.ammo.showText),buf); y += lh;
            break;
        case OverlayHudEditAction::CycleAmmoSide: {
            const wchar_t* side = g_overlayHudSettings.ammo.side == 1 ? UiText(UiId::Text_f4055f32,L"上")
                : g_overlayHudSettings.ammo.side == 2 ? UiText(UiId::Text_7ed414c4,L"左")
                : g_overlayHudSettings.ammo.side == 3 ? UiText(UiId::Text_631946f8,L"右") : UiText(UiId::Text_ed1e6e73,L"下");
            swprintf_s(buf,192,UiText(UiId::OverlayAmmoSide,L"[6] 弧线方位：%s"),side);
            MenuRenumberItem(buf, _countof(buf), digit);
            line(y,cText,buf); y += lh;
            break;
        }
        case OverlayHudEditAction::CycleFireSide: {
            const wchar_t* side = g_overlayHudSettings.fire.side == 1 ? UiText(UiId::Text_f4055f32, L"上")
                : g_overlayHudSettings.fire.side == 2 ? UiText(UiId::Text_7ed414c4, L"左")
                : g_overlayHudSettings.fire.side == 3 ? UiText(UiId::Text_631946f8, L"右") : UiText(UiId::Text_ed1e6e73, L"下");
            swprintf_s(buf,192,UiText(UiId::OverlayHudSide,L"[4] 弧线方位：%s"),side);
            MenuRenumberItem(buf, _countof(buf), digit);
            line(y,cText,buf); y += lh;
            break;
        }
        case OverlayHudEditAction::ToggleFireReload:
            swprintf_s(buf,192,UiText(UiId::FireGateReloadToggle,L"[5] 换弹进度 %s"),onoff(g_overlayHudSettings.fire.showReload));
            MenuRenumberItem(buf, _countof(buf), digit);
            line(y,col(g_overlayHudSettings.fire.showReload),buf); y += lh;
            break;
        case OverlayHudEditAction::ToggleFireRecovery:
            swprintf_s(buf,192,UiText(UiId::FireGateFireToggle,L"[6] 开火后摇 %s"),onoff(g_overlayHudSettings.fire.showFire));
            MenuRenumberItem(buf, _countof(buf), digit);
            line(y,col(g_overlayHudSettings.fire.showFire),buf); y += lh;
            break;
        default:
            buf[0] = L'\0';
            break;
        }
    }
    if (fire) {
        y = SurfWrapDesign(y, cHint, UiText(UiId::OverlayHudFireHint,
            L"外弧显示换弹进度，内弧显示距离下次开火的剩余时间。"), MenuHintGap());
    }
    y = SurfWrapDesign(y, cHint, UiText(UiId::OverlayHudControls,
        L"方向键按全局 HUD 步长移动，按住 Shift 移动 32 像素；-/+ 调整大小。"), MenuHintGap());
    y = SurfWrapDesign(y, RGB(255, 220, 80), UiText(UiId::OverlayHudPagePreview,
        L"本页始终预览当前 HUD；关闭菜单后由本项开关控制。"), MenuHintGap());
}
MenuNoteBottom(g_menuContentBottom + MenuDesignLineH() + 10);
footerNav();

}
