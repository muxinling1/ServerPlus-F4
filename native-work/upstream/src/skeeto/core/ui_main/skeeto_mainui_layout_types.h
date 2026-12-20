#pragma once

#include "menu/shell/skeeto_menu_params.h"
#include <cstddef>

inline constexpr int kMainUiLayoutMax = 512;
inline constexpr int kMainUiHitMax=kMainUiLayoutMax+64, kMainUiEditorHitBase=2000;
struct MainUiLayoutSlot {
	int id=0, action=0, x=0, y=0, w=0, h=0;
	int visible=0, color=0, opacity=0, font=0, parent=0;
	char title[192]{}, parameter[384]{};
	wchar_t text[64]{},paramText[384]{};
};
// Unused array storage is zero-filled; construct defaults only for actual slots.
inline MainUiLayoutSlot MainUiLayoutBlank(){MainUiLayoutSlot b{};b.w=232;b.h=38;b.visible=1;b.color=-1;b.opacity=-1;b.font=1;b.parent=-1;return b;}

inline constexpr int kMainUiCustomServerPageSize = 22;
inline bool MainUiIsElement(int action){return action>=930&&action<=938;}
inline bool MainUiIsAccentLine(int action){return action==938;}

using MainUiCvarSpec = skmenu::CvarSpec;
inline bool MainUiCvarParse(const char* text, MainUiCvarSpec* result) {
    return skmenu::CvarParse(text, result);
}

void MainUiLayoutDefault(MainUiLayoutSlot* slots, int* count);
void MainUiLayoutClamp(MainUiLayoutSlot& slot);
bool MainUiLayoutParamValid(int action, const char* parameter);

bool MainUiColorValid(int color);

struct MainUiGameSpec {
	char token[10][96]{};
	int count = 0;
};
bool MainUiGameTokens(const char* text, MainUiGameSpec* out);
bool MainUiGameSpecValid(int action, const char* parameter);
bool MainUiLobbySettingsText(const char* parameter, char* body, size_t capacity);
void MainUiServerConnectParameter(const char* parameter, char* out, int capacity);

extern const char kSkeetoDeveloperUrl[];
extern const char kSkeetoOpenSourceUrl[];
