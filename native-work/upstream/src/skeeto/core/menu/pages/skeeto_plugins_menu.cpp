#include "menu/pages/skeeto_plugins_menu.h"
#include "settings/skeeto_settings_save_schedule.h"
#include "bus/skeeto_host.h"

unsigned g_pluginMenuSlot = 0;
unsigned g_pluginMenuDepth = 0;
int g_pluginMenuSelection = -1;
int g_pluginMenuRestoreSub = -1;

namespace {

struct PluginMenuFrame {
	uint32_t page;
	int sub, selection;
};
PluginMenuFrame g_pluginMenuStack[skplugins::kMaxDepth]{};
bool g_pluginMenuEnglish = false;

void PluginMenuEnter(unsigned slot) {
	g_pluginMenuSlot = slot;
	g_pluginMenuDepth = 0;
	g_pluginMenuSelection = -1;
	g_pluginMenuRestoreSub = -1;
	g_menuPage = kMenuPagePluginPage;
	g_menuSub = 0;
	skplugins::RequestPage(slot, 0);
	MenuMarkDirty();
}

} // namespace

bool PluginMenuRefresh() {
	if (g_menuPage != kMenuPagePluginPage) return false;
	const uint32_t page = PluginMenuSnapshotReady() ? skplugins::CurrentPage().page_id : 0;
	return skplugins::RequestPage(g_pluginMenuSlot, page);
}

const wchar_t* PluginStateText(skplugins::State state) {
	switch (state) {
	case skplugins::State::Loaded: return UiText(UiId::PluginLoaded, L"已载入，等待初始化");
	case skplugins::State::Active: return UiText(UiId::PluginActive, L"运行中");
	case skplugins::State::LoadError: return UiText(UiId::PluginLoadError, L"装载失败（镜像或依赖）");
	case skplugins::State::EntryMissing: return UiText(UiId::PluginEntryMissing, L"已载入，缺少插件入口");
	case skplugins::State::ApiMismatch: return UiText(UiId::PluginApiMismatch, L"已载入，API 不兼容");
	case skplugins::State::DuplicateId: return UiText(UiId::PluginDuplicateId, L"已载入，插件 ID 重复");
	case skplugins::State::InvalidDescriptor: return UiText(UiId::PluginInvalidDescriptor, L"已载入，描述无效");
	case skplugins::State::InitError: return UiText(UiId::PluginInitError, L"初始化失败");
	case skplugins::State::PageError: return UiText(UiId::PluginPageError, L"菜单数据或回调失败");
	case skplugins::State::ActionError: return UiText(UiId::PluginActionError, L"操作回调失败");
	}
	return L"";
}

const wchar_t* PluginMenuName(const skplugins::Plugin& plugin) {
	const auto* name = g_uiEnglish.load(std::memory_order_relaxed) ? plugin.nameEn : plugin.nameZh;
	return name[0] ? name : plugin.file;
}

bool PluginMenuSnapshotReady() {
	const auto& page = skplugins::CurrentPage();
	return page.valid && page.plugin == g_pluginMenuSlot;
}

int PluginMenuPageCount(int page) {
	const int count = page == kMenuPagePluginPlatform ? 1 + (int)skplugins::Count()
		: PluginMenuSnapshotReady() ? (int)skplugins::CurrentPage().count : 0;
	return MenuPageCountForItems(count);
}

void PluginMenuValue(const skplugins::Item& row, wchar_t (&out)[160]) {
	out[0] = 0;
	if (row.type == SKT_MENU_TOGGLE) {
		wcscpy_s(out, row.value ? UiText(UiId::Text_10ffed01, L"【开】") : UiText(UiId::Text_d50b7932, L"【关】"));
		return;
	}
	if (row.type == SKT_MENU_NUMBER) { swprintf_s(out, L"%.6g  - / +", row.value); return; }
	if (row.type == SKT_MENU_SUBMENU) { wcscpy_s(out, UiText(UiId::PluginSubmenu, L"【进入设置】")); return; }
	if (row.type == SKT_MENU_CHOICE) {
		const wchar_t* first = row.choices;
		for (unsigned i = 0; i < (unsigned)row.value; ++i) first = wcschr(first, L'|') + 1;
		const wchar_t* end = wcschr(first, L'|');
		const size_t n = end ? size_t(end - first) : wcslen(first);
		wcsncpy_s(out, first, n < 159 ? n : 159);
		return;
	}
	wcscpy_s(out, row.text);
}

void PluginMenuPaintPump(int mode) {
	if (!(mode & kPaintUiPanels) || !g_run.load(std::memory_order_relaxed) || !g_ready.load(std::memory_order_relaxed)) return;
	const bool english = g_uiEnglish.load(std::memory_order_relaxed);
	if (g_menuVisible && !g_menuParked && g_menuPage == kMenuPagePluginPage
		&& PluginMenuSnapshotReady() && g_pluginMenuEnglish != english && !skplugins::Pending())
		PluginMenuRefresh();
	skplugins::PaintPump(english);
	if (PluginMenuSnapshotReady()) g_pluginMenuEnglish = english;
	if (g_menuPage == kMenuPagePluginPage && PluginMenuSnapshotReady() && !skplugins::Pending() && g_pluginMenuRestoreSub >= 0) {
		g_menuSub = g_pluginMenuRestoreSub;
		g_pluginMenuRestoreSub = -1;
		MenuMarkDirty();
	}
	if (g_menuPage == kMenuPagePluginPage && PluginMenuSnapshotReady()) {
		const int pages = PluginMenuPageCount(kMenuPagePluginPage);
		if (g_menuSub >= pages) { g_menuSub = pages - 1; MenuMarkDirty(); }
	}
}

void PluginMenuStep(int digit) {
	if (g_menuPage == kMenuPagePluginPlatform) {
		if (digit == 0) { g_menuPage = g_menuPagePrev = 0; g_menuSub = 2; return; }
		const int index = g_menuSub * kMenuItemsPerPage + digit - 1;
		if (index == 0) {
			g_optPluginPlatform = !g_optPluginPlatform;
			RequestDeferredSettingsSave(GetTickCount() + 400);
			MenuMarkDirty();
		} else if (index > 0 && index <= (int)skplugins::Count())
			PluginMenuEnter((unsigned)index - 1);
		return;
	}
	if (digit == 0) {
		if (skplugins::Pending()) return;
		if (g_pluginMenuDepth && skplugins::At(g_pluginMenuSlot)->state != skplugins::State::Active) {
			g_pluginMenuDepth = 0;
			g_pluginMenuRestoreSub = -1;
		}
		if (g_pluginMenuDepth) {
			const auto frame = g_pluginMenuStack[g_pluginMenuDepth - 1];
			if (skplugins::RequestPage(g_pluginMenuSlot, frame.page)) {
				--g_pluginMenuDepth;
				g_menuSub = 0;
				g_pluginMenuRestoreSub = frame.sub;
				g_pluginMenuSelection = frame.selection;
			}
		} else {
			g_menuPage = g_menuPagePrev = kMenuPagePluginPlatform;
			g_menuSub = (int)(g_pluginMenuSlot + 1) / kMenuItemsPerPage;
		}
		MenuMarkDirty();
		return;
	}
	if (!PluginMenuSnapshotReady() || skplugins::Pending()) return;
	const auto& page = skplugins::CurrentPage();
	const unsigned index = g_menuSub * kMenuItemsPerPage + digit - 1;
	if (index >= page.count) return;
	const auto& item = page.items[index];
	g_pluginMenuSelection = (int)index;
	MenuMarkDirty();
	if (item.flags & SKT_MENU_DISABLED) return;
	if (item.type == SKT_MENU_SUBMENU) {
		if (g_pluginMenuDepth == skplugins::kMaxDepth) return;
		const PluginMenuFrame frame{ page.page_id, g_menuSub, g_pluginMenuSelection };
		if (skplugins::RequestPage(g_pluginMenuSlot, item.targetPage)) {
			g_pluginMenuStack[g_pluginMenuDepth++] = frame;
			g_menuSub = 0;
			g_pluginMenuSelection = -1;
		}
	} else if (item.type == SKT_MENU_ACTION)
		skplugins::RequestAction(item.id, 0);
	else if (item.type == SKT_MENU_TOGGLE)
		skplugins::RequestAction(item.id, item.value ? 0 : 1);
	else if (item.type == SKT_MENU_CHOICE)
		skplugins::RequestAction(item.id, fmod(item.value + 1, item.choice_count));
}

bool PluginHubMenuKey(int digit) {
	if (g_menuPage != kMenuPagePluginPlatform && g_menuPage != kMenuPagePluginPage) return false;
	PluginMenuStep(digit);
	return true;
}

bool PluginHubMenuAdjust(int direction) {
	if (g_menuPage != kMenuPagePluginPage) return false;
	if (!PluginMenuSnapshotReady() || skplugins::Pending() || g_pluginMenuSelection < 0
		|| g_pluginMenuSelection / kMenuItemsPerPage != g_menuSub) return false;
	const auto& page = skplugins::CurrentPage();
	if ((unsigned)g_pluginMenuSelection >= page.count) return false;
	const auto& row = page.items[g_pluginMenuSelection];
	if (row.type != SKT_MENU_NUMBER || (row.flags & SKT_MENU_DISABLED)) return false;
	const double value = fmin(row.max, fmax(row.min, row.value + direction * row.step));
	if (value != row.value) skplugins::RequestAction(row.id, value);
	return true;
}
