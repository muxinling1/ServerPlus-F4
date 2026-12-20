#pragma once

#include "shared/skeeto_tex_xhair.h"

extern char g_texXhairList[kTexXhairMax][80];
extern int g_texXhairCount;
extern DWORD g_texXhairMissingUntil;
extern char g_texXhairMissingMat[80];

void TexXhairRefreshList();
int TexXhairIndexOf(const char* mat);
const char* TexXhairPickCurrent();