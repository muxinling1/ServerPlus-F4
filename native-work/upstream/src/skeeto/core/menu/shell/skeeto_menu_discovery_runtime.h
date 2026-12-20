#pragma once
#include "menu/shell/skeeto_menu_return.h"
#include <Windows.h>

constexpr int kMenuDiscoveryPerPage = 5;

void MenuDiscoveryCopyQuery(wchar_t* out, size_t cap);
bool MenuDiscoveryPage(int page);
int MenuDiscoveryRows(int page);
int MenuDiscoveryPageCount(int page);
void MenuDiscoveryLayout();
bool MenuDiscoveryRequest(bool newSearch);
void MenuDiscoveryRestore(const MenuReturnFrame& frame);
bool MenuDiscoveryOwnsFocus(HWND foreground);
void MenuDiscoveryCancelInput();
void MenuDiscoveryPump();
void MenuDiscoveryKey(int digit);
const wchar_t* MenuDiscoveryHeading(const wchar_t* original);
void MenuDiscoveryFit(wchar_t* text, int width);
int MenuDiscoveryWidth();
