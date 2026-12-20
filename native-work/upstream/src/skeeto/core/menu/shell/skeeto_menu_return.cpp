#include "menu/shell/skeeto_menu_return.h"
#include "bus/helpers/skeeto_engine_helpers.h"

static MenuReturnFrame g_menuReturnStack[kMenuReturnStackCapacity]{};
static int g_menuReturnDepth = 0;
static std::atomic_bool g_menuReturnResetPending{ false };
static int g_menuDiscoveryAnchor = -1;
extern DWORD g_paintTid;

void MenuReturnReset() {
	if (g_paintTid && GetCurrentThreadId() != g_paintTid) {
		g_menuReturnResetPending.store(true, std::memory_order_release);
		return;
	}
	g_menuReturnDepth = 0;
	g_menuDiscoveryAnchor = -1;
	g_menuReturnResetPending.store(false, std::memory_order_release);
}

void MenuReturnApplyPending() {
	if (g_menuReturnResetPending.exchange(false, std::memory_order_acq_rel)) {
		g_menuReturnDepth = 0;
		g_menuDiscoveryAnchor = -1;
	}
}

int MenuDiscoveryAnchor() { return g_menuDiscoveryAnchor; }
void MenuDiscoverySetAnchor(int anchor) { g_menuDiscoveryAnchor = anchor; }

MenuReturnFrame* MenuReturnStackSlot(int depth) {
	return depth >= 0 && depth < kMenuReturnStackCapacity ? &g_menuReturnStack[depth] : nullptr;
}

int MenuReturnDepth() { return g_menuReturnDepth; }
void MenuReturnSetDepth(int d) { g_menuReturnDepth = d; }