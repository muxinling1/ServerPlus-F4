#pragma once
// Paint-thread VGUI access and stock HUD panel parking.
#include <Windows.h>
#include <cstdint>

constexpr int kHudVguiBagMax = 24;
constexpr int kPanelClientDll = 2;
constexpr int kSurfGetEmbeddedPanel = 6;
constexpr int kIPanelIsVisible = 15;
constexpr int kIPanelIsKeyboardInputEnabled = 33;
constexpr int kIPanelIsMouseInputEnabled = 34;
constexpr int kIPanelGetChildCount = 17;

struct HudVguiBag {
	unsigned int pan[kHudVguiBagMax];
	uint32_t identity[kHudVguiBagMax];
	int n;
	int x[kHudVguiBagMax], y[kHudVguiBagMax], w[kHudVguiBagMax], h[kHudVguiBagMax];
	bool saved[kHudVguiBagMax];
	bool parked[kHudVguiBagMax];
	bool wasVisible[kHudVguiBagMax];
};

extern void* g_ipanel;
extern HudVguiBag g_hvDmgRecord;
extern bool g_hvPanelFaulted;
extern int g_killFeedRecordTries;
extern DWORD g_killFeedRecordSearchAt;
extern bool g_killFeedRecordGaveUp;

bool HudVguiReady();
void* HudVguiMethod(int slot);
uint32_t HudVguiPanelIdentity(unsigned int p);
unsigned int HudVguiEnginePanel(int type);
unsigned int HudVguiEmbedded();
unsigned int HudVguiParent(unsigned int p);
unsigned int HudVguiChild(unsigned int p, int i);
int HudVguiChildCount(unsigned int p);
const char* HudVguiName(unsigned int p);
const char* HudVguiClass(unsigned int p);
bool HudVguiIsVisible(unsigned int p);
void HudVguiSetVisible(unsigned int p, bool vis);
void HudVguiGetPos(unsigned int p, int* x, int* y);
void HudVguiSetPos(unsigned int p, int x, int y);
void HudVguiSetSize(unsigned int p, int w, int h);
void HudVguiGetSize(unsigned int p, int* w, int* h);
struct HudVguiBagDiagnostics {
	unsigned int visibleCalls;
	unsigned int identityDrops;
	unsigned int totalIdentityDrops;
};

HudVguiBagDiagnostics HudVguiBagCounters();
void HudVguiResetChapterBagCounters();
bool HudVguiBagCheckCached(HudVguiBag* b, int at);
bool HudVguiBagKeepOwned(HudVguiBag* b);
bool HudVguiBagIdle(const HudVguiBag* b, bool hide);
void HudVguiBagClear(HudVguiBag* b);
void HudVguiBagAdd(HudVguiBag* b, unsigned int p);
void HudVguiApplyBag(HudVguiBag* b, bool hide);
void HudVguiVisitViewportLeaves(unsigned int root, void (*fn)(unsigned int));
bool HudVguiSearchContextOk();
bool HudVguiApplyContextOk();

int HudVguiFillKids(unsigned int root, unsigned int* out, int maxOut);

bool IdleSwapHudQuietActive();
bool IdleSwapDeferEntityHud(bool menuPreview);
