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

#include "clientux/music/skeeto_last_music.h"
struct LastMusicMenuItem { LastMusicMenuAction action; };
static constexpr LastMusicMenuItem kLastMusicMenuItems[] = {
	{LastMusicMenuAction::ToggleEnabled}, {LastMusicMenuAction::CycleMode},
	{LastMusicMenuAction::AdjustVolume}, {LastMusicMenuAction::CycleVolumeStep},
	{LastMusicMenuAction::RescanTrack}, {LastMusicMenuAction::ToggleAutoStop},
	{LastMusicMenuAction::ToggleNotice}, {LastMusicMenuAction::SelectNoticeSize},
	{LastMusicMenuAction::SelectNoticePosition},
};
static_assert(_countof(kLastMusicMenuItems) == 9 && _countof(kLastMusicMenuItems) <= kMenuItemsPerPage,
	"last-player music settings must stay within one numbered page");



bool LastMusicMenuKey(int digit);
bool LastMusicMenuAdjust(int direction);

template <class Line, class Rule, class Footer, class OnOff, class Col>
void LastMusicMenuPaint(Line line, Rule rule, Footer footerNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, COLORREF cMuted, OnOff onoff, Col col, COLORREF cAdjust) {
	if (g_menuPage != kMenuPageLastMusic) return;
	wchar_t buf[192]{};

const auto music = LastMusicMenuOptions();
swprintf_s(buf,192,UiText(UiId::LastMusicTitle,L"检测到场上只剩一人自动播放雨爱  v%s"),SKEETO_VERSION_W);line(10,cTitle,buf);rule();
int y=48,lh=MenuDesignLineH();
for (int i = 0; i < SinglePageMenuItemCount(kLastMusicMenuItems); ++i) {
	const int digit = i + 1;
	COLORREF rowColor = cText;
	switch (kLastMusicMenuItems[i].action) {
	case LastMusicMenuAction::ToggleEnabled:
		swprintf_s(buf, 192, UiText(UiId::LastMusicEnabled, L"[1] 自动播放雨爱 %s"), onoff(music.enabled));
		rowColor = col(music.enabled);
		break;
	case LastMusicMenuAction::CycleMode:
		swprintf_s(buf, 192, UiText(UiId::LastMusicMode, L"[2] 触发模式 【%s】"), LastMusicModeName(music.mode));
		break;
	case LastMusicMenuAction::AdjustVolume:
		swprintf_s(buf, 192, UiText(UiId::LastMusicVolume, L"[3] 独立音量 【%d%%】 - / + 调节"), music.volume);
		rowColor = cAdjust;
		break;
	case LastMusicMenuAction::CycleVolumeStep:
		swprintf_s(buf, 192, UiText(UiId::LastMusicStep, L"[4] 音量步进 【%d%%】（1 / 5 / 10 / 20）"), music.volumeStep);
		break;
	case LastMusicMenuAction::RescanTrack:
		wcsncpy_s(buf, _countof(buf), UiText(UiId::LastMusicReload, L"[5] 重新扫描指定音轨"), _TRUNCATE);
		break;
	case LastMusicMenuAction::ToggleAutoStop:
		swprintf_s(buf, 192, UiText(UiId::LastMusicAutoStop, L"[6] 条件不满足时自动停止 %s"), onoff(music.autoStop));
		rowColor = col(music.autoStop);
		break;
	case LastMusicMenuAction::ToggleNotice:
		swprintf_s(buf, 192, UiText(UiId::LastMusicNoticeRow, L"[7] 会赢吗？ %s（5 秒）"), onoff(music.notice));
		rowColor = col(music.notice);
		break;
	case LastMusicMenuAction::SelectNoticeSize:
		swprintf_s(buf, 192, UiText(UiId::LastMusicNoticeSize, L"[8] 提示大小 【%d%%】 - / + 调节"), music.noticeScale);
		rowColor = cAdjust;
		break;
	case LastMusicMenuAction::SelectNoticePosition:
		wcsncpy_s(buf, _countof(buf), UiText(UiId::LastMusicNoticePos, L"[9] 提示位置：方向键移动，Shift 加速；再按 9 重置"), _TRUNCATE);
		rowColor = music.adjustSelection == 2 ? cAdjust : cText;
		break;
	default:
		buf[0] = L'\0';
		break;
	}
	MenuRenumberItem(buf, _countof(buf), digit);
	line(y, rowColor, buf); y += lh;
}
y=SurfWrapDesign(y,cHint,UiText(UiId::LastMusicPathHint,L"音轨：sound\\skeeto\\the last man\\Rainie_Love.mp3，支持 GAME / VPK。"),MenuHintGap());
y=SurfWrapDesign(y,cHint,UiText(UiId::LastMusicBehaviorHint,L"存活包含倒地和挂边；未倒地排除这两种状态。自己模式只在剩下的是本机生还者时触发；排除本来只有一名生还者的情况。每秒检查一次，新触发只播放一遍；关闭自动停止则完整播放。独立音量不受分类音量总开关影响。"),MenuHintGap());
const int state=SkeetoLastMusicState();line(y,state<0?cMuted:cHint,UiText(state<0?UiId::LastMusicMissing:state==1?UiId::LastMusicReady:UiId::LastMusicPreparing,state<0?L"音轨不可用，请安装文件后重新扫描。":state==1?L"音轨已准备好。":L"正在准备音轨。"));
line(y+lh,cHint,UiText(UiId::LastMusicFooter,L"数字选择，0 返回"));

}
