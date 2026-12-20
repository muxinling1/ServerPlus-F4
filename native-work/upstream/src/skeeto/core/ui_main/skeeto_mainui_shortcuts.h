#pragma once

struct MainUiShortcutState {
	bool fixed = true;
	int nativeKey = 0;
	int homeKey = 0;
	int editorKey = 0;
	int capture = -1;
};

extern MainUiShortcutState g_mainUiShortcuts;

void MainUiShortcutRequest(int which);
bool MainUiRefreshBindings();
void MainUiInvalidateBindings();
const wchar_t* MainUiKeyLabel(int key);
void MainUiStartKeyCapture(int which, bool& inputSeed, int& pressed);
bool MainUiCaptureInput(bool& inputSeed, bool& hotkeySeed, unsigned& textRevision, void (*settingsChanged)());
