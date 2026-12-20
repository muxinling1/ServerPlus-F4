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

#include "menu/pages/skeeto_client_convenience_menu.h"
#include "menu/pages/skeeto_crash_guard_menu_externs.h"
#include "hud/satellite/skeeto_cache_offload_hud.h"
#include "platform/skeeto_cache_offload.h"
#include "bus/skeeto_hub_menu_externs.h"
#include <atomic>

extern std::atomic_bool g_cacheOffloadReportRequested;

bool CrashGuardHubMenuKey(int digit);

template <class Line, class Rule, class Footer, class OnOff, class Col>
void CrashGuardHubMenuPaint(Line line, Rule rule, Footer footerNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, COLORREF cMuted, COLORREF cAdjust, OnOff onoff, Col col) {
	if (g_menuPage != kMenuPageCrashGuard && g_menuPage != kMenuPageClearDecals && g_menuPage != kMenuPageCacheOffload)
		return;
	wchar_t buf[192]{};
	if (g_menuPage == kMenuPageCrashGuard) {

line(10, cTitle, UiText(UiId::CrashGuardTitle, L"防闪退功能集成")); rule();
int y = 52;
y = SurfWrapDesign(y, RGB(255, 205, 55),
	UiText(UiId::CrashGuardPlatformHint, L"skeeto对l4d2常用的一些崩溃补丁做了集成，如果你已经使用了其他平台的对应功能，请不要再开启对应的选项。"), MenuHintGap());
wchar_t cache[48]{}, indices[48]{}, cacheState[160]{}, indexState[160]{};
CrashGuardMenuFormatState(g_crashGuardCacheState.load(std::memory_order_acquire),
	g_crashGuardCacheProtectionWarning.load(std::memory_order_acquire), cacheState, _countof(cacheState));
CrashGuardMenuFormatState(g_crashGuardIndexState.load(std::memory_order_acquire),
	g_crashGuardIndexProtectionWarning.load(std::memory_order_acquire), indexState, _countof(indexState));
if (g_optCrashGuardCacheMb) swprintf_s(cache, L"%d MB", g_optCrashGuardCacheMb);
else wcscpy_s(cache, UiText(UiId::CrashGuardNoChange, L"不改"));
if (g_optCrashGuardIndexCount) swprintf_s(indices, L"%d", g_optCrashGuardIndexCount);
else wcscpy_s(indices, UiText(UiId::CrashGuardNoChange, L"不改"));
const int crashGuardLh = MenuDesignLineH();
for (int digit = 1; digit <= CrashGuardMenuItemCount(); ++digit) {
	const CrashGuardMenuItem* item = CrashGuardMenuItemAt(g_menuSub, digit);
	if (!item) break;
	switch (item->action) {
	case CrashGuardMenuAction::CycleCacheLimit:
		swprintf_s(buf, 192, UiText(item->labelId, item->label), cache);
		MenuRenumberItem(buf, _countof(buf), digit);
		line(y, cText, buf); y += crashGuardLh + 6;
		y = SurfWrapDesign(y, cHint, UiText(UiId::CrashGuardCachePlatformHint,
			L"即类似于Left4Neko平台的Datacache上限解禁。"), MenuHintGap());
		y = SurfWrapDesign(y, cHint, UiText(UiId::CrashGuardCacheDetails,
			L"默认不改，切换后须重启游戏。内存 HUD 可核验上限；不会预分配内存。"), MenuHintGap());
		swprintf_s(buf, 192, UiText(UiId::CrashGuardCacheState, L"本次启动 Datacache: %s"), cacheState);
		y = SurfWrapDesign(y, cMuted, buf, MenuHintGap());
		y += 12;
		break;
	case CrashGuardMenuAction::CycleIndexBuffer:
		swprintf_s(buf, 192, UiText(item->labelId, item->label), indices);
		MenuRenumberItem(buf, _countof(buf), digit);
		line(y, cText, buf); y += crashGuardLh + 6;
		y = SurfWrapDesign(y, cHint, UiText(UiId::CrashGuardIndexPlatformHint,
			L"即类似于Left4Neko/Necola/L4D2Fix平台的顶点上限解禁。"), MenuHintGap());
		y = SurfWrapDesign(y, cHint, UiText(UiId::CrashGuardIndexDetectHint,
			L"实际容量检测: skeeto_crashguard_status"), MenuHintGap());
		y = SurfWrapDesign(y, cHint, UiText(UiId::CrashGuardIndexDetails,
			L"默认不改，切换后须重启游戏。65535 对齐为 65536；画面异常请降档。"), MenuHintGap());
		swprintf_s(buf, 192, UiText(UiId::CrashGuardIndexState, L"本次启动索引缓冲: %s"), indexState);
		y = SurfWrapDesign(y, cMuted, buf, MenuHintGap());
		y += 12;
		break;
	case CrashGuardMenuAction::OpenCacheOffload:
		wcsncpy_s(buf, _countof(buf), UiText(item->labelId, item->label), _TRUNCATE);
		MenuRenumberItem(buf, _countof(buf), digit);
		line(y, cText, buf); y += crashGuardLh + 6;
		y = SurfWrapDesign(y, cHint, UiText(UiId::CrashGuardOffloadPlatformHint,
			L"即类似于L4D2Evolved平台的缓存回收功能。"), MenuHintGap());
		y += 8;
		break;
	case CrashGuardMenuAction::ToggleNoModelDecals:
		swprintf_s(buf, 192, UiText(item->labelId, item->label), onoff(g_optClientNoModelDecals));
		MenuRenumberItem(buf, _countof(buf), digit);
		line(y, col(g_optClientNoModelDecals), buf); y += crashGuardLh + 6;
		y = SurfWrapDesign(y, cHint, UiText(UiId::Text_c57ab6e4,
			L"    防止顶点上限弹窗闪退。"), MenuHintGap());
		y += 8;
		break;
	case CrashGuardMenuAction::ToggleAutoClearDatacache:
		swprintf_s(buf, 192, UiText(item->labelId, item->label), onoff(g_optClientAutoClearDatacache));
		MenuRenumberItem(buf, _countof(buf), digit);
		line(y, col(g_optClientAutoClearDatacache), buf); y += crashGuardLh + 6;
		y = SurfWrapDesign(y, cHint, UiText(UiId::Text_8a849dbe,
			L"    独立监测，不要求开启内存显示 HUD。可用虚拟内存低于 300MB 或 datacache 达到当前上限的 90% 时清理未锁定缓存；可能短暂卡顿，至少间隔 10 分钟。手动指令：skeeto_clear_datacache。"), MenuHintGap());
		break;
	case CrashGuardMenuAction::ClearDatacacheNow:
		wcsncpy_s(buf, _countof(buf), UiText(item->labelId, item->label), _TRUNCATE);
		MenuRenumberItem(buf, _countof(buf), digit);
		line(y, cText, buf); y += crashGuardLh + 6;
		break;
	case CrashGuardMenuAction::OpenClearDecals:
		swprintf_s(buf, 192, UiText(item->labelId, item->label), onoff(g_optCrashGuardAutoClearDecals));
		MenuRenumberItem(buf, _countof(buf), digit);
		line(y, cText, buf); y += crashGuardLh + 6;
		y = SurfWrapDesign(y, cHint, UiText(UiId::CrashGuardClearDecalsEntryHint,
			L"    进入子页开关定时清理，并调节清理间隔。"), MenuHintGap());
		break;
	default:
		buf[0] = L'\0';
		break;
	}
}
footerNav();

	} else if (g_menuPage == kMenuPageClearDecals) {

line(10, cTitle, UiText(UiId::CrashGuardClearDecalsTitle, L"自动清理弹孔血迹")); rule();
int y = 52;
y = SurfWrapDesign(y, cHint, UiText(UiId::CrashGuardAutoClearDecalsHint,
	L"    周期性执行 r_cleardecals，清除世界上的弹孔和血迹；可能有一闪。与「禁止生成贴花」独立，可同时开。"), MenuHintGap());
y += 8;
const int lh = MenuDesignLineH();
for (int digit = 1; digit <= ClearDecalsMenuItemCount(); ++digit) {
	const ClearDecalsMenuItem* item = ClearDecalsMenuItemAt(g_menuSub, digit);
	if (!item) break;
	switch (item->action) {
	case ClearDecalsMenuAction::ToggleEnabled:
		swprintf_s(buf, 192, UiText(item->labelId, item->label), onoff(g_optCrashGuardAutoClearDecals));
		MenuRenumberItem(buf, _countof(buf), digit);
		line(y, col(g_optCrashGuardAutoClearDecals), buf); y += lh + 6;
		break;
	case ClearDecalsMenuAction::CycleInterval:
		swprintf_s(buf, 192, UiText(item->labelId, item->label), g_optCrashGuardClearDecalsInterval);
		MenuRenumberItem(buf, _countof(buf), digit);
		line(y, cText, buf); y += lh + 6;
		y = SurfWrapDesign(y, cHint, UiText(UiId::CrashGuardClearDecalsIntervalHint,
			L"    循环 30 / 60 / 90 / 120 秒，默认 60。"), MenuHintGap());
		break;
	default:
		break;
	}
}
footerNav();

	} else if (g_menuPage == kMenuPageCacheOffload) {

line(10,cTitle,UiText(UiId::CacheOffloadTitle,L"缓存搬运")); rule();
int y=52;
y=SurfWrapDesign(y,RGB(255,205,55),UiText(UiId::CrashGuardPlatformHint,L"skeeto对l4d2常用的一些崩溃补丁做了集成，如果你已经使用了其他平台的对应功能，请不要再开启对应的选项。"),MenuHintGap());
swprintf_s(buf,192,UiText(UiId::CacheOffloadToggle,L"[1] 缓存搬运 %s"),onoff(g_optCacheOffload));
line(y,col(g_optCacheOffload),buf);y+=MenuDesignLineH()+4;
y=SurfWrapDesign(y,RGB(255,205,55),UiText(UiId::CacheOffloadRestart,L"默认关闭，改开关后须完全退出并重启游戏。"),MenuHintGap());
y=SurfWrapDesign(y,cHint,UiText(UiId::CacheOffloadDescription,L"将部分闲置模型顶点、大动画块和完整声音缓存外置，访问时取回；小动画池、锁定项等仍留在游戏，不保证节省数百 MB。"),MenuHintGap());
const auto s=skeeto_cache::ReadSnapshot();
swprintf_s(buf,192,UiText(UiId::CacheOffloadStateRow,L"本次启动: %s"),CacheOffloadMenuStateName(s.status));
y=SurfWrapDesign(y,cMuted,buf,MenuHintGap());
swprintf_s(buf,192,UiText(UiId::CacheOffloadLiveRow,L"当前外置 %.2f MB / %u 项; 取回 %u 次"),(s.meshBytes+s.animationBytes+s.audioBytes)/1048576.0,s.coldItems,s.restores);
y=SurfWrapDesign(y,cHint,buf,MenuHintGap());y+=8;
line(y,s.status==skeeto_cache::Status::Ready||s.coldItems?cText:cMuted,s.reclaiming
	?UiText(UiId::CacheOffloadReclaimBusy,L"[2] 回收已搬运缓存 【进行中】")
	:UiText(UiId::CacheOffloadReclaim,L"[2] 回收已搬运缓存"));y+=MenuDesignLineH()+4;
y=SurfWrapDesign(y,cHint,UiText(UiId::CacheOffloadReclaimHint,L"分批清理本模块的闲置外置缓存，再访问时由游戏重载。"),MenuHintGap());y+=8;
line(y,cText,UiText(UiId::CacheOffloadStatusAction,L"[3] 输出缓存状态到控制台"));y+=MenuDesignLineH()+4;
y=SurfWrapDesign(y,cHint,UiText(UiId::CacheOffloadStatusHint,L"skeeto_cache_status 可查看各类接入、源缓存、锁定量及取回次数。"),MenuHintGap());y+=8;
swprintf_s(buf,192,UiText(UiId::CacheHudToggle,L"[4] 缓存搬运 HUD %s"),onoff(g_optCacheOffloadHud));
line(y,g_optCacheOffload?col(g_optCacheOffloadHud):cMuted,buf);y+=MenuDesignLineH()+4;
y=SurfWrapDesign(y,cHint,UiText(UiId::CacheHudToggleHint,L"默认关闭，依赖缓存搬运总开关。当前外置不等于 AV 净节省；设置页显示标为示例的演示数据。"),MenuHintGap());y+=8;
swprintf_s(buf,192,UiText(UiId::CacheHudSize,L"[5] 整体 【%d%%】  `-`/`=`  字号 【%d】  Shift+`-`/`=`"),g_cacheHudScale,g_cacheHudFont);
line(y,g_optCacheOffload?cAdjust:cMuted,buf);y+=MenuDesignLineH()+4;
y=SurfWrapDesign(y,cHint,UiText(UiId::CacheHudSizeHint,L"方向键全屏挪位置，Shift 大步。维护均/峰为最近窗口，取回峰为本次启动观测最高值；仅覆盖本模块计时范围。"),MenuHintGap());y+=8;
line(y,g_optCacheOffload?cText:cMuted,UiText(UiId::CacheHudReset,L"[6] 复位 HUD 位置（右上）"));
footerNav();

	}
}
