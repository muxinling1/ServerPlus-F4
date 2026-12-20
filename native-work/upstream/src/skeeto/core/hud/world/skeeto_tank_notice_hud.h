#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

void ClampTankNoticeHud();
void TankSpawnNoticePaint();
void HordeNoticeTrigger();
void TankNoticeHudNudgeScreen(int dx, int dy);
void TankNoticeHudInvalidateFont();

struct TankNoticeHudMenuState {
	int font;
	int scale;
	int offX;
	int offY;
};

bool TankNoticeTankEnabled();
bool TankNoticeHordeEnabled();
bool TankNoticeFlashActive(DWORD now);
void TankSpawnNoticeTrigger();
void TankNoticeResetFlashes();
void TankNoticeToggleTank();
void TankNoticeToggleHorde();

TankNoticeHudMenuState TankNoticeMenuState();
void TankNoticeSetFont(int font);
void TankNoticeSetScale(int scale);
void TankNoticeHudResetPos();
void TankNoticeResetSettings();
bool TankNoticeLoadLayoutSetting(const char* line, bool& hadLayoutFont);
void TankNoticeFinishSettings(bool hadLayoutFont);
void TankNoticeSettingsLoadEnd();
