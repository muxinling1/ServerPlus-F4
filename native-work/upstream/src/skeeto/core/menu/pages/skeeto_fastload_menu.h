#pragma once
#include "settings/skeeto_fast_load_settings.h"
#include "menu/shell/skeeto_menu_page.h"
#include "bus/skeeto_proxy_bridge.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "shared/skeeto_ui_text.h"
#if !defined(SKEETO_CLIENT_RUNTIME_MENU_IDS)
#include "menu/shell/skeeto_menu_pages.h"
#endif
#include <atomic>

#include "clientux/loading/skeeto_fastload_game_pump.h"

enum class FastLoadMenuAction { Toggle, Report, Reset, OpenExperiments };
struct FastLoadMenuItem {
    UiId label; const wchar_t* chinese;
    UiId hint; const wchar_t* chineseHint;
    bool* value; FastLoadMenuAction action;
};
static constexpr FastLoadMenuItem kFastLoadMenuItems[] = {
    {UiId::FastLoadEnabled, L"[1] 总开关 %s", UiId::FastLoadMasterHint,
     L"总开关开启后，仅已开启的分项生效。模型网格和碰撞异步默认开启，模型动画异步默认关闭。加载计时不依赖总开关，默认开启。", &g_fastLoadSettings.enabled, FastLoadMenuAction::Toggle},
    {UiId::FastLoadPaths, L"[2] 重复路径拆分复用 %s", UiId::FastLoadPathsHint,
     L"加载时反复把资源路径拆成目录、文件名和扩展名。只保存最近一次输入及拆分结果，完全相同时复用；不跳过资源加载，不缓存资源或 VPK 内容。历史单次约 1300 万次处理中，约 1299 万次复用，原生拆分约 1.53 万次。重复越多越可能受益，并非固定提速保证。", &g_fastLoadSettings.pathReuse, FastLoadMenuAction::Toggle},
    {UiId::FastLoadVpk, L"[3] 跳过连续无关 VPK 包 %s", UiId::FastLoadVpkHint,
     L"目录摘要、命中/未命中判断和连续跳过作为整体启停：排除不可能包含目标的 VPK，一次越过连续无关包；保留原有查找顺序和原生文件确认，不合包、不缓存文件内容。", &g_fastLoadSettings.vpkSkip, FastLoadMenuAction::Toggle},
    {UiId::FastLoadAsyncMesh, L"[4] 模型网格异步加载 %s", UiId::FastLoadAsyncMeshHint,
     L"加载时异步读取模型网格，结束前等完已提交任务并恢复原来的设置。依赖总开关，默认开启。", &g_fastLoadSettings.asyncMesh, FastLoadMenuAction::Toggle},
    {UiId::FastLoadAsyncCollide, L"[5] 碰撞模型异步加载 %s", UiId::FastLoadAsyncCollideHint,
     L"加载时异步读取碰撞模型，结束前等完已提交任务并恢复原来的设置。依赖总开关，默认开启。", &g_fastLoadSettings.asyncCollide, FastLoadMenuAction::Toggle},
    {UiId::FastLoadBackground, L"[6] 跳过加载时的失焦等待 %s", UiId::FastLoadBackgroundHint,
     L"仅在加载且游戏失去焦点时跳过引擎休眠；前台加载通常不受益，加载结束或关闭后恢复原有等待。", &g_fastLoadSettings.wait, FastLoadMenuAction::Toggle},
    {UiId::FastLoadEarlyView, L"[7] 提前显示游戏画面 %s", UiId::FastLoadEarlyViewHint,
     L"客户端原生准备结束后，在服务器仍等人或冻结队伍时先显示场景；不提前解冻、不缩短服务器等待，不代表更早可以操作。等待期间视角可能尚未就位。适用于远端服的客户端机制，服务器插件及特殊模式仍需实测。", &g_fastLoadSettings.earlyView, FastLoadMenuAction::Toggle},
    {UiId::FastLoadLocalReady, L"[8] 取消本地开局固定等待 %s", UiId::FastLoadLocalReadyHint,
     L"仅自己单人或开房有效，影响全房开局：服务器确认可以开局后，取消额外固定 3 秒倒计时。仍等待队友或原生超时，不跳过资源准备；远端服务器无效。", &g_fastLoadSettings.localReady, FastLoadMenuAction::Toggle},
    {UiId::FastLoadExperimentsEntry, L"[9] 实验性选项【进入设置】", UiId::FastLoadExperimentsHint,
     L"有效性和可靠性有待进一步证明的实验性功能，点击进入可开启选择并自行测试。", nullptr, FastLoadMenuAction::OpenExperiments},
    {UiId::FastLoadChatTime, L"[1] 加载计时 %s", UiId::FastLoadChatTimeHint,
     L"从加载画面出现到游戏画面出现，聊天框显示英文 [Skeeto] Finished loading in 和秒数。不依赖总开关，默认开启。提前显示游戏画面开启时，计到画面出现为止。\n此为程序的测量计时，可能不等同于你可感知的实际加载时间。", &g_fastLoadSettings.chatTime, FastLoadMenuAction::Toggle},
    {UiId::FastLoadDiagnostics, L"[2] 加载诊断 %s", UiId::FastLoadMeasureHint,
     L"随总开关生效，统计调用次数并抽样计时；比较净收益时关闭，避免混入诊断成本。", &g_fastLoadSettings.diag, FastLoadMenuAction::Toggle},
    {UiId::FastLoadReport, L"[3] 输出统计到控制台", UiId::FastLoadReportHint,
     L"输出当前已收集统计，不开启任何优化。", nullptr, FastLoadMenuAction::Report},
    {UiId::FastLoadReset, L"[4] 清零统计", UiId::FastLoadResetHint,
     L"只清零本模块统计，不改变机制开关。", nullptr, FastLoadMenuAction::Reset},
};
static constexpr FastLoadMenuItem kFastLoadExperimentItems[] = {
    {UiId::FastLoadAsyncAnims, L"[1] 模型动画异步加载 %s", UiId::FastLoadAsyncAnimsHint,
     L"加载时异步读取模型动画，结束前等完已提交任务并恢复原来的设置。依赖总开关，默认关闭。", &g_fastLoadSettings.asyncAnims, FastLoadMenuAction::Toggle},
    {UiId::FastLoadLessModelData, L"[2] 减少模型强制入缓存 %s", UiId::FastLoadLessModelDataHint,
     L"仅加载时取消强制把模型数据放入缓存，结束或关闭时还原。", &g_fastLoadSettings.lessModelData, FastLoadMenuAction::Toggle},
    {UiId::FastLoadLessTouch, L"[3] 减少模型预热 %s", UiId::FastLoadLessTouchHint,
     L"仅加载时取消主动触碰模型数据，结束或关闭时还原。", &g_fastLoadSettings.lessTouch, FastLoadMenuAction::Toggle},
    {UiId::FastLoadLessPreload, L"[4] 减少强制预载 %s", UiId::FastLoadLessPreloadHint,
     L"仅加载时取消客户端强制预载，必需资源仍由引擎决定，结束或关闭时还原。未证明完整净收益；模组或脚本可能改回开启，本功能不会反复强制覆盖。默认关闭。", &g_fastLoadSettings.lessPreload, FastLoadMenuAction::Toggle},
    {UiId::FastLoadLocalTransition, L"[5] 取消本地过关切图等待(Beta) %s", UiId::FastLoadLocalTransitionHint,
	 L"仅自己单人或开房有效，影响全房：把过关后、开始切图前原生额外等待 8 秒设为 0，仍由引擎正常调度切图。远端服务器需要专门的插件适配，通常无效。\n开启此功能后会造成过关加载背景黑屏，章节统计HUD可以正常显示。", &g_fastLoadSettings.localTransition, FastLoadMenuAction::Toggle},
    {UiId::FastLoadMapPacks, L"[6] 跳过非当前地图包 %s", UiId::FastLoadMapPacksHint,
     L"加载时跳过可明确识别的非当前地图/战役 VPK，保留当前战役相关分包及纯材质、模型、音效资源包。不修改或卸载模组；按独立战役互不供资源处理。默认关闭。", &g_fastLoadSettings.mapPacks, FastLoadMenuAction::Toggle},
    {UiId::FastLoadFileFilter, L"[7] 更细的文件过滤 %s", UiId::FastLoadFileFilterHint,
     L"对相邻重复资源路径，复用当前挂载代次中原生已确认的文件查找结果，跳过确定不存在的 VPK；不扫描整包建表，不缓存资源内容或打开结果，保留原生顺序和最终确认。首次查询仍有成本，效果请自行对照。VPK 实验自动使用目录候选机制；默认关闭。", &g_fastLoadSettings.fileFilter, FastLoadMenuAction::Toggle},
    {UiId::FastLoadLessTextureWarmup, L"[8] 减少纹理强制预热 %s", UiId::FastLoadLessTextureWarmupHint,
     L"仅加载时跳过将托管纹理逐个强制送入显存的预热；纹理读取、创建和正常绘制仍由引擎处理，不改原有变量。可能将部分上传开销推迟到首次看到材质时，进图后可能短暂卡顿。远端可用，效果和可靠性请自行测试；默认关闭。", &g_fastLoadSettings.lessTextureWarmup, FastLoadMenuAction::Toggle},
    {UiId::FastLoadWideDirectories, L"[9] 大量 VPK 目录加速 %s", UiId::FastLoadWideDirectoriesHint,
     L"加载时按组筛选最多 2048 个挂载包，复用最近两组目录结果。自动启用目录筛选。", &g_fastLoadSettings.wideDirectories, FastLoadMenuAction::Toggle},
    {UiId::FastLoadMissSpan, L"[1] 复用连续未命中区间 %s", UiId::FastLoadMissSpanHint,
     L"相同路径再次查找时，一次跳过已确认没有该文件的连续 VPK。自动启用文件过滤。不会把跳过的其他地图包算作文件未命中。", &g_fastLoadSettings.missSpan, FastLoadMenuAction::Toggle},
    {UiId::FastLoadReuseGraphics, L"[2] 本地复用图形资源 %s", UiId::FastLoadReuseGraphicsHint,
     L"单人或自己开房时，若同一次加载中战役、模式及挂载顺序一致，尝试省去客户端重复的粒子、材质和模型刷新。自动启用目录筛选。可能出现特效缺失、材质异常或卡顿。", &g_fastLoadSettings.reuseGraphics, FastLoadMenuAction::Toggle},
    {UiId::FastLoadKeepIndex, L"[3] 跨图复用 VPK 目录索引 %s", UiId::FastLoadKeepIndexHint,
     L"挂载包和顺序一致时沿用上次已建立的索引，未收录的包仍走原生查找，减少切图时的重复扫描。自动启用大量 VPK 目录加速。", &g_fastLoadSettings.keepIndex, FastLoadMenuAction::Toggle},
    {UiId::FastLoadReadAhead, L"[4] 本地下一章预读 %s", UiId::FastLoadReadAheadHint,
     L"单人或自己开房时，在过关事件后后台预读下一章的独立 BSP 文件，最多 24 MiB。仅支持可识别的官方战役路径，可能增加磁盘负载。", &g_fastLoadSettings.readAhead, FastLoadMenuAction::Toggle},
};
inline int FastLoadMenuPageCount(int page) {
	return page == kMenuPageFastLoadExperiments
		? MenuPageCountForItems((int)_countof(kFastLoadExperimentItems))
		: MenuPageCountForItems((int)_countof(kFastLoadMenuItems));
}

static const FastLoadMenuItem* FastLoadMenuItemAt(int sub,int digit,int page=kMenuPageFastLoad) {
    const bool experimental=page==kMenuPageFastLoadExperiments;
    const auto* items=experimental?kFastLoadExperimentItems:kFastLoadMenuItems;
    const unsigned count=experimental?_countof(kFastLoadExperimentItems):_countof(kFastLoadMenuItems);
    if(unsigned(sub)>=unsigned(MenuPageCountForItems(count)) || unsigned(digit-1)>=kMenuItemsPerPage)return nullptr;
    const unsigned index=unsigned(sub*kMenuItemsPerPage+digit-1);
    return index<count ? &items[index] : nullptr;
}





bool FastLoadMenuKey(int digit);
const wchar_t* FastLoadMenuStatusText();
bool FastLoadMenuAttachFailed();


template <class Line, class Rule, class Footer, class PageNav, class OnOff, class Col>
void FastLoadMenuPaint(Line line, Rule rule, Footer footerNav, PageNav pageNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, COLORREF cMuted, OnOff onoff, Col col) {
	if (g_menuPage != kMenuPageFastLoad && g_menuPage != kMenuPageFastLoadExperiments) return;
	wchar_t buf[192]{};

	swprintf_s(buf,192,L"%s (%d/%d)",(g_menuPage==kMenuPageFastLoadExperiments?UiText(UiId::FastLoadExperimentsTitle,L"加载实验性选项"):UiText(UiId::FastLoadTitle,L"引擎资源加载提速")),g_menuSub+1,MenuPageSubCount(g_menuPage));
line(10,cTitle,buf);rule();
int y=48;
const bool attachFailed = FastLoadMenuAttachFailed();
if (attachFailed) {
	swprintf_s(buf,192,UiText(UiId::FastLoadAttachFailed, L"接入失败，已打开的加载优化没有生效：%s"), FastLoadMenuStatusText());
	y = SurfWrapDesign(y, RGB(255, 56, 56), buf, MenuHintGap());
}
for(int digit=1;digit<=kMenuItemsPerPage;++digit) {
	const auto* row=FastLoadMenuItemAt(g_menuSub,digit,g_menuPage);if(!row)break;
	const auto& item=*row;
	if(item.action==FastLoadMenuAction::Toggle) {
		swprintf_s(buf,192,UiText(item.label,item.chinese),onoff(*item.value));
		const bool transitionLive = item.label == UiId::FastLoadLocalTransition
			&& FastLoadLocalTransitionActive();
		const bool showFailed = attachFailed && *item.value && item.label != UiId::FastLoadChatTime && !transitionLive;
		line(y, showFailed ? RGB(255, 56, 56) : col(*item.value), buf);
	} else line(y,cText,UiText(item.label,item.chinese));
	y+=MenuDesignLineH();
	y=SurfWrapDesign(y,RGB(255,220,80),UiText(item.hint,item.chineseHint),MenuHintGap());
	if(item.label==UiId::FastLoadLocalTransition)
		y=SurfWrapDesign(y,RGB(255, 56, 56),UiText(UiId::FastLoadLocalTransitionBug,
			L"此功能目前有bug，可能会造成出安全屋后异常触发加载。"),MenuHintGap());
}
swprintf_s(buf,192,UiText(UiId::FastLoadStatus,L"当前状态：%s"),FastLoadMenuStatusText());
line(y,attachFailed ? RGB(255, 56, 56) : cMuted,buf);
footerNav();pageNav(MenuPageSubCount(g_menuPage));

}
