#include "bus/commands/skeeto_kb_list_section.h"
#include "bus/commands/skeeto_kb_list_bus_externs.h"
#include "bus/commands/skeeto_kb_section_files.h"
#include "shared/skeeto_ui_text.h"
#include <Windows.h>
#include <atomic>
#include <cstdio>
#include <cstring>

// Edit-keys list Skeeto section (menu style page 2 [3]). Default ON (special case).
// A generated scripts/kb_act.lst (Skeeto section + the current list) in
// <game root>\skeeto_kbact sits at the head of the GAME search path (runtime only,
// no hook). Left 4 Neko's ReadFile detour still prepends its own section, so the
// final order is L4N > Skeeto > stock.
// Threads: engine filesystem calls (read original, add/remove/check search path)
// stay on the game thread and only run on state edges; the worker thread does the
// Win32 file write/delete only (KbActFile*), so Paint never touches the disk.
// =============================================================================
static bool g_kbSecApplied = false;   // our path mounted with a written file
static bool g_kbSecFileReady = false; // mount retries never rewrite a ready file
static bool g_kbSecWaiting = false;   // worker write in flight
static bool g_kbSecGaveUp = false;
static bool g_kbSecCleanPosted = false;
static constexpr int kKbListSectionRev = 4; // bump when Skeeto kb_act rows change
static int g_kbSecSig = -1;
static int g_kbSecFails = 0;
static int g_kbSecReaddLog = 4;
static DWORD g_kbSecNextAt = 0;
static std::atomic<int> g_kbSecReq{ 0 };    // game thread -> worker: 1 write, 2 delete
static std::atomic<int> g_kbSecResult{ 0 }; // worker -> game thread: 1 ok, -1 failed
static char g_kbSecJobDir[MAX_PATH];
static char g_kbSecJobData[65536];
static int g_kbSecJobLen = 0;

static void KbListSectionDir(char* out, size_t n) {
	SkeetoGameRoot(out, n);
	if (!out[0]) return;
	const size_t len = strlen(out);
	if (len + 16 >= n) {
		out[0] = 0;
		return;
	}
	strcat(out, "\\skeeto_kbact");
}

// Worker thread (existing MainThread loop): Win32 file IO only, no engine/VGUI.
void KbListSectionWorkerPump() {
	const int req = g_kbSecReq.load(std::memory_order_acquire);
	if (req == 1) {
		const int r = KbActFileSync(g_kbSecJobDir, g_kbSecJobData, g_kbSecJobLen);
		g_kbSecResult.store(r > 0 ? 1 : -1, std::memory_order_relaxed);
		if (r == 1) Log("kb list: file written (%d bytes)", g_kbSecJobLen);
		g_kbSecReq.store(0, std::memory_order_release);
	} else if (req == 2) {
		if (KbActFileExists(g_kbSecJobDir)) {
			KbActFileDelete(g_kbSecJobDir);
			Log("kb list: Skeeto section files removed");
		}
		g_kbSecResult.store(1, std::memory_order_relaxed);
		g_kbSecReq.store(0, std::memory_order_release);
	}
}

static void KbListSectionBuild(char* out, int cap) {
	struct Item { const char* cmd; UiId id; const wchar_t* zh; };
	const Item items[] = {
		{ "skeeto_menu", UiId::KbSecMenu, L"打开 / 关闭 Skeeto 菜单" },
		{ "skeeto_nav", UiId::KbSecNav, L"小地图导航与物资显示 开 / 关" },
		{ "skeeto_nav_goal", UiId::KbSecNavGoal, L"切换导航安全屋候选；控制台可输入 auto 或编号" },
		{ "+skeeto_tab", UiId::KbSecTabSkeeto,
			L"TAB 单击显示 Skeeto 面板；双击显示原版计分板" },
		{ "+skeeto_tab_vanilla", UiId::KbSecTabVanilla,
			L"TAB 单击显示原版计分板；双击显示 Skeeto 面板" },
		{ "+skeeto_chapterstats", UiId::KbSecChapStats, L"按住查看本章统计（章节结算面板）" },
		{ "skeeto_spotlight", UiId::KbSecSpotlight, L"聚光灯夜视仪 开 / 关" },
		{ "skeeto_hud_toggle", UiId::KbSecHud, L"隐藏 / 显示 Skeeto 自定义 HUD" },
		{ "skeeto_ems_hud_toggle", UiId::KbSecEmsHud, L"隐藏 / 显示 EMS 脚本 HUD" },
		{ "skeeto_world_hud_toggle", UiId::KbSecWorldHud, L"隐藏 / 显示 Skeeto 世界 HUD" },
		{ "skeeto_xhair_toggle", UiId::KbSecXhair, L"隐藏 / 显示 Skeeto 准星" },
		{ "skeeto_viewmodel_mirror", UiId::KbSecViewModelMirror, L"全局镜像反转 开 / 关" },
		{ "skeeto_acid_outline_toggle", UiId::KbSecAcid, L"口水范围轮廓 开 / 关" },
		{ "skeeto_supply_scan", UiId::KbSecSupplyScan, L"物资扫描，即Survivor Sense" },
		{ "skeeto_interact_scan", UiId::KbSecInteractScan, L"可交互物品扫描" },
		{ "skeeto_freecam", UiId::KbSecFreeCam, L"自由镜头切换飞行" },
		{ "skeeto_bug_toggle", UiId::KbSecBugToggle, L"显示无敌Bug点（仅本地服）" },
		{ "skeeto_bug_teleport", UiId::KbSecBugTeleport, L"传送到最近无敌Bug点（仅本地服）" },
		{ "skt_cfg_next", UiId::KbSecCfgNext, L"下一个 Config Override 预设" },
		{ "skt_cfg_prev", UiId::KbSecCfgPrev, L"上一个 Config Override 预设" },
		{ "skeeto_background_toggle", UiId::KbSecBgToggle, L"主菜单背景引擎 开 / 关" },
		{ "skeeto_background_next", UiId::KbSecBgNext, L"切换下一个主菜单背景" },
		{ "skeeto_background_pause", UiId::KbSecBgPause, L"暂停 / 继续 MP4 主菜单背景" },
		{ "skeeto_ui_reload", UiId::KbSecUiReload, L"重载 Skeeto UI（字体 / 贴图）" },
		{ "skeeto_clear_datacache", UiId::KbSecClearCache, L"清理未锁定的 datacache 缓存" },
	};
	int o = snprintf(out, cap,
		"\"blank\"\t\t\"==========================\"\r\n"
		"\"blank\"\t\t\"Skeeto\"\r\n"
		"\"blank\"\t\t\"==========================\"\r\n");
	for (const Item& it : items) {
		if (o <= 0 || o >= cap - 8) break;
		char label[192]{};
		if (WideCharToMultiByte(CP_UTF8, 0, UiText(it.id, it.zh), -1, label, (int)sizeof(label), nullptr, nullptr) <= 0)
			strcpy(label, it.cmd);
		for (char* p = label; *p; ++p)
			if (*p == '"' || *p == '\r' || *p == '\n') *p = ' ';
		const int n = snprintf(out + o, (size_t)(cap - o), "\"%s\"\t\t\"%s\"\r\n", it.cmd, label);
		if (n <= 0 || n >= cap - o) break;
		o += n;
	}
}

void KbListSectionTick() {
	const DWORD now = GetTickCount();
	if (!g_optKbListSection) {
		if (!g_kbSecApplied && !g_kbSecWaiting && g_kbSecCleanPosted) return;
		if (g_kbSecReq.load(std::memory_order_acquire) != 0) return; // job in flight
		char dir[MAX_PATH]{};
		KbListSectionDir(dir, sizeof(dir));
		if (dir[0] && g_kbSecApplied) FsKbActRemovePath(dir);
		g_kbSecApplied = false;
		g_kbSecFileReady = false;
		g_kbSecWaiting = false;
		g_kbSecSig = -1;
		g_kbSecFails = 0;
		g_kbSecGaveUp = false;
		g_kbSecNextAt = 0;
		if (dir[0]) {
			strcpy_s(g_kbSecJobDir, dir);
			g_kbSecReq.store(2, std::memory_order_release); // worker deletes if present
		}
		g_kbSecCleanPosted = true;
		return;
	}
	g_kbSecCleanPosted = false;
	if (g_kbSecGaveUp) return;
	if (g_kbSecWaiting) {
		if (g_kbSecReq.load(std::memory_order_acquire) != 0) return;
		g_kbSecWaiting = false;
		if (g_kbSecResult.load(std::memory_order_relaxed) != 1) {
			if (++g_kbSecFails >= 30) {
				g_kbSecGaveUp = true;
				Log("kb list: Skeeto section give up (write failed %d)", g_kbSecFails);
			}
			g_kbSecNextAt = now + 2000u;
			return;
		}
		g_kbSecFileReady = true;
		g_kbSecApplied = false;
		g_kbSecFails = 0;
		g_kbSecNextAt = 0;
	}
	if (g_kbSecNextAt && (LONG)(now - g_kbSecNextAt) < 0) return;
	if (g_paintLoading.load(std::memory_order_relaxed)) {
		g_kbSecNextAt = now + 1000u;
		return;
	}
	g_kbSecNextAt = now + 5000u;
	char dir[MAX_PATH]{};
	KbListSectionDir(dir, sizeof(dir));
	if (!dir[0]) {
		g_kbSecGaveUp = true;
		return;
	}
	const int sig = (g_uiEnglish.load(std::memory_order_relaxed) ? 1 : 0) | (kKbListSectionRev << 1);
	if (!g_kbSecFileReady || sig != g_kbSecSig) {
		if (g_kbSecReq.load(std::memory_order_acquire) != 0) {
			g_kbSecNextAt = now + 500u;
			return;
		}
		// State edge (startup / enable / language): read the current list
		// through the engine filesystem (our path removed first), compose, post write.
		char* orig = nullptr;
		int origLen = 0;
		const int r = FsKbActReadOriginal(dir, &orig, &origLen);
		g_kbSecApplied = false;
		g_kbSecFileReady = false;
		if (r < 0 || (r == 0 && ++g_kbSecFails >= 30)) {
			g_kbSecGaveUp = true;
			Log("kb list: Skeeto section give up r=%d fails=%d", r, g_kbSecFails);
			return;
		}
		if (r == 0) {
			g_kbSecNextAt = now + 2000u;
			return;
		}
		const unsigned char* ub = (const unsigned char*)orig;
		const bool bom = origLen >= 3 && ub[0] == 0xEF && ub[1] == 0xBB && ub[2] == 0xBF;
		int o = 0;
		const int cap = (int)sizeof(g_kbSecJobData);
		if (bom) {
			memcpy(g_kbSecJobData, ub, 3);
			o = 3;
		}
		KbListSectionBuild(g_kbSecJobData + o, cap - o);
		o += (int)strlen(g_kbSecJobData + o);
		const char* body = bom ? orig + 3 : orig;
		const int bodyLen = bom ? origLen - 3 : origLen;
		const bool fits = o + bodyLen <= cap;
		if (fits) {
			memcpy(g_kbSecJobData + o, body, (size_t)bodyLen);
			o += bodyLen;
		}
		free(orig);
		if (!fits) {
			g_kbSecGaveUp = true;
			Log("kb list: list too large (%d), give up", o + bodyLen);
			return;
		}
		strcpy_s(g_kbSecJobDir, dir);
		g_kbSecJobLen = o;
		g_kbSecSig = sig;
		g_kbSecResult.store(0, std::memory_order_relaxed);
		g_kbSecReq.store(1, std::memory_order_release);
		g_kbSecWaiting = true;
		return;
	}
	if (!g_kbSecApplied) {
		FsKbActAddPath(dir);
		g_kbSecApplied = FsKbActVerify(g_kbSecJobData, g_kbSecJobLen);
		if (!g_kbSecApplied) {
			FsKbActRemovePath(dir);
			g_kbSecGaveUp = true;
			return;
		}
		g_kbSecFails = 0;
		Log("kb list: Skeeto section mounted sig=%d", g_kbSecSig);
	}
	// Do not fight later addon mounts or repeatedly rebuild another mod's list.

}
