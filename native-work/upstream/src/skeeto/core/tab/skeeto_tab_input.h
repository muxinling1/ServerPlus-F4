#pragma once

// Key commands and Paint run the TAB input state on the game thread.
bool TabBoardEnabled();
bool TabBoardShowing();
int TabBoardDoubleTapMs();
void TabBoardResetInputDefaults();
bool TabBoardLoadInputSetting(const char* line);
void TabBoardToggle();
void TabBoardTick();

void SkCmd_TabDown(int* cmd);
void SkCmd_TabUp(int* cmd);
void SkCmd_TabVanillaDown(int* cmd);
void SkCmd_TabVanillaUp(int* cmd);
