#pragma once
// Paint-thread search navigation. State lives in skeeto_menu_discovery_runtime.cpp.
// MenuDiscoveryPaint stays here so the menu paint TU can instantiate it.
#include "menu/shell/skeeto_menu_discovery_runtime.h"
#include "menu/shell/skeeto_menu_discovery.h"
#include "menu/shell/skeeto_menu_discovery_descriptions.h"
#include "menu/shell/skeeto_menu_catalog.generated.inc"
#include "menu/shell/skeeto_menu_layout.h"
#include "bus/skeeto_proxy_bridge.h"
#include <atomic>

extern skmenufind::Index<_countof(kMenuDiscoveryEntries)> g_menuSearch;
extern std::atomic_uint g_menuSearchRequest;
extern unsigned g_menuDiscoveryRevision;
extern DWORD g_menuDiscoveryNoticeUntil;
extern bool g_menuDiscoveryFailed;

template<class Line, class Rule, class Footer, class Pager>
static void MenuDiscoveryPaint(Line line, Rule rule, Footer footer, Pager pager,
	COLORREF title, COLORREF text, COLORREF hint, COLORREF accent) {
	MenuDiscoveryLayout();
	wchar_t buffer[768]{};
	swprintf_s(buffer, L"%s (%d/%d)", UiText(UiId::FindSearchTitle, L"搜索功能"),
		g_menuSub + 1, MenuDiscoveryPageCount(kMenuPageSearch));
	line(10, title, buffer); rule();
	int y = 48, height = MenuDesignLineH();
	{
		static wchar_t queryLine[768]{};
		static unsigned queryRev = ~0u;
		static int queryWidth = -1, queryFont = -1, queryEpoch = -1, queryFlags = -1;
		static float queryScale = 0;
		static bool queryEnglish = false;
		const bool en = g_uiEnglish.load(std::memory_order_relaxed);
		const int budget = MenuDiscoveryWidth();
		if (queryRev != g_menuDiscoveryRevision || queryWidth != budget || queryFont != g_uiFont
			|| queryEpoch != g_sktFontEpoch || queryFlags != g_menuFontFlags || queryScale != g_menuScale || queryEnglish != en) {
			queryRev = g_menuDiscoveryRevision; queryWidth = budget; queryFont = g_uiFont;
			queryEpoch = g_sktFontEpoch; queryFlags = g_menuFontFlags; queryScale = g_menuScale; queryEnglish = en;
			swprintf_s(queryLine, UiText(UiId::FindQuery, L"关键词：%s"),
				g_menuSearch.query[0] ? g_menuSearch.query : UiText(UiId::FindEmptyQuery, L"全部功能"));
			MenuDiscoveryFit(queryLine, budget);
		}
		line(y, hint, queryLine); y += height;
	}
	line(y, accent, UiText(UiId::FindEditQuery, L"[1] 修改关键词（最多 64 字）")); y += height + 4;
	if (g_menuSearchRequest) line(y, hint, UiText(UiId::FindWaiting, L"请在输入窗口确认或取消。"));
	else if (!g_menuSearch.count) line(y, hint, UiText(UiId::FindNoResults, L"没有结果。请换用功能名称或常用叫法。"));
	else {
		static wchar_t cache[kMenuDiscoveryPerPage][3][768]{};
		static unsigned revision = ~0u; static int page = -1, sub = -1, font = -1, epoch = -1, flags = -1, width = -1; static float scale = 0; static bool english = false;
		const bool en = g_uiEnglish.load(std::memory_order_relaxed);
		const int budget = MenuDiscoveryWidth();
		if (revision != g_menuDiscoveryRevision || page != g_menuPage || sub != g_menuSub || font != g_uiFont || epoch != g_sktFontEpoch || flags != g_menuFontFlags || width != budget || scale != g_menuScale || english != en) {
			revision = g_menuDiscoveryRevision; page = g_menuPage; sub = g_menuSub; font = g_uiFont; epoch = g_sktFontEpoch; flags = g_menuFontFlags; width = budget; scale = g_menuScale; english = en;
			for (int row = 0; row < kMenuDiscoveryPerPage; ++row) {
				const int at = g_menuSub * MenuDiscoveryRows(kMenuPageSearch) + row;
				cache[row][0][0] = 0;
				if (at >= g_menuSearch.count || row >= MenuDiscoveryRows(kMenuPageSearch)) continue;
				const auto& item = kMenuDiscoveryEntries[g_menuSearch.results[at].index];
				swprintf_s(cache[row][0], L"[%d]%s%s %s", row + 2,
					item.localOnly ? UiText(UiId::FindLocalTag, L" [仅本地服]") : L"",
					item.experimental ? UiText(UiId::FindExperimentalTag, L" [实验]") : L"",
					en ? item.nameEn : item.nameZh);
				wcsncpy_s(cache[row][1], en ? item.descriptionEn : item.descriptionZh, _TRUNCATE);
				swprintf_s(cache[row][2], UiText(UiId::FindPath, L"位置：%s"), en ? item.pathEn : item.pathZh);
				for (int n = 0; n < 3; ++n) MenuDiscoveryFit(cache[row][n], budget);
			}
		}
		for (int row = 0; row < kMenuDiscoveryPerPage && cache[row][0][0]; ++row) {
			line(y, text, cache[row][0]); y += height;
			line(y, hint, cache[row][1]); y += height;
			line(y, hint, cache[row][2]); y += height + 6;
		}
	}
	footer(); pager(MenuDiscoveryPageCount(kMenuPageSearch));
}
