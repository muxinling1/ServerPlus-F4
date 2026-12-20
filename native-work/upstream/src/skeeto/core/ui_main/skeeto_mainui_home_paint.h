#pragma once

#include "shared/skeeto_ui_text.h"

#include <Windows.h>

struct MainUiFlyItem {
	UiTextEntry title;
	const char* command;
	const char* mode;
	bool console = false;
	int quickLoadoutMapId = 0;
};

void MainUiDrawHome(bool registerButtons);
int MainUiFlyoutItems(MainUiFlyItem* items);

COLORREF MainUiAccentColor();
COLORREF MainUiBackdropColor(COLORREF accent);