#include "menu/pages/skeeto_crash_guard_menu.h"
#include "settings/skeeto_settings_save_schedule.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"
#include "platform/skeeto_cache_offload.h"
#include "settings/skeeto_clientux_settings.h"
#include "clientux/system/skeeto_no_corpse.h"
#include "settings/skeeto_client_visual_settings.h"
#include "menu/pages/skeeto_tab_board_menu_externs.h"

bool CrashGuardHubMenuKey(int digit) {
	if (g_menuPage == kMenuPageCrashGuard) {
		if (digit == 0) {
			g_menuPage = 0;
			g_menuSub = 1;
			g_menuPagePrev = 0;
			return true;
		}
		const CrashGuardMenuItem* item = CrashGuardMenuItemAt(g_menuSub, digit);
		if (!item) return true;
		switch (item->action) {
		case CrashGuardMenuAction::OpenCacheOffload:
			g_menuPage = kMenuPageCacheOffload;
			g_menuSub = 0;
			EngClientCmd("play buttons/button14");
			return true;
		case CrashGuardMenuAction::ToggleNoModelDecals:
			g_optClientNoModelDecals = !g_optClientNoModelDecals;
			ClientUxApplyForceCvars(true);
			SaveSettings();
			EngClientCmd("play buttons/button14");
			return true;
		case CrashGuardMenuAction::ToggleAutoClearDatacache:
			g_optClientAutoClearDatacache = !g_optClientAutoClearDatacache;
			if (!g_optClientAutoClearDatacache)
				MemoryHudCancelAutoClearPending();
			SaveSettings();
			EngClientCmd("play buttons/button14");
			return true;
		case CrashGuardMenuAction::ClearDatacacheNow:
			MemoryHudRequestManualClear();
			EngClientCmd("play buttons/button14");
			return true;
		case CrashGuardMenuAction::OpenClearDecals:
			g_menuPage = kMenuPageClearDecals;
			g_menuSub = 0;
			EngClientCmd("play buttons/button14");
			return true;
		case CrashGuardMenuAction::CycleCacheLimit:
		case CrashGuardMenuAction::CycleIndexBuffer:
			break;
		default:
			return true;
		}
		const int cacheChoices[] = {0, 512, 1024, 2048};
		const int indexChoices[] = {0, 32768, 65535, 131072};
		const bool cacheChoice = item->action == CrashGuardMenuAction::CycleCacheLimit;
		int& selected = cacheChoice ? g_optCrashGuardCacheMb : g_optCrashGuardIndexCount;
		const int* choices = cacheChoice ? cacheChoices : indexChoices;
		int current = 0;
		for (int i = 0; i < 4; ++i)
			if (choices[i] == selected) current = i;
		selected = choices[(current + 1) % 4];
		RequestDeferredSettingsSave(GetTickCount() + 400u);
		MenuMarkDirty();
		EngClientCmd("play buttons/button14");
		return true;
	}
	if (g_menuPage == kMenuPageClearDecals) {
		if (digit == 0) {
			g_menuPage = kMenuPageCrashGuard;
			g_menuSub = 0;
			return true;
		}
		const ClearDecalsMenuItem* item = ClearDecalsMenuItemAt(g_menuSub, digit);
		if (!item) return true;
		switch (item->action) {
		case ClearDecalsMenuAction::ToggleEnabled:
			g_optCrashGuardAutoClearDecals = !g_optCrashGuardAutoClearDecals;
			if (g_optCrashGuardAutoClearDecals) {
				g_crashGuardClearDecalsImmediate = true;
				g_crashGuardClearDecalsLastAt = 0;
			} else {
				g_crashGuardClearDecalsImmediate = false;
			}
			break;
		case ClearDecalsMenuAction::CycleInterval: {
			static const int kIntervals[] = {30, 60, 90, 120};
			int current = 1;
			for (int i = 0; i < 4; ++i)
				if (kIntervals[i] == g_optCrashGuardClearDecalsInterval) current = i;
			g_optCrashGuardClearDecalsInterval = kIntervals[(current + 1) % 4];
			break;
		}
		default:
			return true;
		}
		SaveSettings();
		EngClientCmd("play buttons/button14");
		return true;
	}
	if (g_menuPage == kMenuPageCacheOffload) {
		if (digit == 0) {
			g_menuPage = kMenuPageCrashGuard;
			g_menuSub = 0;
			return true;
		}
		if (digit == 1) {
			g_optCacheOffload = !g_optCacheOffload;
		} else if (digit == 2) {
			const auto s = skeeto_cache::ReadSnapshot();
			if (s.reclaiming || (s.status != skeeto_cache::Status::Ready && !s.coldItems)) return true;
			skeeto_cache::RequestReclaim();
		} else if (digit == 3) {
			g_cacheOffloadReportRequested.store(true, std::memory_order_release);
		} else if (digit >= 4 && digit <= 6) {
			if (!g_optCacheOffload) return true;
			if (digit == 4)
				g_optCacheOffloadHud = !g_optCacheOffloadHud;
			else if (digit == 5)
				g_cacheHudScale = CycleStepBridge(g_cacheHudScale, kHudScaleMin, kHudScaleMax, kHudScaleStep);
			else {
				g_cacheHudAlign = 1;
				g_cacheHudAbs = false;
				g_cacheHudOffX = 24;
				g_cacheHudOffY = 168;
			}
			ClampCacheOffloadHud();
		} else {
			return true;
		}
		if (digit == 1 || digit >= 4) {
			CacheOffloadHudInvalidateFont();
			RequestDeferredSettingsSave(GetTickCount() + 400u);
		}
		MenuMarkDirty();
		EngClientCmd("play buttons/button14");
		return true;
	}
	return false;
}
