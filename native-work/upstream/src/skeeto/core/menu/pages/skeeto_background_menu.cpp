#include "menu/pages/skeeto_background_menu.h"
#include "clientux/system/skeeto_sound_volume_runtime.h"
#include "platform/skeeto_background.h"
#include "platform/skeeto_background_externs.h"
#include "bus/skeeto_hub_menu_externs.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"

static bool BackgroundEngineMenuKeyImpl(int digit, int dir) {
	if (g_menuPage != kMenuPageBackgroundEngine) return false;

if (digit == 0) {
	g_menuPage = 0;
	g_menuSub = 0;
	EngClientCmd("play buttons/button11");
	return true;
}
const BackgroundEngineMenuItem* item = SinglePageMenuItemAt(kBackgroundEngineMenuItems, g_menuSub, digit);
if (!item) return true;
switch (item->action) {
case BackgroundEngineMenuAction::ToggleEnabled:
	g_optBackgroundEngine = !g_optBackgroundEngine;
	BackgroundApplyConfig();
	if (g_optBackgroundEngine
		&& g_backgroundCoreInitialized.load(std::memory_order_acquire)
		&& !g_backgroundShutdownPending.load(std::memory_order_acquire)
		&& SkeetoBackgroundCount() <= 0)
		SkeetoBackgroundScan();
	break;
case BackgroundEngineMenuAction::CycleBackground:
	if (!g_optBackgroundEngine
		|| !g_backgroundCoreInitialized.load(std::memory_order_acquire)
		|| g_backgroundShutdownPending.load(std::memory_order_acquire)) {
		EngClientCmd("play buttons/button10");
		return true;
	}
	if (!dir) return MenuSelectChoice(digit);
	if (!SkeetoBackgroundStep(dir)) {
		EngClientCmd("play buttons/button10");
		return true;
	}
	{
		const char* current = SkeetoBackgroundCurrentId();
		strncpy(g_backgroundId, current ? current : "", sizeof(g_backgroundId) - 1);
		g_backgroundId[sizeof(g_backgroundId) - 1] = 0;
	}
	break;
case BackgroundEngineMenuAction::CycleFit:
	if (!dir) return MenuSelectChoice(digit);
	g_backgroundFit = MenuCycleWrap(g_backgroundFit, -1, SKEETO_BG_STRETCH, dir);
	SkeetoBackgroundSetFit(g_backgroundFit);
	break;
case BackgroundEngineMenuAction::AdjustVolume:
	if (!dir) return MenuSelectChoice(digit);
	g_backgroundVolume = ClampAdd(g_backgroundVolume, dir * 10, 0, 100);
	SkeetoBackgroundSetVolume(g_backgroundVolume);
	BackgroundPushVolumeConVar(g_backgroundVolume);
	break;
case BackgroundEngineMenuAction::ToggleRandomStart:
	g_optBackgroundRandomStart = !g_optBackgroundRandomStart;
	if (g_backgroundCoreInitialized.load(std::memory_order_acquire))
		SkeetoBackgroundSetRandomStart(g_optBackgroundRandomStart);
	{
		const char* current = SkeetoBackgroundCurrentId();
		strncpy(g_backgroundId, current ? current : "", sizeof(g_backgroundId) - 1);
		g_backgroundId[sizeof(g_backgroundId) - 1] = 0;
	}
	break;
case BackgroundEngineMenuAction::CycleMp4Advance:
	if (!dir) return MenuSelectChoice(digit);
	g_optBackgroundMp4Advance = MenuCycleWrap(g_optBackgroundMp4Advance,
		SKEETO_BG_MP4_LOOP, SKEETO_BG_MP4_RANDOM, dir);
	if (g_backgroundCoreInitialized.load(std::memory_order_acquire))
		SkeetoBackgroundSetMp4Advance(g_optBackgroundMp4Advance);
	break;
case BackgroundEngineMenuAction::ReloadList:
	if (!g_optBackgroundEngine
		|| !g_backgroundCoreInitialized.load(std::memory_order_acquire)
		|| g_backgroundShutdownPending.load(std::memory_order_acquire)) {
		EngClientCmd("play buttons/button10");
		return true;
	}
	SkeetoBackgroundReload();
	{
		const char* current = SkeetoBackgroundCurrentId();
		strncpy(g_backgroundId, current ? current : "", sizeof(g_backgroundId) - 1);
		g_backgroundId[sizeof(g_backgroundId) - 1] = 0;
	}
	break;
default:
	return true;
}
SaveSettings();
Log("background: enabled=%d random=%d mp4_advance=%d id=%s fit=%d volume=%d count=%d",
	g_optBackgroundEngine ? 1 : 0,
	g_optBackgroundRandomStart ? 1 : 0,
	g_optBackgroundMp4Advance,
	g_backgroundId[0] ? g_backgroundId : "-",
	g_backgroundFit, g_backgroundVolume,
	SkeetoBackgroundCount());
EngClientCmd("play buttons/button14");
return true;
}

bool BackgroundEngineMenuKey(int digit) { return BackgroundEngineMenuKeyImpl(digit, 0); }

bool BackgroundEngineMenuAdjust(int dir) {
	if (g_menuPage != kMenuPageBackgroundEngine) return false;
	if (MenuChoiceDigit()) BackgroundEngineMenuKeyImpl(MenuChoiceDigit(), dir);
	return true;
}
