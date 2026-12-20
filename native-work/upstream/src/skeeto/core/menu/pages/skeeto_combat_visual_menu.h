#pragma once
#include "clientux/scan/skeeto_clientux_scan.h"
#include "settings/skeeto_client_visual_settings.h"
#include "view/skeeto_scene_view.h"
#include "menu/shell/skeeto_menu_page.h"
#include "clientux/system/skeeto_no_corpse_externs.h"
#include "bus/skeeto_proxy_bridge.h"
#include "settings/skeeto_scan_outline_settings.h"
#include "clientux/system/skeeto_spotlight.h"
#include "shared/skeeto_ui_text.h"
#include "skeeto_version.generated.h"
#include "hud/satellite/skeeto_hud.h"
#if !defined(SKEETO_CLIENT_RUNTIME_MENU_IDS)
#include "menu/shell/skeeto_menu_pages.h"
#endif
#include <Windows.h>

enum class CombatVisualMenuAction : unsigned char {
	OpenCampaignOutline,
	ToggleNoCorpseSi,
	ToggleNoCorpseCi,
	OpenSurvivorGlow,
	OpenSpotlight,
	OpenForceCvar,
	ToggleFirstPersonTracers,
	OpenSafeMusic,
	ToggleNativeWorldNames,
	ToggleLaserOutline,
	OpenInteractScan,
	OpenGunFeel,
	OpenFreeCam,
	ToggleSteady,
};
struct CombatVisualMenuItem {
	UiId labelId;
	const wchar_t* labelFallback;
	UiId hintId;
	const wchar_t* hintFallback;
	UiId warningId;
	const wchar_t* warningFallback;
	CombatVisualMenuAction action;
	int targetPage;
};
inline constexpr CombatVisualMenuItem kCombatVisualMenuItems[] = {
	{UiId::CampaignOutlineEntry, L"[1] 战役危险描边 【进入设置】", UiId{}, L"", UiId{}, L"", CombatVisualMenuAction::OpenCampaignOutline, kMenuPageCampaignOutline},
	{UiId::Text_2e52ac0c, L"[2] 关闭特感布偶/尸体 %s", UiId::Text_64defcc3, L"    特感/Tank 死亡后不产生任何渐隐的布偶效果，杀怪体验更清爽。Skeeto 的此功能不依赖 -lv 启动项。", UiId{}, L"", CombatVisualMenuAction::ToggleNoCorpseSi, -1},
	{UiId::Text_cf0f9d87, L"[3] 关闭普感布偶/尸体 %s", UiId::Text_66afe91b, L"    普感/Witch 死亡后不产生任何渐隐的布偶效果；用 zombie_death 精确处理，与粒子消散互斥。不依赖 -lv。", UiId{}, L"", CombatVisualMenuAction::ToggleNoCorpseCi, -1},
	{UiId::Text_bc8f7842, L"[4] 描边颜色与渲染 【进入设置】", UiId::Text_0c2d6649, L"    分别设置八名角色的原版队友描边颜色，并可启用常驻显示", UiId{}, L"", CombatVisualMenuAction::OpenSurvivorGlow, kMenuPageSurvivorGlow},
	{UiId::Text_12c753c0, L"[5] 聚光灯夜视 【进入设置】 %s", UiId::Text_c6035f8f, L"    在玩家周围生成柔和动态光源，照亮附近黑暗区域", UiId::Text_a495bd8e, L"    现版本采用全向动态光源实现，动态光源的性能不好，只建议高配电脑使用此选项。", CombatVisualMenuAction::OpenSpotlight, kMenuPageSpotlightVision},
	{UiId::Text_5e4f927c, L"[6] 强制 Cvar 修改 【进入设置】", UiId::Text_cbc7ff8c, L"    仅在子菜单中启用的项目写入对应客户端 Cvar；默认全部关闭。", UiId{}, L"", CombatVisualMenuAction::OpenForceCvar, kMenuPageForceCvar},
	{UiId::Text_a48a3e64, L"[7] 关闭枪械曳光弹 %s", UiId::Text_ce0ce477, L"    开启此项才关闭原版默认显示的第一人称枪械曳光；关闭选项时恢复原值。", UiId{}, L"", CombatVisualMenuAction::ToggleFirstPersonTracers, -1},
	{UiId::SafeMusicEntry, L"[8] 安全屋结算音乐 【进入设置】", UiId{}, L"", UiId{}, L"", CombatVisualMenuAction::OpenSafeMusic, kMenuPageSafeMusic},
	{UiId::NativeWorldNamesRow, L"[9] 原版人物ID常驻 %s", UiId::NativeWorldNamesHint, L"    保留原版样式，忽略遮挡、距离和准星范围；最多 8 名幸存者，写实不可用。自绘人物ID生效时优先显示自绘版本。", UiId{}, L"", CombatVisualMenuAction::ToggleNativeWorldNames, -1},
	{UiId::LaserSightOutline, L"[1] 激光红点常驻描边 %s", UiId::LaserSightOutlineHint, L"    只描边原版模型的地上激光红点，隔墙可见。已拾取或装上武器的不描。只有存活的本地生还者能看到。默认关闭。可绑定 skeeto_laser_outline。", UiId{}, L"", CombatVisualMenuAction::ToggleLaserOutline, -1},
	{UiId::InteractScanEntry, L"[2] 可交互物品扫描 【进入设置】", UiId::InteractScanEntryHint, L"    按下绑定键后，短暂描边周围按钮、门、动态模型和部分物理/可破坏道具。可误报。默认关闭。绑定 skeeto_interact_scan。音效与特效跟物资扫描开关一致。", UiId{}, L"", CombatVisualMenuAction::OpenInteractScan, kMenuPageInteractScan},
	{UiId::ScriptGunFeelEntry, L"[3] 枪声听感增强，即Gunshot Feel 【进入设置】", UiId::ScriptGunFeelEntryHint, L"    保留原版开火声，再叠一层明显变调的额外枪声。冲击更高，低频更沉，短尾会再跟一声，亮瞬态更尖。与「优化听声辨位」互斥。", UiId{}, L"", CombatVisualMenuAction::OpenGunFeel, kMenuPageGunFeel},
	{UiId::FreeCamEntry, L"[4] 自由镜头，即Free Camera 【进入设置】", UiId::FreeCamHint, L"    镜头与身体脱钩：WASD 飞行，Space 上升，Ctrl/Shift 下降，鼠标转向。实验性纯客户端视角，默认关。键盘/鼠标里绑定 skeeto_freecam。", UiId{}, L"", CombatVisualMenuAction::OpenFreeCam, kMenuPageFreeCam},
	{UiId::SceneSteady, L"[5] 彻底关闭屏幕抖动 %s", UiId::SceneSteadyHint, L"    抑制开火、受击、爆炸和地图震动，关闭走路时的视角起伏。只影响画面，弹道和散布不变。", UiId{}, L"", CombatVisualMenuAction::ToggleSteady, -1},
};

inline constexpr int CombatVisualMenuItemCount() {
	return static_cast<int>(sizeof(kCombatVisualMenuItems) / sizeof(kCombatVisualMenuItems[0]));
}
inline constexpr int CombatVisualMenuPageCount() {
	return MenuPageCountForItems(CombatVisualMenuItemCount());
}
inline const CombatVisualMenuItem* CombatVisualMenuItemAt(int subpage, int digit) {
	if (subpage < 0 || digit < 1 || digit > kMenuItemsPerPage) return nullptr;
	const int index = subpage * kMenuItemsPerPage + digit - 1;
	return index >= 0 && index < CombatVisualMenuItemCount() ? &kCombatVisualMenuItems[index] : nullptr;
}
static_assert(CombatVisualMenuItemCount() == 14
	&& CombatVisualMenuPageCount() == 2, "combat visual menu order/targets need review");

bool CombatVisualMenuKey(int digit);

template <class Line, class Rule, class Footer, class PageNav, class OnOff, class Col>
void CombatVisualMenuPaint(Line line, Rule rule, Footer footerNav, PageNav pageNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, OnOff onoff, Col col) {
	if (g_menuPage != kMenuPageCombatVisual) return;
	wchar_t buf[192]{};
	const int pages = CombatVisualMenuPageCount();
	wchar_t title[160]{};
	swprintf_s(title, UiText(UiId::ClientCombatTitle, L"战斗增强与视听优化  v%s"), SKEETO_VERSION_W);
	if (pages > 1) swprintf_s(buf, L"%s (%d/%d)", title, g_menuSub + 1, pages);
	else wcscpy_s(buf, title);
	line(10, cTitle, buf);
	rule();
	line(48, cHint, UiText(UiId::Text_caa31066, L"此页选项在联机服务器内也会生效"));
	int y = 88;
	const int lh = MenuDesignLineH();
	for (int digit = 1; digit <= kMenuItemsPerPage; ++digit) {
		const CombatVisualMenuItem* item = CombatVisualMenuItemAt(g_menuSub, digit);
		if (!item) break;
		wchar_t text[192]{};
		COLORREF color = cText;
		switch (item->action) {
		case CombatVisualMenuAction::ToggleNoCorpseSi:
			swprintf_s(text, _countof(text), UiText(item->labelId, item->labelFallback), onoff(g_optClientNoCorpseSi));
			color = col(g_optClientNoCorpseSi);
			break;
		case CombatVisualMenuAction::ToggleNoCorpseCi:
			swprintf_s(text, _countof(text), UiText(item->labelId, item->labelFallback), onoff(g_optClientNoCorpseCi));
			color = col(g_optClientNoCorpseCi);
			break;
		case CombatVisualMenuAction::OpenSpotlight:
			swprintf_s(text, _countof(text), UiText(item->labelId, item->labelFallback), onoff(g_optSpotlightVision));
			break;
		case CombatVisualMenuAction::ToggleFirstPersonTracers:
			swprintf_s(text, _countof(text), UiText(item->labelId, item->labelFallback), onoff(g_optClientDisableFirstPersonTracers));
			color = col(g_optClientDisableFirstPersonTracers);
			break;
		case CombatVisualMenuAction::ToggleNativeWorldNames:
			swprintf_s(text, _countof(text), UiText(item->labelId, item->labelFallback), onoff(g_optNativeWorldNames));
			color = col(g_optNativeWorldNames);
			break;
		case CombatVisualMenuAction::ToggleLaserOutline:
			swprintf_s(text, _countof(text), UiText(item->labelId, item->labelFallback), onoff(g_optLaserSightOutline));
			color = col(g_optLaserSightOutline);
			break;
		case CombatVisualMenuAction::ToggleSteady:
			swprintf_s(text, UiText(item->labelId, item->labelFallback), g_sceneView.steady && !SceneShakeAvailable()
				? UiText(UiId::SceneSteadyMissing, L"【仅关闭走路起伏】") : onoff(g_sceneView.steady));
			color = col(g_sceneView.steady);
			break;
		case CombatVisualMenuAction::OpenCampaignOutline:
		case CombatVisualMenuAction::OpenSurvivorGlow:
		case CombatVisualMenuAction::OpenForceCvar:
		case CombatVisualMenuAction::OpenSafeMusic:
		case CombatVisualMenuAction::OpenGunFeel:
		case CombatVisualMenuAction::OpenInteractScan:
		case CombatVisualMenuAction::OpenFreeCam:
			wcsncpy_s(text, _countof(text), UiText(item->labelId, item->labelFallback), _TRUNCATE);
			break;
		default:
			text[0] = L'\0';
			break;
		}
		MenuRenumberItem(text, _countof(text), digit);
		line(y, color, text);
		y += lh;
		if (item->hintFallback[0])
			y = SurfWrapDesign(y, cHint, UiText(item->hintId, item->hintFallback), MenuHintGap());
		if (item->warningFallback[0])
			y = SurfWrapDesign(y, RGB(255, 56, 56), UiText(item->warningId, item->warningFallback), MenuHintGap());
		if (item->action == CombatVisualMenuAction::ToggleLaserOutline && g_campaignOutlineRejected)
			y = SurfWrapDesign(y, RGB(255, 56, 56), UiText(UiId::CampaignOutlineUnavailable, L"    当前客户端描边接口核验失败，功能未生效。"), MenuHintGap());
	}
	footerNav();
	pageNav(pages);
}

template <class Line, class Rule, class Footer, class OnOff, class Col>
void FreeCamMenuPaint(Line line, Rule rule, Footer footerNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, COLORREF cMuted, COLORREF cAdjust, OnOff onoff, Col col) {
	if (!(g_menuPage == kMenuPageFreeCam)) return;
	wchar_t buf[192]{};

swprintf_s(buf, 192, UiText(UiId::FreeCamTitle, L"自由镜头  v%s"), SKEETO_VERSION_W);
line(10, cTitle, buf);
rule();
int y = 48;
const int lh = MenuDesignLineH();
y = SurfWrapDesign(y, cHint, UiText(UiId::FreeCamHint,
	L"    镜头与身体脱钩：WASD 飞行，Space 上升，Ctrl/Shift 下降，鼠标转向。实验性纯客户端视角，默认关。"), MenuHintGap());
y = SurfWrapDesign(y, cHint, UiText(UiId::FreeCamBindHint,
	L"    在「选项 > 键盘/鼠标」的 Skeeto 分区绑定 skeeto_freecam 切换飞行。"), MenuHintGap());
for (int digit = 1; digit <= (int)_countof(kFreeCamMenuItems); ++digit) {
	const FreeCamMenuItem* item = FreeCamMenuItemAt(digit);
	if (!item) break;
	COLORREF color = cText;
	buf[0] = 0;
	switch (item->action) {
	case FreeCamMenuAction::Toggle:
		swprintf_s(buf, 192, UiText(item->id, item->text), onoff(g_optFreeCam));
		color = col(g_optFreeCam);
		break;
	case FreeCamMenuAction::HideVm:
		swprintf_s(buf, 192, UiText(item->id, item->text), onoff(g_optFreeCamHideVm));
		color = col(g_optFreeCamHideVm);
		break;
	case FreeCamMenuAction::Speed:
		swprintf_s(buf, 192, UiText(item->id, item->text), skeeto_freecam::ClampSpeed(g_freeCamSpeed));
		color = cAdjust;
		break;
	case FreeCamMenuAction::Flip:
		wcsncpy_s(buf, _countof(buf), UiText(item->id, item->text), _TRUNCATE);
		color = g_optFreeCam ? cText : cMuted;
		break;
	default:
		color = cMuted;
		break;
	}
	MenuRenumberItem(buf, _countof(buf), digit);
	line(y, color, buf); y += lh;
}
swprintf_s(buf, 192, UiText(UiId::FreeCamStatus, L"    当前状态：%s"), FreeCamStateText());
y = SurfWrapDesign(y, cHint, buf, MenuHintGap());
footerNav();
}

bool FreeCamMenuKey(int digit);
bool FreeCamMenuAdjust(int direction);
