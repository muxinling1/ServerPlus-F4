#pragma once
// Shared KillFeed victim-kind helpers + glass fill used by KillFeed and chapter stats.
// No engine hooks; Surf* comes from skeeto_host.h at the include site.
#include "bus/skeeto_host.h"
#include "shared/skeeto_ui_text.h"

#include <cstring>

constexpr int kKfVicPlayer = 0, kKfVicHunter = 1, kKfVicSmoker = 2, kKfVicBoomer = 3,
	kKfVicSpitter = 4, kKfVicJockey = 5, kKfVicCharger = 6, kKfVicTank = 7, kKfVicWitch = 8;

extern int g_killFeedSiLang;

inline int KillFeedVicKind(const char* vn) {
	if (!vn || !vn[0]) return kKfVicPlayer;
	if (!_stricmp(vn, "Hunter")) return kKfVicHunter;
	if (!_stricmp(vn, "Smoker")) return kKfVicSmoker;
	if (!_stricmp(vn, "Boomer")) return kKfVicBoomer;
	if (!_stricmp(vn, "Spitter")) return kKfVicSpitter;
	if (!_stricmp(vn, "Jockey")) return kKfVicJockey;
	if (!_stricmp(vn, "Charger")) return kKfVicCharger;
	if (!_stricmp(vn, "Tank")) return kKfVicTank;
	if (!_stricmp(vn, "Witch")) return kKfVicWitch;
	return kKfVicPlayer;
}

inline const wchar_t* KillFeedVicLabel(int kind, const wchar_t* player) {
	const bool en = (UiHudLanguage(g_killFeedSiLang) == 0);
	switch (kind) {
	case kKfVicHunter: return en ? L"HUNTER" : L"猎人";
	case kKfVicSmoker: return en ? L"SMOKER" : L"舌头";
	case kKfVicBoomer: return en ? L"BOOMER" : L"胖子";
	case kKfVicSpitter: return en ? L"SPITTER" : L"口水";
	case kKfVicJockey: return en ? L"JOCKEY" : L"猴子";
	case kKfVicCharger: return en ? L"CHARGER" : L"牛";
	case kKfVicTank: return en ? L"TANK" : L"坦克";
	case kKfVicWitch: return en ? L"WITCH" : L"女巫";
	default: return player;
	}
}

inline void KillFeedVicRgb(int kind, int* r, int* g, int* b) {
	switch (kind) {
	case kKfVicSmoker: *r = 235; *g = 76; *b = 76; return;
	case kKfVicBoomer: *r = 185; *g = 210; *b = 80; return;
	case kKfVicHunter: *r = 92; *g = 151; *b = 255; return;
	case kKfVicSpitter: *r = 90; *g = 230; *b = 90; return;
	case kKfVicJockey: *r = 255; *g = 157; *b = 62; return;
	case kKfVicCharger: *r = 170; *g = 145; *b = 190; return;
	case kKfVicTank: *r = 255; *g = 186; *b = 150; return;
	case kKfVicWitch: *r = 255; *g = 150; *b = 170; return;
	default: *r = 210; *g = 214; *b = 226; return;
	}
}

inline void KillFeedDrawGlass(int x, int y, int w, int h, int a) {
	if (w < 8 || h < 6 || a <= 0) return;
	const int fade = w / 7;
	if (fade < 1) {
		SurfColor(8, 11, 18, a);
		SurfFill(x, y, x + w, y + h);
		return;
	}
	for (int i = 0; i < 6; ++i) {
		const int aa = a * (i + 1) / 7;
		SurfColor(8, 11, 18, aa);
		SurfFill(x + fade * i / 6, y, x + fade * (i + 1) / 6, y + h);
	}
	SurfColor(8, 11, 18, a);
	SurfFill(x + fade, y, x + w - fade, y + h);
	for (int i = 0; i < 6; ++i) {
		const int aa = a * (6 - i) / 7;
		SurfColor(8, 11, 18, aa);
		SurfFill(x + w - fade + fade * i / 6, y,
			x + w - fade + fade * (i + 1) / 6, y + h);
	}
	SurfColor(210, 226, 255, a * 28 / 255);
	SurfFill(x + fade, y, x + w - fade, y + 1);
}
