#pragma once

// 击杀反馈 · 自由组合（picker）：四通道总览 + 当前通道素材列表。
// 仅复用现有菜单/Paint 与有界 catalog，调用方持有文本输入 ticket，不新增窗口或常驻资源。
#include <atomic>
#include <algorithm>
#include <initializer_list>
#include <Windows.h>
#include "menu/shell/skeeto_menu_page.h"
#include "menu/shell/skeeto_menu_pages.h"
#include "shared/skeeto_ui_text.h"
#include "bus/skeeto_proxy_bridge.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "clientux/combat/skeeto_style.h"
#include "menu/shell/skeeto_menu_shell_externs.h"

// 四个角色：CI 图标 / CI 配音 / SI 图标 / SI 配音。
extern int g_feedbackPickerRole;
extern int g_feedbackPickerItems[kDlcMaxStyles + 2];
extern int g_feedbackPickerCount;
extern unsigned g_feedbackPickerGeneration;
extern wchar_t g_feedbackPickerQuery[65];
extern std::atomic_uint g_feedbackPickerText;
extern std::atomic_int g_feedbackPickerPreview;

// 每帧驱动：catalog 变更时重建列表、处理文本输入结果。
void FeedbackPickerPump();
// 数字键直接选择（0 键返回命中反馈页）。
void FeedbackPickerDigit(int digit);
// 方向键/F/C/V 等非数字键。命中返回 true。
bool FeedbackPickerKey(DWORD vk);
// 预览/试听的有界驱动。
void FeedbackPickerPreviewPump();

// --- 内部 helper（定义在 .cpp），Paint 模板需要可见 ---
const char* FeedbackPickerChannel();
bool FeedbackPickerVoice();
bool FeedbackPickerHasVisual(const DlcStyle& st);
bool FeedbackPickerHasVoice(const DlcStyle& st);
bool FeedbackPickerMatches(const wchar_t* text);
void FeedbackPickerCollect();
bool FeedbackPickerEditing();
int FeedbackPickerPageCount();
// 当前角色下已加载可用的素材数量（不含 off/follow 占位项）。
int FeedbackPickerAvailableCount();
const char* FeedbackPickerSelected();
const char* FeedbackPickerId(int item);
const wchar_t* FeedbackPickerName(int item, wchar_t* buffer, int capacity);
// 四通道摘要用的当前选用显示名（role 0..3）。
void FeedbackPickerChoiceLabel(int role, wchar_t* buffer, int capacity);
void FeedbackPickerCancelInput();
bool FeedbackPickerOwnsFocus(HWND window);

template <class Line, class Rule, class Footer, class Pages>
bool FeedbackPickerPaint(Line line, Rule rule, Footer footer, Pages pages,
	COLORREF title, COLORREF text, COLORREF accent, COLORREF adjust) {
	if (g_menuPage != kMenuPageFeedbackPicker) return false;
	const wchar_t* roles[] = {
		UiText(UiId::FeedbackPickerCiVisual, L"普感图标"), UiText(UiId::FeedbackPickerCiVoice, L"普感击杀配音"),
		UiText(UiId::FeedbackPickerSiVisual, L"特感图标"), UiText(UiId::FeedbackPickerSiVoice, L"特感击杀配音") };
	wchar_t label[192]{};
	line(10, title, UiText(UiId::FeedbackPickerTitle, L"击杀反馈 · 自由组合")); rule();
	int y = 44, height = MenuDesignLineH();
	struct Shortcut { const wchar_t* key; const wchar_t* description; };
	auto shortcuts = [&](std::initializer_list<Shortcut> items) {
		MenuNoteBottom(y + height);
		int x = 14;
		for (const auto& item : items) {
			if (!g_menuLayoutDry) SurfText(MenuSx(x), MenuSy(y), adjust, item.key);
			x += MenuTextDesignW(item.key) + 6;
			if (!g_menuLayoutDry) SurfText(MenuSx(x), MenuSy(y), text, item.description);
			x += MenuTextDesignW(item.description);
			g_menuContentRight = (std::max)(g_menuContentRight, x);
			x += 16;
		}
		y += height;
	};

	// 最醒目的操作提示：上下换类，红色置顶。
	line(y, RGB(255, 56, 56), UiText(UiId::FeedbackPickerSwitchRole, L"[↑ / ↓] 切换类别"));
	y += height;

	// 上区：四通道当前搭配；高亮正在编辑的通道。
	for (int role = 0; role < 4; ++role) {
		wchar_t choice[96]{};
		FeedbackPickerChoiceLabel(role, choice, _countof(choice));
		const bool editing = role == g_feedbackPickerRole;
		if (editing) {
			swprintf_s(label, UiText(UiId::FeedbackPickerSummaryEditing, L"%s  %s  ← 编辑中"),
				roles[role], choice);
			line(y, accent, label);
		} else {
			swprintf_s(label, UiText(UiId::FeedbackPickerSummaryRow, L"%s  %s"),
				roles[role], choice);
			line(y, text, label);
		}
		y += height;
	}

	// 下区工具行 + 素材列表。
	const int pageTotal = FeedbackPickerPageCount();
	const int available = FeedbackPickerAvailableCount();
	if (FeedbackPickerVoice()) {
		swprintf_s(label, UiText(UiId::FeedbackPickerVoicePageInfo, L"第 %d/%d 页 · 可用语音 %d"),
			g_menuSub + 1, pageTotal, available);
	} else {
		swprintf_s(label, UiText(UiId::FeedbackPickerVisualPageInfo, L"第 %d/%d 页 · 可用图标 %d"),
			g_menuSub + 1, pageTotal, available);
	}
	line(y, text, label); y += height;
	shortcuts({
		{L"[1-9]", UiText(UiId::FeedbackPickerSelectKey, L"选择")},
		{L"[V]", UiText(UiId::FeedbackPickerPreviewKey, L"预览 / 试听")},
		{L"[F]", UiText(UiId::FeedbackPickerSearchKey, L"搜索")},
		{L"[C]", UiText(UiId::FeedbackPickerClearKey, L"清空搜索")}});
	if (g_feedbackPickerQuery[0]) {
		swprintf_s(label, UiText(UiId::FeedbackPickerQuery, L"搜索：%s"), g_feedbackPickerQuery);
		line(y, text, label); y += height;
	}
	const char* selected = FeedbackPickerSelected();
	for (int row = 0; row < 9 && g_menuSub * 9 + row < g_feedbackPickerCount; ++row) {
		const int item = g_feedbackPickerItems[g_menuSub * 9 + row];
		wchar_t name[96]{};
		const bool current = !_stricmp(selected[0] ? selected : "off", FeedbackPickerId(item));
		swprintf_s(label, L"[%d] %s%s", row + 1, current ? L"> " : L"",
			FeedbackPickerName(item, name, _countof(name)));
		line(y, current ? accent : text, label);
		y += height;
	}
	pages(pageTotal); footer(); return true;
}
