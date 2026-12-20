#pragma once

#include <atomic>
#include "ui_main/skeeto_mainui_layout_types.h"
#include "ui_main/skeeto_mainui_sliders.h"

constexpr int kMainUiCustomItemAction = 330;
constexpr int kMainUiCustomItemMax = 22;

MainUiLayoutSlot* MainUiLayoutFind(int id);
bool MainUiLayoutDispatch(int action);
bool MainUiCustomDispatch(int action);
void MainUiCustomBack();
int MainUiCustomChildren(int* indices);
int MainUiCustomPageSize();
bool MainUiCustomSlider(int action);
void MainUiCustomSliderSet(int action, float fraction, int direction, bool throttled, bool final);
void MainUiCustomSliderDrag(int action, int x, bool final = false);
bool MainUiPlaybackSlider(int action);
void MainUiPlaybackStep(int action, int direction);
int MainUiSlotHeight(int action, int height, int bodyFontPx, bool titleOverride = false);
void MainUiDrawSlot(const MainUiLayoutSlot& slot, int x, int y, int w, int h, bool registration,
	int hoverId, int inputId = -1, int fontOverride = -1, const wchar_t* titleOverride = nullptr);
void MainUiDrawLayout(bool registration);
void MainUiDrawCustomFlyout(bool registration);

// The host owns routing and shared Paint state. The homepage uses the same storage.
struct MainUiHomeState {
	const unsigned long (&fonts)[4];
	const int (&fontPx)[4];
	MainUiButton (&buttons)[kMainUiHitMax];
	int& buttonCount;
	const int& width;
	const int& height;
	const int& backdrop;
	const std::atomic_bool& underlay;
	const bool& mouseMode;
	const int& panel;
	int& focus;
	int& pressed;
	int& flyout;
	int& flyAnchor;
	int& customMenu;
	int& customPage;
	bool& inputSeed;
	int& notice;
	DWORD& popupAt;
	bool& resolving;
	unsigned& textRevision;
	bool& queryServers;
};
extern const MainUiHomeState g_mainUiHomeState;

void MainUiDispatch(int action);
void MainUiRestore();
void MainUiHubParameterized(int action, const char* parameter);
bool MainUiOpenNative(const char* command);
bool MainUiOpenLobbyPreset(const char* parameter);
void MainUiClearExpertPending();
void MainUiPushExpertDifficulty();
bool MainUiElementVisible(int action);
const wchar_t* MainUiElementText(int action);
void MainUiDrawElement(const MainUiLayoutSlot& slot, int x, int y, int w, int h);
void MainUiDrawAccentLine(const MainUiLayoutSlot& slot, int x, int y, int w, int h);
void MainUiDrawFriends(const MainUiLayoutSlot& slot, int x, int y, int w, int h, bool registration);
