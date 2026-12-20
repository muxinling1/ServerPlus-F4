#pragma once

extern bool g_optMemoryHud;
extern bool g_memoryHudTexture;
extern bool g_memoryHudAbs;
extern int g_memoryHudAlign;
extern int g_memoryHudOffX;
extern int g_memoryHudOffY;
extern int g_memoryHudFont;
extern int g_memoryHudScale;
extern int g_memoryHudStyle;
extern int g_memoryHudInfo;
extern int g_memoryHudLayoutFont;

extern bool g_optSiPresenceTotal;
extern bool g_optSiPresenceSmoker;
extern bool g_optSiPresenceCommon;
extern bool g_siPresenceHudAbs;
extern int g_siPresenceHudAlign;
extern int g_siPresenceHudOffX;
extern int g_siPresenceHudOffY;
extern int g_siPresenceHudFont;
extern int g_siPresenceHudScale;
extern int g_siPresenceHudLayoutFont;

void MemoryHudSettingsResetDefaults();
void SiPresenceHudSettingsResetDefaults();
bool MemoryHudLoadSetting(const char* line, unsigned* currentKeys);
bool SiPresenceHudLoadSetting(const char* line);
void ClampMemoryHud();
void ClampSiPresenceHud();

struct BossPresenceSettings {
	bool tank = false, witch = false, absolute = false;
	int x = 0, y = 182, font = 18, scale = 100;
};
extern BossPresenceSettings g_bossPresence;
