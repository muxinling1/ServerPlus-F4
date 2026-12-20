#pragma once
#include "menu/shell/skeeto_menu_page.h"
#include "bus/skeeto_proxy_bridge.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "shared/skeeto_ui_text.h"
#include "skeeto_version.generated.h"
#include "settings/skeeto_clientux_settings.h"
#include "bus/skeeto_hub_menu_externs.h"
#if !defined(SKEETO_CLIENT_RUNTIME_MENU_IDS)
#include "menu/shell/skeeto_menu_pages.h"
#endif
#include <Windows.h>

#include "clientux/system/skeeto_cfg_override_externs.h"
enum class ClientConvenienceMenuAction : unsigned char {
	ToggleIdlePersonRestore,
	OpenBotNames,
	ToggleIdleFlashlight,
	ToggleIdleViewRestore,
	ToggleIdleWeaponRestore,
	ToggleAutoClearDatacache,
	ClearDatacacheNow,
	OpenCfgOverride,
	OpenSilentSi,
	OpenWModelScale,
};
struct ClientConvenienceMenuItem {
	ClientConvenienceMenuAction action;
	UiId labelId;
	const wchar_t* label;
};
static constexpr ClientConvenienceMenuItem kClientConvenienceMenuItems[] = {
	{ClientConvenienceMenuAction::OpenBotNames, UiId::Text_d9904fa8, L"[1] 修改人机名字 【进入设置】"},
	{ClientConvenienceMenuAction::ToggleIdleFlashlight, UiId::Text_50c7d3b1, L"[2] 闲置后恢复手电开关状态 %s"},
	{ClientConvenienceMenuAction::ToggleIdleViewRestore, UiId::Text_21c5a885, L"[3] 闲置接管后恢复视角 %s"},
	{ClientConvenienceMenuAction::ToggleIdleWeaponRestore, UiId::Text_05ec9bec, L"[4] 闲置接管后恢复武器槽 %s"},
	{ClientConvenienceMenuAction::ToggleAutoClearDatacache, UiId::Text_e6066de5, L"[5] 自动清理 datacache %s"},
	{ClientConvenienceMenuAction::ClearDatacacheNow, UiId::MemoryClearNow, L"[6] 手动清理 datacache"},
	{ClientConvenienceMenuAction::OpenCfgOverride, UiId::Text_49462b02, L"[7] Config Override 过关之后自动执行CFG文件 【进入设置】 %s"},
	{ClientConvenienceMenuAction::OpenSilentSi, UiId::Text_9506889d, L"[8] 大幅降低无声特感发生的概率 【进入设置】 %s"},
	{ClientConvenienceMenuAction::ToggleIdlePersonRestore, UiId::IdlePersonRestoreName, L"[9] 闲置接管后恢复人称 %s"},
	{ClientConvenienceMenuAction::OpenWModelScale, UiId::WModelScaleEntry, L"[1] W模缩放 【进入设置】"},
};
static constexpr int ClientConvenienceMenuItemCount() {
	return static_cast<int>(sizeof(kClientConvenienceMenuItems) / sizeof(kClientConvenienceMenuItems[0]));
}
static_assert(ClientConvenienceMenuItemCount() == 10, "client convenience menu item count");
static const ClientConvenienceMenuItem* ClientConvenienceMenuItemAt(int subpage, int digit) {
	const int index = subpage * kMenuItemsPerPage + digit - 1;
	return subpage >= 0 && digit >= 1 && digit <= kMenuItemsPerPage && index < ClientConvenienceMenuItemCount()
		? &kClientConvenienceMenuItems[index] : nullptr;
}

enum class ForceCvarMenuAction : unsigned char {
	ToggleNoGroundCorpses,
	ToggleDirectorHud,
	ToggleFog,
	ToggleFarZ,
	ToggleFlashlight,
	ResetFlashlightBrightness,
	ToggleNoModelDecals,
	OpenColorCorrection,
	ToggleWeather,
	ToggleFullbright,
};
struct ForceCvarMenuItem {
	ForceCvarMenuAction action;
	UiId labelId;
	const wchar_t* label;
	UiId hintId;
	const wchar_t* hint;
};
static constexpr ForceCvarMenuItem kForceCvarMenuItems[] = {
	{ForceCvarMenuAction::ToggleDirectorHud, UiId::Text_5cd1df2e, L"[1] 开启原版导演 HUD %s", UiId::Text_8593a627, L"    游戏自带的导演压力显示；与自定义导演 HUD 相互独立。"},
	{ForceCvarMenuAction::ToggleFog, UiId::Text_af837010, L"[2] 强制去除地图迷雾 %s", UiId::Text_acccc3f4, L"    强制关闭地图迷雾；过关不重置，且不会使水面贴图消失。"},
	{ForceCvarMenuAction::ToggleFarZ, UiId::Text_00e614ec, L"[3] 强制拉满渲染距离 %s", UiId::Text_d7fd2bcf, L"    强制拉满可视距离。"},
	{ForceCvarMenuAction::ToggleFlashlight, UiId::Text_2c2cf271, L"[4] 强制静态放大手电筒、关闭枪火与后座 %s", UiId::Text_cfc13436, L"    同时写入阴影渲染距离上限，缓解部分场景阴影范围异常。"},
	{ForceCvarMenuAction::ResetFlashlightBrightness, UiId::Text_c81711cd, L"[5] 手电筒亮度调节 【%.2f】", UiId::Text_3c12a683, L"    随上方功能生效；按 - / + 调节，按 [5] 恢复 0.25。"},
	{ForceCvarMenuAction::ToggleNoModelDecals, UiId::Text_2122c59c, L"[6] 禁止生成贴花 %s", UiId::Text_c57ab6e4, L"    防止顶点上限弹窗闪退。"},
	{ForceCvarMenuAction::OpenColorCorrection, UiId::Text_7d38ffd0, L"[7] 强制移除地图狗屎滤镜 【进入设置】", UiId::Text_6935c8f1, L"    进入子菜单分别管理地图偏色滤镜和地图实体色彩校正。"},
	{ForceCvarMenuAction::ToggleWeather, UiId::Text_eeed8351, L"[8] 强制关闭天气系统 %s", UiId::Text_44a5b7d7, L"    关闭地图雨雪粒子；关闭选项后恢复启用前的值。"},
	{ForceCvarMenuAction::ToggleFullbright, UiId::Text_d6b53c68, L"[9] 强制地图全亮 %s", UiId::Text_594951d9, L"    强制使用全亮渲染；部分服务器或地图可能限制该效果。"},
	{ForceCvarMenuAction::ToggleNoGroundCorpses, UiId::NoGroundCorpses, L"[1] 禁止产生地面尸体 %s", UiId::NoGroundCorpsesHint, L"    写入 cl_ragdoll_maxcount 0，不关闭布偶生成；尸体保留时间由引擎处理。关闭恢复原值。"},
};
static constexpr int ForceCvarMenuItemCount() {
	return static_cast<int>(sizeof(kForceCvarMenuItems) / sizeof(kForceCvarMenuItems[0]));
}
static_assert(ForceCvarMenuItemCount() == 10, "force CVar menu item count");
static const ForceCvarMenuItem* ForceCvarMenuItemAt(int subpage, int digit) {
	const int index = subpage * kMenuItemsPerPage + digit - 1;
	return subpage >= 0 && digit >= 1 && digit <= kMenuItemsPerPage && index < ForceCvarMenuItemCount()
		? &kForceCvarMenuItems[index] : nullptr;
}

enum class CrashGuardMenuAction : unsigned char {
	CycleCacheLimit,
	CycleIndexBuffer,
	OpenCacheOffload,
	ToggleNoModelDecals,
	ToggleAutoClearDatacache,
	ClearDatacacheNow,
	OpenClearDecals,
};
struct CrashGuardMenuItem {
	CrashGuardMenuAction action;
	UiId labelId;
	const wchar_t* label;
};
static constexpr CrashGuardMenuItem kCrashGuardMenuItems[] = {
	{CrashGuardMenuAction::CycleCacheLimit, UiId::CrashGuardCacheRow, L"[1] Datacache 上限 [%s]"},
	{CrashGuardMenuAction::CycleIndexBuffer, UiId::CrashGuardIndexRow, L"[2] index_buffer_size [%s]"},
	{CrashGuardMenuAction::OpenCacheOffload, UiId::CacheOffloadEntry, L"[3] 缓存搬运 【进入设置】"},
	{CrashGuardMenuAction::ToggleNoModelDecals, UiId::CrashGuardNoDecalsRow, L"[4] 禁止生成贴花 %s"},
	{CrashGuardMenuAction::ToggleAutoClearDatacache, UiId::Text_e6066de5, L"[5] 自动清理 datacache %s"},
	{CrashGuardMenuAction::ClearDatacacheNow, UiId::MemoryClearNow, L"[6] 手动清理 datacache"},
	{CrashGuardMenuAction::OpenClearDecals, UiId::CrashGuardClearDecalsEntry, L"[7] 自动清理弹孔血迹 【进入设置】 %s"},
};
static constexpr int CrashGuardMenuItemCount() {
	return static_cast<int>(sizeof(kCrashGuardMenuItems) / sizeof(kCrashGuardMenuItems[0]));
}
static_assert(CrashGuardMenuItemCount() == 7 && CrashGuardMenuItemCount() <= kMenuItemsPerPage,
	"crash guard menu must stay one page until its renderer gains pagination");
static const CrashGuardMenuItem* CrashGuardMenuItemAt(int subpage, int digit) {
	return subpage == 0 && digit >= 1 && digit <= CrashGuardMenuItemCount()
		? &kCrashGuardMenuItems[digit - 1] : nullptr;
}

enum class ClearDecalsMenuAction : unsigned char { ToggleEnabled, CycleInterval };
struct ClearDecalsMenuItem {
	ClearDecalsMenuAction action;
	UiId labelId;
	const wchar_t* label;
};
static constexpr ClearDecalsMenuItem kClearDecalsMenuItems[] = {
	{ClearDecalsMenuAction::ToggleEnabled, UiId::CrashGuardAutoClearDecalsRow, L"[1] 自动清理弹孔血迹 %s"},
	{ClearDecalsMenuAction::CycleInterval, UiId::CrashGuardClearDecalsIntervalRow, L"[2] 清理间隔 [%d 秒]"},
};
static constexpr int ClearDecalsMenuItemCount() {
	return static_cast<int>(sizeof(kClearDecalsMenuItems) / sizeof(kClearDecalsMenuItems[0]));
}
static_assert(ClearDecalsMenuItemCount() == 2 && ClearDecalsMenuItemCount() <= kMenuItemsPerPage,
	"clear-decals settings must stay one page");
static const ClearDecalsMenuItem* ClearDecalsMenuItemAt(int subpage, int digit) {
	return subpage == 0 && digit >= 1 && digit <= ClearDecalsMenuItemCount()
		? &kClearDecalsMenuItems[digit - 1] : nullptr;
}

enum class WModelScaleMenuAction : unsigned char {
	ToggleEnabled,
	Si,
	Common,
};
struct WModelScaleMenuItem {
	WModelScaleMenuAction action;
	UiId labelId;
	const wchar_t* label;
};
static constexpr WModelScaleMenuItem kWModelScaleMenuItems[] = {
	{WModelScaleMenuAction::ToggleEnabled, UiId::WModelScaleToggle, L"[1] W模缩放 %s"},
	{WModelScaleMenuAction::Si, UiId::WModelScaleSi, L"[2] 特感缩放 %.2f  -/+ 调节"},
	{WModelScaleMenuAction::Common, UiId::WModelScaleCommon, L"[3] 普感缩放 %.2f  -/+ 调节"},
};
static constexpr int WModelScaleMenuItemCount() {
	return static_cast<int>(sizeof(kWModelScaleMenuItems) / sizeof(kWModelScaleMenuItems[0]));
}
static_assert(WModelScaleMenuItemCount() == 3 && WModelScaleMenuItemCount() <= kMenuItemsPerPage,
	"wmodel scale menu item count");
static const WModelScaleMenuItem* WModelScaleMenuItemAt(int subpage, int digit) {
	return subpage == 0 && digit >= 1 && digit <= WModelScaleMenuItemCount()
		? &kWModelScaleMenuItems[digit - 1] : nullptr;
}
static float WModelScaleClamp(float v) {
	if (!(v == v)) return 1.f;
	if (v < 0.10f) return 0.10f;
	if (v > 5.00f) return 5.00f;
	return v;
}
static float* WModelScaleSelectedValue() {
	switch (g_wmsMenuSel) {
	case 1: return &g_optWModelScaleSi;
	case 2: return &g_optWModelScaleCommon;
	default: return nullptr;
	}
}



bool ClientConvenienceMenuKey(int digit);

template <class Line, class Rule, class Footer, class PageNav, class OnOff, class Col, class HintColor>
void ClientConvenienceMenuPaint(Line line, Rule rule, Footer footerNav, PageNav pageNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, OnOff onoff, Col col, HintColor cHintRgb) {
	if (g_menuPage != kMenuPageClientConvenience) return;
	wchar_t buf[192]{};

swprintf_s(buf, 192, UiText(UiId::ClientConvenienceTitle, L"缺陷修复与功能便利  v%s"), SKEETO_VERSION_W);
line(10, cTitle, buf);
rule();
line(48, cHint, UiText(UiId::ClientConvenienceHint,
	L"本页功能在客户端运行，不修改服务器设置。"));
int y = 82;
const int lh = MenuDesignLineH();
for (int digit = 1; digit <= kMenuItemsPerPage; ++digit) {
	const ClientConvenienceMenuItem* item = ClientConvenienceMenuItemAt(g_menuSub, digit);
	if (!item) break;
	bool toggle = false;
	bool enabled = false;
	switch (item->action) {
	case ClientConvenienceMenuAction::OpenBotNames:
	case ClientConvenienceMenuAction::ClearDatacacheNow:
		wcsncpy_s(buf, _countof(buf), UiText(item->labelId, item->label), _TRUNCATE);
		break;
	case ClientConvenienceMenuAction::ToggleIdleFlashlight:
		toggle = true; enabled = g_optClientIdleFlashlight;
		swprintf_s(buf, 192, UiText(item->labelId, item->label), onoff(enabled));
		break;
	case ClientConvenienceMenuAction::ToggleIdleViewRestore:
		toggle = true; enabled = g_optClientIdleViewRestore;
		swprintf_s(buf, 192, UiText(item->labelId, item->label), onoff(enabled));
		break;
	case ClientConvenienceMenuAction::ToggleIdlePersonRestore:
		toggle = true; enabled = g_optClientIdlePersonRestore;
		swprintf_s(buf, 192, UiText(item->labelId, item->label), onoff(enabled));
		break;
	case ClientConvenienceMenuAction::ToggleIdleWeaponRestore:
		toggle = true; enabled = g_optClientIdleWepRestore;
		swprintf_s(buf, 192, UiText(item->labelId, item->label), onoff(enabled));
		break;
	case ClientConvenienceMenuAction::ToggleAutoClearDatacache:
		toggle = true; enabled = g_optClientAutoClearDatacache;
		swprintf_s(buf, 192, UiText(item->labelId, item->label), onoff(enabled));
		break;
	case ClientConvenienceMenuAction::OpenCfgOverride:
		swprintf_s(buf, 192, UiText(item->labelId, item->label), onoff(g_optCfgOverride));
		break;
	case ClientConvenienceMenuAction::OpenSilentSi:
		swprintf_s(buf, 192, UiText(item->labelId, item->label), onoff(g_optClientSilentSi));
		break;
	case ClientConvenienceMenuAction::OpenWModelScale:
		wcsncpy_s(buf, _countof(buf), UiText(item->labelId, item->label), _TRUNCATE);
		break;
	default:
		buf[0] = L'\0';
		break;
	}
	MenuRenumberItem(buf, _countof(buf), digit);
	line(y, toggle ? col(enabled) : cText, buf);
	y += lh;
	switch (item->action) {
	case ClientConvenienceMenuAction::ToggleIdleFlashlight:
		y = SurfWrapDesign(y, cHint, UiText(UiId::Text_83a401d1,
			L"    闲置（暂离或超时）后由电脑玩家接手。接管回来时，把你自己的手电恢复成闲置前的开关状态。"), MenuHintGap());
		y = SurfWrapDesign(y, cHint, UiText(UiId::Text_a7d8f567,
			L"    若闲置前你没有开手电，闲置期间会把手电亮度压到 0，让人机的手电也看不见，接管后立刻还原。"), MenuHintGap());
		y = SurfWrapDesign(y, RGB(255, 220, 80), UiText(UiId::Text_2d2b9054,
			L"    这里只同步本机手电状态与亮度，不改变服务器内人机的行为。"), MenuHintGap());
		break;
	case ClientConvenienceMenuAction::ToggleIdleViewRestore:
		y = SurfWrapDesign(y, cHint, UiText(UiId::Text_c9651930,
			L"    接管后将第一人称视角恢复到进入闲置前的朝向；不改变闲置期间人机行为。"), MenuHintGap());
		y = SurfWrapDesign(y, RGB(255, 220, 80), UiText(UiId::Text_ceb1cc64,
			L"    服务器人机增强的 ConVar 可能导致此功能失效，这只能由服主修复。"), MenuHintGap());
		break;
	case ClientConvenienceMenuAction::ToggleIdlePersonRestore:
		y = SurfWrapDesign(y, cHint, UiText(UiId::IdlePersonRestoreHint,
			L"    记住闲置前的第一 / 第三人称，重新接管自己的人物后恢复一次；不改变闲置期间的观战视角。"), MenuHintGap());
		break;
	case ClientConvenienceMenuAction::ToggleIdleWeaponRestore:
		y = SurfWrapDesign(y, cHint, UiText(UiId::Text_63e8d6a2,
			L"    接管后把手持武器恢复成闲置前的槽位：闲置前用主武器就切回主武器，用副武器就切回副武器。"), MenuHintGap());
		y = SurfWrapDesign(y, cHint, UiText(UiId::Text_612528b5,
			L"    不改变闲置期间人机的行为；只在你重新接管时切一次。"), MenuHintGap());
		break;
	case ClientConvenienceMenuAction::ToggleAutoClearDatacache:
		y = SurfWrapDesign(y, RGB(255, 220, 80), UiText(UiId::Text_8a849dbe,
			L"    独立监测，不要求开启内存显示 HUD。可用虚拟内存低于 300MB 或 datacache 达到当前上限的 90% 时清理未锁定缓存；可能短暂卡顿，至少间隔 10 分钟。手动指令：skeeto_clear_datacache。"), MenuHintGap());
		break;
	case ClientConvenienceMenuAction::OpenCfgOverride:
		y = SurfWrapDesign(y, cHint, UiText(UiId::Text_0aae4096,
			L"    把 cfg 放到 left4dead2/cfg/，文件名必须以 skeeto_ 开头（如 skeeto_preset1.cfg），格式与原版 cfg 相同。"), MenuHintGap());
		y = SurfWrapDesign(y, cHint, UiText(UiId::Text_2f36c54d,
			L"    相对 autoexec.cfg：启动只跑一次；这里每个新章节再 exec 当前那一套，局内可切换或绑定 skt_cfg_next。"), MenuHintGap());
		break;
	case ClientConvenienceMenuAction::OpenSilentSi:
		y = SurfWrapDesign(y, cHint, UiText(UiId::Text_a0cf0fea,
			L"    特感出生补声与可选的近距离补声设置。"), MenuHintGap());
		break;
	case ClientConvenienceMenuAction::OpenWModelScale:
		y = SurfWrapDesign(y, cHint, UiText(UiId::WModelScaleHint,
			L"    只调节特感与普感的第三人称 W 模大小；不含生还者，也不改碰撞。与持枪 V 模无关。1.00 为原大小。"), MenuHintGap());
		break;
	case ClientConvenienceMenuAction::OpenBotNames:
	case ClientConvenienceMenuAction::ClearDatacacheNow:
		break;
	default:
		break;
	}
}
MenuNoteBottom(g_menuContentBottom + MenuDesignLineH() + 10);
footerNav(); pageNav(MenuPageSubCount(g_menuPage));

}

void MenuAdjustFlashlightBrightnessForMenu(int delta);
bool ForceCvarMenuKey(int digit);
bool ForceCvarMenuAdjust(int direction);
bool WModelScaleMenuKey(int digit);
bool WModelScaleMenuAdjust(int direction);

template <class Line, class Rule, class Footer, class PageNav, class OnOff, class Col>
void ForceCvarMenuPaint(Line line, Rule rule, Footer footerNav, PageNav pageNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, COLORREF cAdjust, OnOff onoff, Col col) {
	if (g_menuPage != kMenuPageForceCvar) return;
	wchar_t buf[192]{};

swprintf_s(buf, 192, UiText(UiId::Text_3cdb5225, L"强制 Cvar 修改  v%s"), SKEETO_VERSION_W);
line(10, cTitle, buf);
rule();
line(48, cHint, UiText(UiId::Text_d906d9dd, L"仅写入客户端 Cvar；关闭后恢复启用前的值。过关时会重新应用已开启项目。"));
int y = 82;
const int lh = MenuDesignLineH();
for (int digit = 1; digit <= kMenuItemsPerPage; ++digit) {
	const ForceCvarMenuItem* item = ForceCvarMenuItemAt(g_menuSub, digit);
	if (!item) break;
	bool toggle = false;
	bool enabled = false;
	COLORREF rowColor = cText;
	switch (item->action) {
	case ForceCvarMenuAction::ToggleNoGroundCorpses:
		toggle = true; enabled = g_optClientNoGroundCorpses;
		swprintf_s(buf, 192, UiText(item->labelId, item->label), onoff(enabled)); break;
	case ForceCvarMenuAction::ToggleDirectorHud:
		toggle = true; enabled = g_optClientDirectorHud;
		swprintf_s(buf, 192, UiText(item->labelId, item->label), onoff(enabled));
		break;
	case ForceCvarMenuAction::ToggleFog:
		toggle = true; enabled = g_optClientForceFog;
		swprintf_s(buf, 192, UiText(item->labelId, item->label), onoff(enabled));
		break;
	case ForceCvarMenuAction::ToggleFarZ:
		toggle = true; enabled = g_optClientForceFarZ;
		swprintf_s(buf, 192, UiText(item->labelId, item->label), onoff(enabled));
		break;
	case ForceCvarMenuAction::ToggleFlashlight:
		toggle = true; enabled = g_optClientForceFlashlight;
		swprintf_s(buf, 192, UiText(item->labelId, item->label), onoff(enabled));
		break;
	case ForceCvarMenuAction::ResetFlashlightBrightness:
		swprintf_s(buf, 192, UiText(item->labelId, item->label), (double)g_clientFlashlightBrightnessQ * 0.25);
		rowColor = MenuAdjustLabel(buf, _countof(buf), false, cAdjust);
		break;
	case ForceCvarMenuAction::ToggleNoModelDecals:
		toggle = true; enabled = g_optClientNoModelDecals;
		swprintf_s(buf, 192, UiText(item->labelId, item->label), onoff(enabled));
		break;
	case ForceCvarMenuAction::OpenColorCorrection:
		wcsncpy_s(buf, _countof(buf), UiText(item->labelId, item->label), _TRUNCATE);
		break;
	case ForceCvarMenuAction::ToggleWeather:
		toggle = true; enabled = g_optClientDisableWeather;
		swprintf_s(buf, 192, UiText(item->labelId, item->label), onoff(enabled));
		break;
	case ForceCvarMenuAction::ToggleFullbright:
		toggle = true; enabled = g_optClientFullbright;
		swprintf_s(buf, 192, UiText(item->labelId, item->label), onoff(enabled));
		break;
	default:
		buf[0] = L'\0';
		break;
	}
	MenuRenumberItem(buf, _countof(buf), digit);
	line(y, toggle ? col(enabled) : rowColor, buf);
	y += lh;
	y = SurfWrapDesign(y, item->action == ForceCvarMenuAction::ResetFlashlightBrightness ? cAdjust : cHint,
		UiText(item->hintId, item->hint), MenuHintGap());
}
footerNav(); pageNav(MenuPageSubCount(g_menuPage));

}

template <class Line, class Rule, class Footer, class OnOff, class Col>
void WModelScaleMenuPaint(Line line, Rule rule, Footer footerNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, COLORREF cMuted, COLORREF cAdjust, OnOff onoff, Col col) {
	if (g_menuPage != kMenuPageWModelScale) return;
	wchar_t buf[192]{};

line(10, cTitle, UiText(UiId::WModelScaleTitle, L"W模缩放")); rule();
int y = 52;
const int lh = MenuDesignLineH();
y = SurfWrapDesign(y, cHint, UiText(UiId::WModelScaleHint,
	L"    只调节特感与普感的第三人称 W 模大小；不含生还者，也不改碰撞。与持枪 V 模无关。1.00 为原大小。"), MenuHintGap());
y = SurfWrapDesign(y, RGB(255, 220, 80), UiText(UiId::WModelScaleHostHint,
	L"    普感与 AI 特感：骨骼构建时等比缩放（字段保持 1，避免模组局部拉伸）。玩家特感：写客户端 m_flModelScale + RecvProxy。不碰 V 模、生还者与碰撞盒。"), MenuHintGap());
y += 6;
for (int i = 0; i < WModelScaleMenuItemCount(); ++i) {
	const WModelScaleMenuItem& item = kWModelScaleMenuItems[i];
	const int digit = i + 1;
	COLORREF color = cText;
	switch (item.action) {
	case WModelScaleMenuAction::ToggleEnabled:
		swprintf_s(buf, 192, UiText(item.labelId, item.label), onoff(g_optWModelScale));
		color = col(g_optWModelScale);
		break;
	case WModelScaleMenuAction::Si:
		swprintf_s(buf, 192, UiText(item.labelId, item.label), g_optWModelScaleSi);
		color = (g_wmsMenuSel == 1) ? cAdjust : cText;
		break;
	case WModelScaleMenuAction::Common:
		swprintf_s(buf, 192, UiText(item.labelId, item.label), g_optWModelScaleCommon);
		color = (g_wmsMenuSel == 2) ? cAdjust : cText;
		break;
	default:
		buf[0] = L'\0';
		color = cMuted;
		break;
	}
	MenuRenumberItem(buf, _countof(buf), digit);
	line(y, color, buf); y += lh;
}
footerNav();

}
