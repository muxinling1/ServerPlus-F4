#pragma once
#include <atomic>
#include <cwchar>

struct MenuReturnFrame {
	int parentPage;
	int parentSub;
	int parentNavSelection;
	int childPage;
	int discoveryAnchor;
	wchar_t discoveryQuery[65];
};

constexpr int kMenuReturnStackCapacity = 16;

void MenuReturnReset();
void MenuReturnApplyPending();
int MenuDiscoveryAnchor();
void MenuDiscoverySetAnchor(int anchor);
MenuReturnFrame* MenuReturnStackSlot(int depth);
int MenuReturnDepth();
void MenuReturnSetDepth(int depth);