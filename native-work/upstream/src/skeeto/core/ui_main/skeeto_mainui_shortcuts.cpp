#include "ui_main/skeeto_mainui_shortcuts.h"

#include "bus/helpers/skeeto_engine_helpers.h"
#include "platform/skeeto_source_keys.h"
#include "shared/skeeto_ui_text.h"

#include <cstdio>
#include <cstring>
#include <cwchar>

MainUiShortcutState g_mainUiShortcuts;
static DWORD g_mainUiBindingsAt = 0;
static bool g_mainUiCaptureKeys[256]{};

void MainUiInvalidateBindings() {
	g_mainUiBindingsAt = 0;
}

static const char* kMainUiShortcutCommands[] = {
	"skeeto_mainmenu_native", "skeeto_mainmenu_home", "skeeto_mainmenu_edit"
};
bool MainUiRefreshBindings() {
	const DWORD now = GetTickCount();
	if (g_mainUiBindingsAt && now - g_mainUiBindingsAt < 200u) return false;
	g_mainUiBindingsAt = now;

	int* values[] = { &g_mainUiShortcuts.nativeKey, &g_mainUiShortcuts.homeKey, &g_mainUiShortcuts.editorKey };
	bool changed = false;
	for (int i = 0; i < 3; ++i) {
		const int vk = g_mainUiShortcuts.fixed
			? VK_F3 + i : SourceBindingVirtualKey(EngLookupBinding(kMainUiShortcutCommands[i]));
		if (vk != *values[i]) {
			*values[i] = vk;
			changed = true;
		}
	}
	return changed;
}

static bool MainUiBindShortcut(int which, int vk, void (*settingsChanged)()) {
	const char* keyName = SourceBindingKeyName(vk);
	if (vk && !keyName) return false;
	const char* old = EngLookupBinding(kMainUiShortcutCommands[which]);
	char prior[32]{};
	if (old && strlen(old) < sizeof(prior)) strcpy_s(prior, old);

	// Only clear this command's binding; never clear an unrelated key assignment.
	if (prior[0]) {
		char command[64]{};
		snprintf(command, sizeof(command), "unbind \"%s\"", prior);
		EngClientCmdUnrestricted(command);
	}
	if (keyName) {
		char command[96]{};
		snprintf(command, sizeof(command), "bind %s %s", keyName, kMainUiShortcutCommands[which]);
		EngClientCmdUnrestricted(command);
	}
	g_mainUiBindingsAt = 0;
	settingsChanged();
	return true;
}

const wchar_t* MainUiKeyLabel(int key) {
	static wchar_t labels[256][48]{};
	if (!key) return UiText(UiId::MainUiUnbound, L"未绑定");
	if (key < 0 || key > 255) return L"--";
	if (!labels[key][0]) {
		const UINT scan = MapVirtualKeyW(key, MAPVK_VK_TO_VSC);
		LONG code = static_cast<LONG>(scan << 16);
		if (key == VK_INSERT || key == VK_DELETE || key == VK_HOME || key == VK_END
			|| key == VK_PRIOR || key == VK_NEXT || (key >= VK_LEFT && key <= VK_DOWN))
			code |= 1 << 24;
		if (!GetKeyNameTextW(code, labels[key], 48))
			swprintf_s(labels[key], L"VK %d", key);
	}
	return labels[key];
}

static void MainUiSeedCapturedKeys() {
	for (int key = 0; key < 256; ++key)
		g_mainUiCaptureKeys[key] = (GetAsyncKeyState(key) & 0x8000) != 0;
}

void MainUiStartKeyCapture(int which, bool& inputSeed, int& pressed) {
	if (g_mainUiShortcuts.fixed) return;
	g_mainUiShortcuts.capture = which;
	inputSeed = false;
	MainUiSeedCapturedKeys();
	pressed = -1;
}

bool MainUiCaptureInput(bool& inputSeed, bool& hotkeySeed, unsigned& textRevision, void (*settingsChanged)()) {
	if (g_mainUiShortcuts.capture < 0) return false;
	if (inputSeed) {
		MainUiSeedCapturedKeys();
		inputSeed = false;
		return true;
	}
	for (int key = VK_BACK; key < 256; ++key) {
		const bool down = (GetAsyncKeyState(key) & 0x8000) != 0;
		const bool edge = down && !g_mainUiCaptureKeys[key];
		g_mainUiCaptureKeys[key] = down;
		if (!edge || key == VK_SHIFT || key == VK_CONTROL || key == VK_MENU || (key >= VK_LSHIFT && key <= VK_RMENU))
			continue;
		if (key != VK_ESCAPE) {
			const int chosen = key == VK_BACK || key == VK_DELETE ? 0 : key;
			if (!MainUiBindShortcut(g_mainUiShortcuts.capture, chosen, settingsChanged)) continue;
			++textRevision;
		}
		g_mainUiShortcuts.capture = -1;
		inputSeed = hotkeySeed = true;
		return true;
	}
	return true;
}
