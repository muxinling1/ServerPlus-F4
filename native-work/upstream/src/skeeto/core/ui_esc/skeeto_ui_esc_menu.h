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

#include "settings/skeeto_escmenu_settings.h"
#include "ui_esc/skeeto_escui_editor.h"
struct EscUiSetupItem { UiId label;const wchar_t* chinese;EscUiSetupAction action; };
static constexpr EscUiSetupItem kEscUiSetupItems[]={
    {UiId::EscUiEnabled,L"[1] 自定义 ESC 菜单 %s",EscUiSetupAction::Enabled},
    {UiId::EscUiAccent,L"[2] 悬停边框颜色：%s",EscUiSetupAction::Accent},
    {UiId::EscUiBackdrop,L"[3] 背景压暗 [%d%%]",EscUiSetupAction::Backdrop},
    {UiId::EscUiTitleFont,L"[4] 标题字号 [%d]",EscUiSetupAction::TitleFont},
    {UiId::EscUiBodyFont,L"[5] 按钮字号 [%d]",EscUiSetupAction::BodyFont},
    {UiId::EscUiEdit,L"[6] 编辑 ESC 布局",EscUiSetupAction::Edit},
    {UiId::EscUiShow,L"[7] 返回自定义 ESC 菜单",EscUiSetupAction::Show},
    {UiId::EscUiUseNative,L"[8] 本次使用原生 ESC 菜单",EscUiSetupAction::Native},
    {UiId::EscUiCvarRemember,L"[9] 会话钉跨启动记忆 %s",EscUiSetupAction::Remember},
    {UiId::EscUiCvarClear,L"[1] 清除已记忆的会话钉",EscUiSetupAction::Clear},
};
static_assert(_countof(kEscUiSetupItems)==10,"ESC settings page count");



void SktCvarEnsureLoaded();
void SktCvarClearPins();
extern bool g_sktCvarPinsLoaded;
extern DWORD g_sktCvarSaveAt;

bool EscUiSetupMenuKey(int digit);

template <class Line, class Rule, class Footer, class PageNav, class OnOff, class Col>
void EscUiSetupMenuPaint(Line line, Rule rule, Footer footerNav, PageNav pageNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, COLORREF cMuted, OnOff onoff, Col col) {
	if (g_menuPage != kMenuPageEscMenuUi) return;

line(10,cTitle,UiText(UiId::EscUiSetupTitle,L"自定义 ESC 菜单 UI"));rule();
const bool inGame=g_paintInGame.load(std::memory_order_relaxed)&&!g_paintLoading.load(std::memory_order_relaxed);
const auto appearance=EscUiSetupAppearance();
const int escPages=MenuPageCountForItems((int)_countof(kEscUiSetupItems));
int y=52;
for(int digit=1;digit<=kMenuItemsPerPage;++digit){
    const int index=g_menuSub*kMenuItemsPerPage+digit-1;
    if(index<0||index>=(int)_countof(kEscUiSetupItems))break;
    const auto& item=kEscUiSetupItems[index];wchar_t text[192]{};COLORREF color=cText;
    switch(item.action){
    case EscUiSetupAction::Enabled:swprintf_s(text,UiText(item.label,item.chinese),onoff(EscUiEnabled()));color=col(EscUiEnabled());break;
    case EscUiSetupAction::Accent:swprintf_s(text,UiText(item.label,item.chinese),EscUiAccentLabel(appearance.accent));break;
    case EscUiSetupAction::Backdrop:swprintf_s(text,UiText(item.label,item.chinese),appearance.backdrop);break;
    case EscUiSetupAction::TitleFont:swprintf_s(text,UiText(item.label,item.chinese),appearance.titlePx);break;
    case EscUiSetupAction::BodyFont:swprintf_s(text,UiText(item.label,item.chinese),appearance.bodyPx);break;
    case EscUiSetupAction::Remember:swprintf_s(text,UiText(item.label,item.chinese),onoff(g_optSktCvarRemember));color=col(g_optSktCvarRemember);break;
    default:wcsncpy_s(text,UiText(item.label,item.chinese),_TRUNCATE);break;
    }
    const bool layout=item.action==EscUiSetupAction::Edit||item.action==EscUiSetupAction::Show||item.action==EscUiSetupAction::Native;
    if(layout&&(!inGame||(item.action!=EscUiSetupAction::Native&&!EscUiEnabled())))color=cMuted;
    MenuRenumberItem(text,_countof(text),digit);
    line(y,color,text);y+=30;
    if(item.action==EscUiSetupAction::Remember)
        y=SurfWrapDesign(y,cHint,UiText(UiId::EscUiCvarRememberHint,L"    会话滑块和 skt_cvar 退出游戏再进仍按上次的值钉回。进禁 MOD 服仍会暂停。预设是另外保存的命名快照。"),MenuHintGap());
}
line(y+8,cHint,UiText(UiId::EscUiSetupHint,L"游戏内按 ESC 打开；进入地图后可编辑布局。原生设置和确认窗口保留。"));
line(y+40,cHint,EscUiStatusText());
pageNav(escPages);
footerNav();

}
