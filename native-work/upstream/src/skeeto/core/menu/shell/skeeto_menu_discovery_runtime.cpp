#include "bus/skeeto_host.h"
#include "menu/shell/skeeto_menu_pages.h"
#include "menu/shell/skeeto_menu_discovery_host.h"
#include "menu/shell/skeeto_menu_input_runtime.h"
#include "ui_main/skeeto_mainui_services.h"
#include "menu/pages/skeeto_navigation_menu.h"
#include "menu/pages/skeeto_supply_radar_menu.h"
#include "menu/pages/skeeto_sound_volume_menu.h"
#include "view/skeeto_viewmodel_runtime.h"
#include "platform/skeeto_career.h"
#include <algorithm>

static int g_menuSearchRows = kMenuDiscoveryPerPage;
static bool g_menuSearchNewRequest = false;
skmenufind::Index<_countof(kMenuDiscoveryEntries)> g_menuSearch(kMenuDiscoveryEntries);
std::atomic_uint g_menuSearchRequest{0};
unsigned g_menuDiscoveryRevision = 0;
DWORD g_menuDiscoveryNoticeUntil = 0;
bool g_menuDiscoveryFailed = false;

void MenuDiscoveryCopyQuery(wchar_t* out, size_t cap) {
	if (!out || cap == 0) return;
	wcsncpy_s(out, cap, g_menuSearch.query, _TRUNCATE);
}

bool MenuDiscoveryPage(int page) {
	return page == kMenuPageSearch;
}
int MenuDiscoveryRows(int page) {
	(void)page;
	return g_menuSearchRows;
}
int MenuDiscoveryPageCount(int page) {
	(void)page;
	const int rows = MenuDiscoveryRows(kMenuPageSearch);
	return (std::max)(1, (g_menuSearch.count + rows - 1) / rows);
}
void MenuDiscoveryLayout() {
	if (g_menuPage != kMenuPageSearch) return;
	const int height = MenuDesignLineH();
	const int available = g_menuClientCh > 80 && g_menuScale > 0.01f
		? static_cast<int>((g_menuClientCh - 2 * kMenuMargin) / g_menuScale)
		: kMenuDesignH;
	const int header = 48 + height * 2 + 4;
	const int footer = MenuFooterReserve() + height + 20;
	const int rows = (std::max)(1, (std::min)(kMenuDiscoveryPerPage, (available - header - footer) / (3 * height + 6)));
	if (g_menuSearchRows != rows) {
		const int first = g_menuSub * g_menuSearchRows;
		g_menuSearchRows = rows;
		g_menuSub = first / rows;
		++g_menuDiscoveryRevision;
	}
}
static void MenuDiscoveryNotice(bool failed) {
	g_menuDiscoveryFailed = failed;
	g_menuDiscoveryNoticeUntil = GetTickCount() + 4000;
	MenuMarkDirty();
}
bool MenuDiscoveryRequest(bool newSearch) {
	if (g_menuSearchRequest) { MenuDiscoveryNotice(false); return false; }
	wchar_t title[96]{}; char caption[512]{};
	swprintf_s(title, L"Skeeto - %s", UiText(UiId::FindSearchTitle, L"搜索功能"));
	WideCharToMultiByte(CP_UTF8, 0, title, -1, caption, _countof(caption), nullptr, nullptr);
	const auto ticket = MainUiServicesText(g_menuSearch.query, caption, skmenufind::kQueryLimit);
	if (!ticket) { MenuDiscoveryNotice(false); return false; }
	g_menuSearchRequest = ticket;
	g_menuSearchNewRequest = newSearch;
	if (newSearch) { g_menuPage = kMenuPageSearch; g_menuSub = 0; g_menuPagePrev = g_menuPage; }
	MenuMarkDirty();
	return true;
}
void MenuDiscoveryRestore(const MenuReturnFrame& frame) {
	if (frame.parentPage == kMenuPageSearch && wcscmp(g_menuSearch.query, frame.discoveryQuery)) {
		g_menuSearch.Search(frame.discoveryQuery);
		++g_menuDiscoveryRevision;
	}
	MenuDiscoverySetAnchor(MenuDiscoveryPage(frame.parentPage) ? -1 : frame.discoveryAnchor);
}
bool MenuDiscoveryOwnsFocus(HWND foreground) {
	return MainUiServicesTextOwnsWindow(g_menuSearchRequest.load(std::memory_order_relaxed), reinterpret_cast<std::uintptr_t>(foreground));
}
void MenuDiscoveryCancelInput() {
	MainUiServicesCancelText(g_menuSearchRequest.exchange(0, std::memory_order_acq_rel));
}
void MenuDiscoveryPump() {
	if (!g_menuSearchRequest) return;
	if (g_menuVisible && g_menuPage == kMenuPageSearch && MenuDiscoveryOwnsFocus(GetForegroundWindow())) g_menuParked = false;
	if (!g_menuVisible || g_menuPage != kMenuPageSearch) { MenuDiscoveryCancelInput(); return; }
	wchar_t text[skmenufind::kQueryLimit + 1]{};
	const auto result = MainUiServicesTakeText(g_menuSearchRequest, text, _countof(text));
	// Worker can park a main-menu view using the previous input-ready snapshot
	// just after the dialog closes. Consume a completed result before parking
	// hides the view; only Paint owns query/navigation state. A parked view
	// also retains its request if the service lock is momentarily occupied.
	if (result == MainUiTextResult::None) return;
	g_menuSearchRequest = 0;
	if (result == MainUiTextResult::Accepted) {
		g_menuSearch.Search(text);
		g_menuSub = 0;
		++g_menuDiscoveryRevision;
	} else {
		if (g_menuSearchNewRequest) {
			const bool parked = g_menuParked; g_menuParked = false;
			MenuProcessKey(0); g_menuParked = parked;
		}
		if (result == MainUiTextResult::Failed) MenuDiscoveryNotice(true);
	}
	MenuMarkDirty();
}
static void MenuDiscoveryJump(int index) {
	const auto& target = kMenuDiscoveryEntries[index].target;
	g_menuPage = target.page;
	g_menuPagePrev = target.page;
	g_menuSub = target.sub;
	g_navMenuSel = NavMenuPageFirstSetting(target.page, target.sub);
	g_radarMenuSel = RadarMenuSettingIndex(target.page, target.sub, 0);
	if (target.page == kMenuPageViewModel) ViewModelMenuSyncSubPage(target.sub);
	if (target.page == kMenuPageSoundVolume) g_soundVolumeMenuSel = 0;
	if (target.page == kMenuPageCareerArchive) CareerArchiveRefresh();
	MenuDiscoverySetAnchor(index);
	MenuMarkDirty();
}
void MenuDiscoveryKey(int digit) {
	if (digit == 0) {
		if (g_menuSearchRequest) { MainUiServicesCancelText(g_menuSearchRequest); g_menuSearchRequest = 0; }
		g_menuPage = kMenuPageRoot;
		g_menuSub = 0;
		return;
	}
	if (digit == 1) { MenuDiscoveryRequest(false); return; }
	if (g_menuSearchRequest) return;
	const int row = digit - 2;
	const int result = g_menuSub * MenuDiscoveryRows(kMenuPageSearch) + row;
	if (row < 0 || row >= MenuDiscoveryRows(kMenuPageSearch) || result >= g_menuSearch.count) return;
	MenuDiscoveryJump(g_menuSearch.results[result].index);
	MenuMarkDirty();
}

// The cache touches only this page's five entries. It is invalidated by actual
// list/page/language/font/scale changes; Paint never searches or sorts a catalog.
void MenuDiscoveryFit(wchar_t* text, int width) {
	const int length = static_cast<int>(wcslen(text));
	if (MenuTextDesignW(text) <= width) return;
	int low = 0, high = (std::min)(length, 764);
	wchar_t copy[768]{}; wcsncpy_s(copy, text, _TRUNCATE);
	while (low < high) {
		const int middle = (low + high + 1) / 2;
		text[middle] = 0; wcscat_s(text, 768, L"...");
		if (MenuTextDesignW(text) <= width) low = middle; else high = middle - 1;
		wcsncpy_s(text, 768, copy, _TRUNCATE);
	}
	// Do not split a UTF-16 surrogate pair at the visible boundary.
	if (low && text[low - 1] >= 0xd800 && text[low - 1] <= 0xdbff) --low;
	text[low] = 0; wcscat_s(text, 768, L"...");
}
int MenuDiscoveryWidth() {
	const int available = g_menuClientCw > 80 && g_menuScale > 0.01f
		? static_cast<int>((g_menuClientCw - 2 * kMenuMargin) / g_menuScale)
		: kMenuDesignW;
	return (std::max)(80, (std::min)(kMenuDesignW, available) - 32);
}
const wchar_t* MenuDiscoveryHeading(const wchar_t* original) {
	if (MenuDiscoveryAnchor() < 0) return original;
	const auto& entry = kMenuDiscoveryEntries[MenuDiscoveryAnchor()];
	if (entry.target.page != g_menuPage || entry.target.sub != g_menuSub) return original;
	static wchar_t heading[768]{};
	static int anchor = -1, epoch = -1, flags = -1, font = -1, width = -1; static float scale = 0; static bool english = false;
	const bool en = g_uiEnglish.load(std::memory_order_relaxed);
	const int budget = MenuDiscoveryWidth();
	if (anchor != MenuDiscoveryAnchor() || epoch != g_sktFontEpoch || flags != g_menuFontFlags || font != g_uiFont || width != budget || scale != g_menuScale || english != en) {
		anchor = MenuDiscoveryAnchor(); font = g_uiFont; epoch = g_sktFontEpoch; flags = g_menuFontFlags; width = budget; scale = g_menuScale; english = en;
		const wchar_t* format = entry.target.row ? UiText(UiId::FindLocatedRow, L"定位到：%s / 本页 [%d]")
			: UiText(UiId::FindLocatedPage, L"定位到：%s / 设置页");
		wchar_t name[768]{}, suffix[128]{};
		wcsncpy_s(name, en ? entry.nameEn : entry.nameZh, _TRUNCATE);
		if (entry.target.row) swprintf_s(suffix, format, L"", entry.target.row); else swprintf_s(suffix, format, L"");
		MenuDiscoveryFit(name, (std::max)(40, budget - MenuTextDesignW(suffix)));
		if (entry.target.row) swprintf_s(heading, format, name, entry.target.row); else swprintf_s(heading, format, name);
	}
	return heading;
}
