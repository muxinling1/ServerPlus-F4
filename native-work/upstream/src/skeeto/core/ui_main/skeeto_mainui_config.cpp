#include "ui_main/skeeto_mainui_config.h"

#include "ui_main/skeeto_mainui_paint_state.h"
#include "ui_main/skeeto_mainui_shell_state.h"
#include "ui_main/skeeto_mainui_editor_host.h"
#include "ui_main/skeeto_mainui_layout.h"
#include "ui_main/skeeto_mainui_services.h"
#include "ui_main/skeeto_mainui_shortcuts.h"

#include <cstring>

static char g_mainUiConfigBody[kMainUiProfileBytes]{};
static bool g_mainUiConfigDirty = false;
static DWORD g_mainUiConfigSaveAt = 0;

char* MainUiConfigBody() { return g_mainUiConfigBody; }

static MainUiConfigValues MainUiConfigValuesRead() {
	return {g_optMainMenuUi ? 1 : 0,
	        g_mainUiAccent,
	        g_mainUiBackdrop,
	        g_mainUiQuickMode,
	        g_mainUiQuickDifficulty,
	        g_optMainUiRememberServers ? 1 : 0,
	        g_optMainUiServerQuery ? 1 : 0,
	        g_optMainUiBattleArchive ? 1 : 0,
	        g_mainUiBackdropFollow ? 1 : 0,
	        g_mainUiBackdropRgb,
	        g_mainUiButtonLimit,
	        g_mainUiShowHints ? 1 : 0,
	        g_mainUiShowVersion ? 1 : 0,
	        g_mainUiShowGameName ? 1 : 0,
	        g_mainUiTextAutoScale ? 1 : 0,
	        g_mainUiShowLogo ? 1 : 0,
	        g_mainUiShowAccentLine ? 1 : 0,
	        g_mainUiShortcuts.fixed ? 1 : 0};
}

bool MainUiConfigCapture(char* body) { return MainUiConfigWriteProfile(body, MainUiConfigValuesRead()); }

bool MainUiConfigApply(char* body, bool startup) {
	MainUiConfigValues v{};
	if (!MainUiConfigReadProfile(body, v))
		return false;
	g_mainUiBackdropFollow = v.backdropFollow != 0;
	g_mainUiBackdropRgb = v.backdropRgb;
	g_mainUiAccent = v.accent;
	g_mainUiBackdrop = v.backdrop;
	g_mainUiQuickMode = v.mode;
	g_mainUiQuickDifficulty = v.difficulty;
	g_optMainUiRememberServers = v.recent != 0;
	g_optMainUiServerQuery = v.query != 0;
	g_optMainUiBattleArchive = v.battles != 0;
	g_mainUiButtonLimit = v.limit;
	g_mainUiShowHints = v.hints != 0;
	g_mainUiShowVersion = v.version != 0;
	g_mainUiShowGameName = v.gameName != 0;
	g_mainUiShowLogo = v.logo != 0;
	g_mainUiShowAccentLine = v.accentLine != 0;
	g_mainUiTextAutoScale = v.textAutoScale != 0;
	g_mainUiShortcuts.capture = -1;
	g_mainUiHotkeySeed = true;
	if (startup) {
		g_optMainMenuUi = v.enabled != 0;
		g_mainUiShortcuts.fixed = v.fixedShortcuts != 0;
	} else {
		g_mainUiFlyout = -1;
		g_mainUiPanel = 0;
		g_mainUiPressed = -1;
		g_mainUiFocus = 208;
		g_mainUiInputSeed = true;
		MainUiConfigMarkDirty(GetTickCount() + 400u);
	}
	++g_mainUiTextRevision;
	return true;
}

void MainUiConfigMarkDirty(DWORD saveAt) {
	g_mainUiConfigDirty = true;
	g_mainUiConfigSaveAt = saveAt;
}

void MainUiConfigRequestImmediateSave() {
	if (!g_mainUiConfigDirty)
		return;
	g_mainUiConfigSaveAt = GetTickCount();
	MainUiConfigPersistPump();
}

void MainUiConfigStartupLoad() {
	char* body = g_mainUiConfigBody;
	const int status = MainUiServicesReadCurrent(body, kMainUiProfileBytes);
	if (status < 0 || (status > 0 && !MainUiConfigApply(body, true))) {
		g_mainUiNotice = 5;
		MainUiServicesMarkCurrentInvalid();
	}
}

void MainUiConfigPersistPump() {
	if (!g_mainUiConfigDirty || (LONG)(GetTickCount() - g_mainUiConfigSaveAt) < 0)
		return;
	char* body = g_mainUiConfigBody;
	if (MainUiConfigCapture(body) && MainUiServicesSaveCurrent(body))
		g_mainUiConfigDirty = false;
	else
		g_mainUiConfigSaveAt = GetTickCount() + 200u;
}