#include "bus/commands/skeeto_skcmd_menu_bus_externs.h"
#include "menu/shell/skeeto_menu_input_runtime.h"
#include "menu/shell/skeeto_menu_page_ids.h"
#include <Windows.h>
#include <atomic>

void SkCmd_SkeetoMenu(int*) {
	// A real command callback wins over the deferred bracket fallback, avoiding
	// a second toggle on the following Paint.
	g_menuBracketPendingAt.store(0, std::memory_order_release);
	if (GetTickCount() < g_menuIgnoreOpenUntil) return;
	g_menuCmdStamp = GetTickCount();
	MenuToggle();
}

// 三个可在控制台 bind 的界面直达命令：打开对应页面，停留在该页时再按一次即关闭。
void SkCmd_FeedbackPicker(int*) {
	g_menuBracketPendingAt.store(0, std::memory_order_release);
	g_menuCmdStamp = GetTickCount();
	MenuOpenPage(kMenuPageFeedbackPicker);
}

void SkCmd_CfHudPage(int*) {
	g_menuBracketPendingAt.store(0, std::memory_order_release);
	g_menuCmdStamp = GetTickCount();
	MenuOpenPage(kMenuPageCfFeedback);
}

void SkCmd_CfXhairPage(int*) {
	g_menuBracketPendingAt.store(0, std::memory_order_release);
	g_menuCmdStamp = GetTickCount();
	MenuOpenPage(kMenuPageCfCrosshair);
}
