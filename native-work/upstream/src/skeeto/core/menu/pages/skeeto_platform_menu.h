#pragma once
#include "menu/shell/skeeto_menu_page.h"
#include "bus/skeeto_proxy_bridge.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "shared/skeeto_ui_text.h"
#include "skeeto_version.generated.h"
#if !defined(SKEETO_CLIENT_RUNTIME_MENU_IDS)
#include "menu/shell/skeeto_menu_pages.h"
#endif
#include "settings/skeeto_clientux_settings.h"
#include "settings/skeeto_listen_local_settings.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_hub_menu_externs.h"

enum class NecolaStartupMenuAction : unsigned char { ToggleAutoload };
struct NecolaStartupMenuItem { NecolaStartupMenuAction action; };
inline constexpr NecolaStartupMenuItem kNecolaStartupMenuItems[] = {
	{NecolaStartupMenuAction::ToggleAutoload},
};
static_assert(_countof(kNecolaStartupMenuItems) == 1 && _countof(kNecolaStartupMenuItems) <= kMenuItemsPerPage,
	"necola startup settings must stay within one numbered page");

struct ClientBackItemMenuItem {
	const char* key;
	UiId labelId;
	const wchar_t* label;
};
inline constexpr ClientBackItemMenuItem kClientBackItemMenuItems[] = {
	{"client_hide_back_items", UiId::HideBackMaster, L"[1] 隐藏背部物品总开关 %s"},
	{"client_hide_back_medicine", UiId::HideBackMedicine, L"[2] 隐藏药品（药丸 / 针） %s"},
	{"client_hide_back_medical", UiId::HideBackMedical, L"[3] 隐藏医疗包 / 电击器 %s"},
	{"client_hide_back_throwables", UiId::HideBackThrowables, L"[4] 隐藏投掷物 %s"},
	{"client_hide_back_tongue", UiId::HideBackTongue, L"[5] 隐藏 Smoker 舌头挂件 %s"},
};
inline constexpr int ClientBackItemMenuItemCount() {
	return (int)(sizeof(kClientBackItemMenuItems) / sizeof(kClientBackItemMenuItems[0]));
}
static_assert(ClientBackItemMenuItemCount() == (int)ClientBackItemCategory::Count + 1
	&& ClientBackItemMenuItemCount() <= kMenuItemsPerPage, "back-item settings must fit one page");

inline bool& ClientUxBackItemSetting(int item) {
	return item == 0 ? g_optClientHideBackItems : g_optClientBackItemHidden[item - 1];
}

extern bool g_clientAddonFailed;

bool PlatformMenuKey(int digit);

template <class Line, class Rule, class Footer, class OnOff, class Col>
void BackItemsMenuPaint(Line line, Rule rule, Footer footerNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, COLORREF cMuted, OnOff onoff, Col col) {
	if (g_menuPage != kMenuPageBackItems) return;
	wchar_t buf[192]{};
	swprintf_s(buf, 192, UiText(UiId::HideBackTitle, L"隐藏角色挂载模型  v%s"), SKEETO_VERSION_W);
	line(10, cTitle, buf); rule();
	int y = SurfWrapDesign(48, cHint, UiText(UiId::HideBackItemsHint,
		L"总开关关闭时保留原版显示。分类项开启表示隐藏该类挂载模型；手持和地面模型仍保留。"), MenuHintGap());
	y += 4;
	const int lh = MenuDesignLineH();
	for (int i = 0; i < ClientBackItemMenuItemCount(); ++i) {
		const auto& item = kClientBackItemMenuItems[i];
		swprintf_s(buf, 192, UiText(item.labelId, item.label), onoff(ClientUxBackItemSetting(i)));
		MenuRenumberItem(buf, _countof(buf), i + 1);
		line(y, col(ClientUxBackItemSetting(i)), buf); y += lh;
	}
	y = SurfWrapDesign(y, cHint, UiText(UiId::HideBackTongueHint,
		L"Smoker拉人之后缠在生还身上的舌头模型"), MenuHintGap());
	if (g_clientAddonFailed)
		y = SurfWrapDesign(y, cMuted, UiText(UiId::HideBackItemsUnavailable,
			L"    挂载模型接口不可用，当前保持原版显示。"), MenuHintGap());
	footerNav();
}

template <class Line, class Rule, class Footer, class OnOff, class Col>
void NecolaStartupMenuPaint(Line line, Rule rule, Footer footerNav,
	COLORREF cTitle, OnOff onoff, Col col) {
	if (g_menuPage != kMenuPageNecolaStartup) return;
	wchar_t buf[192]{};
	line(10, cTitle, UiText(UiId::NecolaStartupTitle, L"Necola 启动联动")); rule();
	int y = 48;
	for (int i = 0; i < SinglePageMenuItemCount(kNecolaStartupMenuItems); ++i) {
		switch (kNecolaStartupMenuItems[i].action) {
		case NecolaStartupMenuAction::ToggleAutoload:
			swprintf_s(buf, _countof(buf), UiText(UiId::NecolaStartupToggle, L"[1] 启动时自动加载 Necola %s"), onoff(g_optNecolaAutoload));
			line(y, col(g_optNecolaAutoload), buf);
			break;
		default:
			buf[0] = L'\0';
			break;
		}
		y += MenuDesignLineH();
	}
	y += MenuHintGap();
	const COLORREF yellow = RGB(255, 220, 80);
	y = SurfWrapDesign(y, yellow, UiText(UiId::NecolaStartupPurpose,
		L"默认开启。已安装原生 Necola 时，Skeeto 可在正常启动游戏时带着它一起加载，让 Necola 平台从 Steam 等方式启动时也能正常生效，无需专门在 kpatch.ini 中配置启动项，也无需另用 Necola 启动器。"), MenuHintGap());
	y = SurfWrapDesign(y, yellow, UiText(UiId::NecolaStartupRequirement,
		L"Skeeto 不自带 Necola。只识别游戏根目录中的原生 Necola 核心；已被其他方式加载时直接复用，不再主动加载另一份。Necola 仍使用自己的配置与菜单。"), MenuHintGap());
	y = SurfWrapDesign(y, yellow, UiText(UiId::NecolaStartupRestart,
		L"修改在下次启动游戏时生效。关闭只阻止 Skeeto 主动加载，不会卸载已运行的 Necola，也不阻止其他启动器加载它。"), MenuHintGap());
	y = SurfWrapDesign(y, yellow, UiText(UiId::NecolaStartupLaunch,
		L"启动项 -skeeto_necola 0/1 只覆盖本次启动，不修改这里保存的开关。"), MenuHintGap());
	y = SurfWrapDesign(y, yellow, UiText(UiId::NecolaStartupOrigin,
		L"考虑到 Skeeto 与 Necola 的渊源，特意保留这项联动，主要是为了给 Necola 用户带来便利。"), MenuHintGap());
	footerNav();
}