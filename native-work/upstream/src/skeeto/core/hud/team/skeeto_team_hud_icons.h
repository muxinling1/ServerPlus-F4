#pragma once

// Equipment slot categories shared with teammate inventory and icon fallback.
const wchar_t* TeamHudWepLabel(int kind);
bool TeamHudIsNade(int kind);
bool TeamHudIsKit(int kind);
bool TeamHudIsPills(int kind);

// Paint-only. Letterbox keeps full standalone weapon silhouettes; DrawIconEx
// preserves the fill/crop path and optional native sprite route.
bool TeamHudTryDrawWepIconLetterbox(int x, int y, int w, int h, int kind, const char* meleeStem);
void TeamHudDrawWepIconLetterbox(int x, int y, int w, int h, int kind, const char* meleeStem);
void TeamHudDrawIcon(int x, int y, int w, int h, int kind, const char* meleeStem);
void TeamHudDrawIconEx(int x, int y, int w, int h, int kind, const char* meleeStem, bool dualPistols, bool vanillaOnly);
void TeamHudSetIconAlpha(int a); // 0..255 until reset to 255
void TeamHudSetIconMirror(bool on); // horizontal flip until reset to false
