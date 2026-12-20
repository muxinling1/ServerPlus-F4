#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

// Source console binding names and Win32 virtual keys.
WORD SourceBindingVirtualKey(const char* name);
const char* SourceBindingKeyName(int virtualKey);
