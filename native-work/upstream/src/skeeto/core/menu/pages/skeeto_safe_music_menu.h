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

#include "clientux/music/skeeto_safe_music.h"
inline int SafeMusicTrackIndexAt(int subpage, int digit) {
	if (subpage < 0 || digit < 1 || digit > kMenuItemsPerPage) return -1;
	const int index = subpage * kMenuItemsPerPage + digit - 1;
	return index >= 0 && index < SafeMusicCatalogEntryCount() ? index : -1;
}

struct SafeMusicMenuItem { SafeMusicMenuAction action; };
static constexpr SafeMusicMenuItem kSafeMusicMenuItems[] = {
	{SafeMusicMenuAction::ToggleEnabled}, {SafeMusicMenuAction::ToggleRandom},
	{SafeMusicMenuAction::OpenTrackList}, {SafeMusicMenuAction::AdjustVolume},
	{SafeMusicMenuAction::CycleVolumeStep}, {SafeMusicMenuAction::RescanTracks},
	{SafeMusicMenuAction::Preview}, {SafeMusicMenuAction::Stop},
};
static_assert(_countof(kSafeMusicMenuItems) == 8 && _countof(kSafeMusicMenuItems) <= kMenuItemsPerPage,
	"safe music settings must stay within one numbered page");



bool SafeMusicMenuKey(int digit);
bool SafeMusicMenuAdjust(int direction);

template <class Line, class Rule, class Footer, class OnOff, class Col>
void SafeMusicMenuPaint(Line line, Rule rule, Footer footerNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, COLORREF cMuted, OnOff onoff, Col col, COLORREF cAdjust) {
	if (g_menuPage != kMenuPageSafeMusic && g_menuPage != kMenuPageSafeMusicList) return;
	wchar_t buf[192]{};

swprintf_s(buf, 192, UiText(UiId::SafeMusicTitle, L"安全屋结算音乐  v%s"), SKEETO_VERSION_W);
line(10, cTitle, buf); rule();
int y = 48;
const int lh = MenuDesignLineH();
wchar_t selected[256]{};
const char* selectedName = SafeMusicSelectedTrack()[0] ? SafeMusicSelectedTrack()
	: SafeMusicCatalog().count ? SafeMusicCatalog().names[0] : "";
MultiByteToWideChar(CP_UTF8, 0, selectedName, -1, selected, 256);
swprintf_s(buf, 192, UiText(UiId::SafeMusicCurrent, L"当前选中：%.120s"),
	selected[0] ? selected : UiText(UiId::SafeMusicFirstTrack, L"列表第一首"));
line(y, cHint, buf); y += lh;
if (g_menuPage == kMenuPageSafeMusic) {
	for (int i = 0; i < SinglePageMenuItemCount(kSafeMusicMenuItems); ++i) {
		const int digit = i + 1;
		COLORREF rowColor = cText;
		switch (kSafeMusicMenuItems[i].action) {
		case SafeMusicMenuAction::ToggleEnabled:
			swprintf_s(buf, 192, UiText(UiId::SafeMusicEnabled, L"[1] 自定义结算音乐 %s"), onoff(SafeMusicOptions().enabled));
			rowColor = col(SafeMusicOptions().enabled);
			break;
		case SafeMusicMenuAction::ToggleRandom:
			swprintf_s(buf, 192, UiText(UiId::SafeMusicMode, L"[2] 播放模式 【%s】"),
				SafeMusicOptions().random ? UiText(UiId::SafeMusicRandom, L"随机") : UiText(UiId::SafeMusicFixed, L"固定"));
			break;
		case SafeMusicMenuAction::OpenTrackList:
			swprintf_s(buf, 192, UiText(UiId::SafeMusicListEntry, L"[3] 音乐列表（%d 首）【进入设置】"), SafeMusicCatalog().count);
			break;
		case SafeMusicMenuAction::AdjustVolume:
			swprintf_s(buf, 192, UiText(UiId::SafeMusicVolume, L"[4] 独立音量 【%d%%】 - / + 调节"), SafeMusicOptions().volume);
			rowColor = cAdjust;
			break;
		case SafeMusicMenuAction::CycleVolumeStep:
			swprintf_s(buf, 192, UiText(UiId::SafeMusicStep, L"[5] 音量步进 【%d%%】（1 / 5 / 10 / 20）"), SafeMusicOptions().volumeStep);
			break;
		case SafeMusicMenuAction::RescanTracks:
			wcsncpy_s(buf, _countof(buf), UiText(UiId::SafeMusicReload, L"[6] 重新扫描音乐目录"), _TRUNCATE);
			break;
		case SafeMusicMenuAction::Preview:
			wcsncpy_s(buf, _countof(buf), UiText(UiId::SafeMusicPreview, L"[7] 试听当前模式"), _TRUNCATE);
			break;
		case SafeMusicMenuAction::Stop:
			wcsncpy_s(buf, _countof(buf), UiText(UiId::SafeMusicStop, L"[8] 停止播放"), _TRUNCATE);
			break;
		default:
			buf[0] = L'\0';
			break;
		}
		MenuRenumberItem(buf, _countof(buf), digit);
		line(y, rowColor, buf); y += lh;
	}
	y = SurfWrapDesign(y, cHint, UiText(UiId::SafeMusicFolderHint,
		L"读取 sound/skeeto/safe/ 内 WAV、MP3，支持松散文件及已挂载 VPK。支持固定或随机播放；随机模式使用全部列表。关闭功能仍可在本页试听。"), MenuHintGap());
	y = SurfWrapDesign(y, cHint, UiText(UiId::SafeMusicBehaviorHint,
		L"独立调节音量，不受游戏音乐音量和分类音量总开关影响。只替换安全屋过关音乐；未准备好时保留原声。"), MenuHintGap());
	if (SafeMusicCatalog().failed) line(y, cMuted, UiText(UiId::SafeMusicScanFailed, L"目录不可用；请放入文件后重新扫描。"));
	else if (!SafeMusicCatalog().count) line(y, cMuted, UiText(UiId::SafeMusicEmpty, L"没有可播放的音乐。"));
	else if (SafeMusicCatalog().truncated) line(y, cHint, UiText(UiId::SafeMusicTruncated, L"列表最多显示 128 首。"));
} else {
	const int pages = MenuPageSubCount(kMenuPageSafeMusicList);
	if (g_menuSub >= pages) g_menuSub = pages - 1;
	for (int row = 0; row < kMenuItemsPerPage; ++row) {
		const int index = SafeMusicTrackIndexAt(g_menuSub, row + 1);
		if (index < 0) break;
		wchar_t name[256]{};
		MultiByteToWideChar(CP_UTF8, 0, SafeMusicCatalog().names[index], -1, name, 256);
		swprintf_s(buf, 192, UiText(UiId::SafeMusicTrackRow, L"[%d] %.130s %s"), row + 1, name,
			!strcmp(SafeMusicCatalog().names[index], selectedName)
				? UiText(UiId::SafeMusicSelectedMark, L"【选中】") : L"");
		line(y, cText, buf); y += lh;
	}
	swprintf_s(buf, 192, UiText(UiId::SafeMusicPager, L"第 %d / %d 页；← / → 翻页，数字选中"), g_menuSub + 1, pages);
	line(y, cHint, buf);
}
footerNav();

}
