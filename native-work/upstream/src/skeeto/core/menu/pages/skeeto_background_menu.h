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

#include "settings/skeeto_background_settings.h"
enum class BackgroundEngineMenuAction : unsigned char {
	ToggleEnabled, CycleBackground, CycleFit, AdjustVolume, ToggleRandomStart, CycleMp4Advance, ReloadList,
};
struct BackgroundEngineMenuItem { BackgroundEngineMenuAction action; };
static constexpr BackgroundEngineMenuItem kBackgroundEngineMenuItems[] = {
	{BackgroundEngineMenuAction::ToggleEnabled}, {BackgroundEngineMenuAction::CycleBackground},
	{BackgroundEngineMenuAction::CycleFit}, {BackgroundEngineMenuAction::AdjustVolume},
	{BackgroundEngineMenuAction::ToggleRandomStart}, {BackgroundEngineMenuAction::CycleMp4Advance},
	{BackgroundEngineMenuAction::ReloadList},
};
static_assert(_countof(kBackgroundEngineMenuItems) == 7 && _countof(kBackgroundEngineMenuItems) <= kMenuItemsPerPage,
	"background engine settings must stay within one numbered page");

bool BackgroundEngineMenuKey(int digit);
bool BackgroundEngineMenuAdjust(int dir);

template <class Line, class Rule, class Footer, class OnOff, class Col>
void BackgroundEngineMenuPaint(Line line, Rule rule, Footer footerNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, COLORREF cMuted, COLORREF cAdjust, OnOff onoff, Col col) {
	if (g_menuPage != kMenuPageBackgroundEngine) return;
	wchar_t buf[192]{};
	swprintf_s(buf, 192, UiText(UiId::BackgroundPageTitle, L"主菜单背景引擎  v%s"), SKEETO_VERSION_W);
line(10, cTitle, buf);
rule();
int y = 52;
const int lh = MenuDesignLineH() + 5;
y = SurfWrapDesign(y, RGB(255, 205, 55),
	UiText(UiId::BackgroundUsageHint,
		L"用法：将 PNG、JPG/JPEG、H.264 编码 MP4 或 BIK 放入 left4dead2/skeeto/backgrounds/；启用引擎后播放。新增文件按 [7] 重新扫描。MP4 播完可选循环本片、顺序下一支或随机下一支；图片与 BIK 不变。MP4 不建议用 4K：解码压力大、转换效率低，可能导致播放速度异常。"),
	MenuHintGap());
y += 4;
for (int i = 0; i < SinglePageMenuItemCount(kBackgroundEngineMenuItems); ++i) {
	const int digit = i + 1;
	COLORREF rowColor = cText;
	switch (kBackgroundEngineMenuItems[i].action) {
	case BackgroundEngineMenuAction::ToggleEnabled:
		swprintf_s(buf, 192, UiText(UiId::Text_61961eac, L"[1] 主菜单背景引擎 %s"), onoff(g_optBackgroundEngine));
		rowColor = col(g_optBackgroundEngine);
		break;
	case BackgroundEngineMenuAction::CycleBackground: {
		wchar_t bgName[112]{};
		BackgroundCurrentNameW(bgName, 112);
		swprintf_s(buf, 192, UiText(UiId::Text_8ebecea8, L"[2] 当前背景：%s"), bgName);
		rowColor = g_optBackgroundEngine ? MenuChoiceLabel(buf, _countof(buf), digit, cAdjust) : cMuted;
		break;
	}
	case BackgroundEngineMenuAction::CycleFit:
		swprintf_s(buf, 192, UiText(UiId::Text_6864bee3, L"[3] 显示方式：%s"), BackgroundFitNameW(g_backgroundFit));
		rowColor = MenuChoiceLabel(buf, _countof(buf), digit, cAdjust);
		break;
	case BackgroundEngineMenuAction::AdjustVolume:
		swprintf_s(buf, 192, UiText(UiId::Text_be5385d7, L"[4] MP4音量：%d%%"), g_backgroundVolume);
		rowColor = MenuChoiceLabel(buf, _countof(buf), digit, cAdjust);
		break;
	case BackgroundEngineMenuAction::ToggleRandomStart:
		swprintf_s(buf, 192, UiText(UiId::Text_f3ea1048, L"[5] 每次启动随机选择：%s"), onoff(g_optBackgroundRandomStart));
		rowColor = col(g_optBackgroundRandomStart);
		break;
	case BackgroundEngineMenuAction::CycleMp4Advance: {
		const wchar_t* adv = UiText(UiId::BackgroundMp4AdvanceLoop, L"循环本片");
		if (g_optBackgroundMp4Advance == SKEETO_BG_MP4_SEQUENTIAL)
			adv = UiText(UiId::BackgroundMp4AdvanceSeq, L"顺序下一支");
		else if (g_optBackgroundMp4Advance == SKEETO_BG_MP4_RANDOM)
			adv = UiText(UiId::BackgroundMp4AdvanceRandom, L"随机下一支");
		swprintf_s(buf, 192, UiText(UiId::BackgroundMp4Advance, L"[6] MP4 播完后：%s"), adv);
		rowColor = MenuChoiceLabel(buf, _countof(buf), digit, cAdjust);
		break;
	}
	case BackgroundEngineMenuAction::ReloadList:
		wcsncpy_s(buf, _countof(buf), UiText(UiId::Text_8e769f9d, L"[7] 重新扫描背景资源"), _TRUNCATE);
		break;
	default:
		buf[0] = L'\0';
		rowColor = cMuted;
		break;
	}
	MenuRenumberItem(buf, _countof(buf), digit);
	line(y, rowColor, buf);
	y += lh;
}
y += 4;
if (!g_optBackgroundEngine)
	y = SurfWrapDesign(y, RGB(255, 205, 55),
		UiText(UiId::Text_b0a12810, L"主菜单背景关闭时不会初始化、扫描资源或创建解码线程。"), MenuHintGap());
if (g_optBackgroundEngine) {
	const wchar_t* backend = UiText(UiId::Text_f43ef3de, L"当前渲染后端：等待首个视频帧");
	COLORREF backendColor = RGB(255, 205, 55);
	if (!g_backgroundWasMenuActive && g_backgroundLastBackend == 1) {
		backend = UiText(UiId::Text_ad097a84, L"进入地图后已暂停（上次主菜单：Source Surface）");
		backendColor = cMuted;
	} else if (!g_backgroundWasMenuActive && g_backgroundLastBackend == 3) {
		backend = UiText(UiId::Text_6fe4b24d, L"进入地图后已暂停（上次主菜单：游戏原生BIK）");
		backendColor = cMuted;
	} else if (g_backgroundUsingBik || g_backgroundLastBackend == 3) {
		backend = UiText(UiId::Text_6cd37d39, L"当前渲染后端：游戏原生BIK视频材质");
		backendColor = RGB(80, 230, 145);
	} else if (g_backgroundLastBackend == 1) {
		backend = UiText(UiId::Text_45070a49, L"当前渲染后端：Source Surface");
	}
	y = SurfWrapDesign(y, backendColor, backend, MenuHintGap());
	const int fps10 = SkeetoBackgroundPresentedFps10();
	const int speed = SkeetoBackgroundPlaybackRatePercent();
	if (SkeetoBackgroundCurrentType() == SKEETO_BG_VIDEO_MP4
		&& (fps10 > 0 || speed > 0)) {
		swprintf_s(buf, 192, g_backgroundWasMenuActive
			? UiText(UiId::Text_be263f08, L"当前画面更新：%d.%d FPS  播放速度：%d%%  缓冲：%d/%d")
			: UiText(UiId::Text_99a073a7, L"上次主菜单：%d.%d FPS  播放速度：%d%%  缓冲：%d/%d"),
			fps10 / 10, fps10 % 10, speed, SkeetoBackgroundQueueDepth(),
			SkeetoBackgroundQueueCapacity());
		y = SurfWrapDesign(y, speed >= 95 && speed <= 105
			? RGB(80, 230, 145) : RGB(255, 205, 55), buf, MenuHintGap());
		swprintf_s(buf, 192, UiText(UiId::Text_a0e1521b, L"最近一秒最低缓冲：%d帧  缓冲耗尽：%d次"),
			SkeetoBackgroundQueueMinimum(), SkeetoBackgroundQueueUnderruns());
		y = SurfWrapDesign(y, SkeetoBackgroundQueueUnderruns() == 0
			? cMuted : RGB(255, 205, 55), buf, MenuHintGap());
	}
}
y = SurfWrapDesign(y, cMuted,
	UiText(UiId::Text_b4839be7, L"MP4按时间戳后台解码并播放音轨；BIK交给游戏原生播放器。进入地图后画面与声音全部暂停。"), MenuHintGap());
if (SkeetoBackgroundLoadFailed())
	y = SurfWrapDesign(y, RGB(255, 72, 72),
		UiText(UiId::Text_8fca4a0c, L"当前背景加载失败，已自动保留原版主菜单背景。"), MenuHintGap());
footerNav();

}
