#pragma once
// SkeetoScript extras — true TU API (defs in skeeto_script_extras.cpp).
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

void ScriptExtrasSettingsResetDefaults();
bool ScriptExtrasActive();
void ScriptExtrasPaint();
void ScriptExtrasClearParry();
void ScriptExtrasOnLocalKill(const char* vn, bool melee, bool airborne,
	bool chargerLevel, bool hunterOrJockey);
void ScriptExtrasOnTongueCut();
void ScriptExtrasOnShove(void* ev);
void ScriptExtrasOnWitch(bool localKiller);
void ScriptExtrasOnLocalRockSkeet();
void ScriptExtrasOnLocalShot();
bool ScriptExtrasLocalOnLadder();
