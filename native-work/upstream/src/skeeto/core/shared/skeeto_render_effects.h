#pragma once
// Shared EF_NODRAW / render-mode / dissolve duration clamps.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>

constexpr int kEfNoDraw = 32;   // EF_NODRAW
constexpr int kRenderNone = 10;
constexpr int kDissMsMin = 200;
constexpr int kDissMsMax = 2000;
constexpr DWORD kDissRagCleanIntervalMs = 200; // ~cfg wait cadence
