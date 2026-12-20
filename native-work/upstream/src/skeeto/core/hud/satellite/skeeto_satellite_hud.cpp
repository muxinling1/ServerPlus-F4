#include "bus/helpers/skeeto_surf_helpers.h"
#include "hud/shared/skeeto_interaction_skin.h"
#include "hud/ammo/skeeto_overlay_frame.h"
#include "shared/skeeto_ui_text.h"
#include "hud/satellite/skeeto_hud.h"
#include "clientux/listen/skeeto_listen_local.h"
#include "clientux/listen/skeeto_listen_local_externs.h"
#include "clientux/combat/skeeto_si_health.h"
#include "clientux/combat/skeeto_hit_feedback.h"
#include <climits>
#include "settings/skeeto_cap_hud_settings.h"
#include "hud/satellite/skeeto_satellite_hud_entity.h"
#include "hud/satellite/skeeto_satellite_hud_paint.h"
#include "hud/world/skeeto_world_notice_boss.h"
#include "settings/skeeto_settings_registry.h"
#include "bus/helpers/skeeto_memread.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"
#include "shared/skeeto_runtime.h"
#include <Windows.h>
#include <atomic>
#include <cmath>
#include <cstring>
#include <cstdio>

static SurfOwnedHudFont damageSourceHudFontSlot;
static SurfOwnedHudFont friendlyFireHudFontSlot;
static SurfOwnedHudFont tankTargetHudFontSlot;
static SurfOwnedHudFont siAggroHudFontSlot;
static SurfOwnedHudFont witchRageHudFontSlot;
static SurfOwnedHudFont witchHpHudFontSlot;
static SurfOwnedHudFont bossDmgBoardFontSlot;
static SurfOwnedHudFont igniteHudFontSlot;

// Screen satellite HUDs (default off).

int g_tankTargetHudAlign = 4;
int g_tankTargetHudOffX = 0;
int g_tankTargetHudOffY = 48;
int g_tankTargetHudFont = 20;
int g_tankTargetHudScale = 100;
bool g_tankTargetHudAbs = false;
struct TankTargetHudRow {
	wchar_t targetName[24];
	bool localTarget;
};
static constexpr int kTankTargetHudMaxRows = 4;
static TankTargetHudRow g_tankTargetHudRows[kTankTargetHudMaxRows]{};
static int g_tankTargetHudRowCount = 0;
static DWORD g_tankTargetHudNextSampleAt = 0;
bool g_damageSourceHudAbs = false;
int g_damageSourceHudAlign = 1;
int g_damageSourceHudOffX = 20;
int g_damageSourceHudOffY = 64;
int g_damageSourceHudFont = 18;
int g_damageSourceHudScale = 100;
static constexpr int kDamageSourceHudMaxRows = 5;
struct DamageSourceHudRow {
	int attackerEnt;
	int damage;
	DWORD until;
	wchar_t name[32];
};
static DamageSourceHudRow g_damageSourceHudRows[kDamageSourceHudMaxRows]{};
bool g_friendlyFireHudAll = false;
bool g_optFriendlyFireReverseCompat = false;
bool g_friendlyFireHudAbs = false;
int g_friendlyFireHudAlign = 1;
int g_friendlyFireHudOffX = 20;
int g_friendlyFireHudOffY = 96;
int g_friendlyFireHudFont = 18;
int g_friendlyFireHudScale = 100;
static constexpr int kFriendlyFireHudMaxRows = 4;
struct FriendlyFireHudRow {
	int attackerId, victimId;
	int damage;
	DWORD lastHit;
	wchar_t attacker[32], victim[32];
};
static FriendlyFireHudRow g_friendlyFireHudRows[kFriendlyFireHudMaxRows]{};

void TankTargetHudResetPos() {
	g_tankTargetHudAlign = 4;
	g_tankTargetHudOffX = 0;
	g_tankTargetHudOffY = 48;
	g_tankTargetHudAbs = false;
}

void InteractHudResetPos() {
	g_optInteractHudAlign = 4;
	g_interactHudOffX = 0;
	g_interactHudOffY = 168;
	g_optInteractHudAbs = false;
}
void DamageSourceHudResetPos() {
	g_damageSourceHudAlign = 1;
	g_damageSourceHudOffX = 20;
	g_damageSourceHudOffY = 64;
	g_damageSourceHudAbs = false;
}

void DamageSourceHudNudgeScreen(int dx, int dy) {
	HudNudgeAbs(&g_damageSourceHudAbs, &g_damageSourceHudOffX,
		&g_damageSourceHudOffY, g_damageSourceHudAlign, dx, dy);
}

void DamageSourceHudClamp() {
	if (g_damageSourceHudMode != 0 && g_damageSourceHudMode != 1) g_damageSourceHudMode = 0;
	if (g_damageSourceHudAlign < 0 || g_damageSourceHudAlign > 5) g_damageSourceHudAlign = 1;
	g_damageSourceHudScale = HudClampScale(g_damageSourceHudScale);
	HudClampFont(&g_damageSourceHudFont);
	if (g_damageSourceHudAbs) {
		if (g_damageSourceHudOffX < 0) g_damageSourceHudOffX = 0;
		if (g_damageSourceHudOffX > 7680) g_damageSourceHudOffX = 7680;
		if (g_damageSourceHudOffY < 0) g_damageSourceHudOffY = 0;
		if (g_damageSourceHudOffY > 4320) g_damageSourceHudOffY = 4320;
	} else {
		if (g_damageSourceHudOffX < -400) g_damageSourceHudOffX = -400;
		if (g_damageSourceHudOffX > 600) g_damageSourceHudOffX = 600;
		if (g_damageSourceHudOffY < -400) g_damageSourceHudOffY = -400;
		if (g_damageSourceHudOffY > 600) g_damageSourceHudOffY = 600;
	}
}

void DamageSourceHudClear() {
	memset(g_damageSourceHudRows, 0, sizeof(g_damageSourceHudRows));
}

static void DamageSourceHudResolveName(int attackerEnt, wchar_t* out, size_t cap) {
	if (!out || cap <= 0) return;
	out[0] = 0;
	if (attackerEnt > 0 && attackerEnt <= 64) {
		PlayerInfo pi{};
		if (EngPlayerInfo(attackerEnt, &pi) && pi.name[0])
			MultiByteToWideChar(CP_UTF8, 0, pi.name, -1, out, (int)cap);
	}
	if (out[0]) return;
	const char* className = attackerEnt > 0 && attackerEnt < 2048
		? EntNetClassName(attackerEnt) : nullptr;
	const wchar_t* fallback = UiText(UiId::DamageSourceHudEnvironment, L"环境 / 未知来源");
	if (className && (!_stricmp(className, "Infected") || !_stricmp(className, "C_Infected")))
		fallback = UiText(UiId::DamageSourceHudCommon, L"普通感染者");
	else if (attackerEnt > 0 && attackerEnt <= 64 && g_offTeam >= 0 && g_offZombieClass >= 0) {
		void* attacker = EntGet(attackerEnt);
		int team = 0, zombieClass = 0;
		if (TankTargetHudReadInt(attacker, g_offTeam, &team) && team == 3
			&& TankTargetHudReadInt(attacker, g_offZombieClass, &zombieClass)) {
			switch (zombieClass) {
			case 1: fallback = UiText(UiId::TabBoardZcSmoker, L"Smoker"); break;
			case 2: fallback = UiText(UiId::TabBoardZcBoomer, L"Boomer"); break;
			case 3: fallback = UiText(UiId::TabBoardZcHunter, L"Hunter"); break;
			case 4: fallback = UiText(UiId::TabBoardZcSpitter, L"Spitter"); break;
			case 5: fallback = UiText(UiId::TabBoardZcJockey, L"Jockey"); break;
			case 6: fallback = UiText(UiId::TabBoardZcCharger, L"Charger"); break;
			case 8: fallback = L"Tank"; break;
			}
		}
	}
	else if (className && (!_stricmp(className, "Witch") || !_stricmp(className, "C_Witch")))
		fallback = L"Witch";
	else if (className && (!_stricmp(className, "Tank") || !_stricmp(className, "CTank")))
		fallback = L"Tank";
	wcsncpy_s(out, cap, fallback, _TRUNCATE);
}

void DamageSourceHudOnEvent(int attackerEnt, int damage) {
	if (!g_optDamageSourceHud || damage <= 0) return;
	const DWORD now = GetTickCount();
	wchar_t name[32]{};
	DamageSourceHudResolveName(attackerEnt, name, _countof(name));
	int slot = -1;
	for (int i = 0; i < kDamageSourceHudMaxRows; ++i) {
		DamageSourceHudRow& row = g_damageSourceHudRows[i];
		if (row.until > now && row.attackerEnt == attackerEnt && !wcscmp(row.name, name)) {
			slot = i;
			break;
		}
		if (slot < 0 && row.until <= now) slot = i;
	}
	if (slot < 0) {
		slot = 0;
		for (int i = 1; i < kDamageSourceHudMaxRows; ++i)
			if (g_damageSourceHudRows[i].until < g_damageSourceHudRows[slot].until) slot = i;
	}
	DamageSourceHudRow& row = g_damageSourceHudRows[slot];
	if (row.attackerEnt != attackerEnt || wcscmp(row.name, name) || row.until <= now) {
		row = {};
		row.attackerEnt = attackerEnt;
		wcsncpy_s(row.name, name, _TRUNCATE);
	}
	if (damage > 0x7fffffff - row.damage) row.damage = 0x7fffffff;
	else row.damage += damage;
	row.until = now + 3000u;
}

void DamageSourceHudPaint() {
	// Demo rows for own page AND peer layout preview (see HudLayoutSubPage rules).
	const bool preview = HudMenuPage(kMenuPageDamageSourceHud)
		|| HudLayoutPeer(g_optDamageSourceHud, kMenuPageDamageSourceHud);
	if (!HudWantsDraw(g_optDamageSourceHud, kMenuPageDamageSourceHud)) return;
	if (!preview && (!g_engine || !EngInGame() || EngDrawingLoading())) {
		DamageSourceHudClear();
		return;
	}
	if (!MenuEnsureSurf()) return;
	DamageSourceHudClamp();
	const int sc = g_damageSourceHudScale;
	const int fontPx = HudScalePx(g_damageSourceHudFont, sc);
	const unsigned long font = HudAcquireLayoutFont(fontPx, damageSourceHudFontSlot, 750);
	if (!font) return;
	const DWORD now = GetTickCount();
	DamageSourceHudRow previewRow{};
	if (preview) {
		previewRow.attackerEnt = 2;
		previewRow.damage = 12;
		previewRow.until = now + 1;
		wcsncpy_s(previewRow.name, UiText(UiId::DamageSourceHudPreviewName, L"Coach"), _TRUNCATE);
	}
	const DamageSourceHudRow* rows = preview ? &previewRow : g_damageSourceHudRows;
	int count = preview ? 1 : 0;
	if (!preview) {
		for (int i = 0; i < kDamageSourceHudMaxRows; ++i) {
			if (rows[i].until && now >= rows[i].until) g_damageSourceHudRows[i] = {};
			else if (rows[i].until) ++count;
		}
	}
	if (count <= 0) return;
	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh)) return;
	const int padX = HudScalePx(12, sc), padY = HudScalePx(8, sc);
	const int textW = HudScalePx(260, sc);
	const int titleH = fontPx + HudScalePx(5, sc), rowH = fontPx + HudScalePx(6, sc);
	const int panelW = padX * 2 + textW, panelH = padY * 2 + titleH + 4 + count * rowH;
	int x = 0, y = 0;
	HudFinalizePos(&g_damageSourceHudAbs, &g_damageSourceHudOffX, &g_damageSourceHudOffY,
		g_damageSourceHudAlign, sw, sh, panelW, panelH, &x, &y);
	const COLORREF accent = RGB(255, 76, 66);
	HudPanelShadow(x, y, panelW, panelH);
	HudGlassBody(x, y, panelW, panelH);
	HudCornerBrackets(x, y, panelW, panelH, 8, accent, preview ? 200 : 145);
	const int tx = x + padX;
	int ty = y + padY;
	SurfTextAt(font, tx, ty, RGB(255, 145, 132), UiText(UiId::DamageSourceHudTitle, L"伤害来源"));
	ty += titleH + 4;
	for (int i = 0; i < (preview ? 1 : kDamageSourceHudMaxRows); ++i) {
		const DamageSourceHudRow& row = rows[i];
		if (!row.until) continue;
		wchar_t line[80]{};
		swprintf_s(line, _countof(line), UiText(UiId::DamageSourceHudRow, L"%s  -%d HP"), row.name, row.damage);
		while (wcslen(line) > 3 && SurfTextWFont(font, line) > textW - HudScalePx(4, sc))
			line[wcslen(line) - 1] = 0;
		SurfTextAt(font, tx, ty, RGB(242, 244, 248), line);
		ty += rowH;
	}
}

void FriendlyFireHudResetPos() {
	g_friendlyFireHudAlign = 1;
	g_friendlyFireHudOffX = 20;
	g_friendlyFireHudOffY = 96;
	g_friendlyFireHudAbs = false;
}

void FriendlyFireHudNudgeScreen(int dx, int dy) {
	HudNudgeAbs(&g_friendlyFireHudAbs, &g_friendlyFireHudOffX,
		&g_friendlyFireHudOffY, g_friendlyFireHudAlign, dx, dy);
}

void FriendlyFireHudClamp() {
	if (g_friendlyFireHudAlign < 0 || g_friendlyFireHudAlign > 5) g_friendlyFireHudAlign = 1;
	g_friendlyFireHudScale = HudClampScale(g_friendlyFireHudScale);
	HudClampFont(&g_friendlyFireHudFont);
	if (g_friendlyFireHudAbs) {
		if (g_friendlyFireHudOffX < 0) g_friendlyFireHudOffX = 0;
		if (g_friendlyFireHudOffX > 7680) g_friendlyFireHudOffX = 7680;
		if (g_friendlyFireHudOffY < 0) g_friendlyFireHudOffY = 0;
		if (g_friendlyFireHudOffY > 4320) g_friendlyFireHudOffY = 4320;
	} else {
		if (g_friendlyFireHudOffX < -400) g_friendlyFireHudOffX = -400;
		if (g_friendlyFireHudOffX > 600) g_friendlyFireHudOffX = 600;
		if (g_friendlyFireHudOffY < -400) g_friendlyFireHudOffY = -400;
		if (g_friendlyFireHudOffY > 600) g_friendlyFireHudOffY = 600;
	}
}

void FriendlyFireHudClear() {
	memset(g_friendlyFireHudRows, 0, sizeof(g_friendlyFireHudRows));
}

static bool FriendlyFireName(const PlayerInfo& player, wchar_t (&name)[32]) {
	const int length = (int)strnlen_s(player.name, sizeof(player.name));
	return length > 0 && length < 32 && MultiByteToWideChar(CP_UTF8, 0, player.name, length, name, 31) > 0;
}

void FriendlyFireHudOnEvent(const PlayerInfo& attacker, const PlayerInfo& victim, bool localAttacker, int damage) {
	const DWORD now = GetTickCount();
	FriendlyFireHudRow* slot = &g_friendlyFireHudRows[0];
	for (auto& row : g_friendlyFireHudRows) {
		if (row.attackerId == attacker.userid && row.victimId == victim.userid) {
			if (now - row.lastHit < 450u) {
				row.damage = damage > INT_MAX - row.damage ? INT_MAX : row.damage + damage;
				row.lastHit = now;
				return;
			}
			slot = &row;
			break;
		}
		if (slot->damage && (!row.damage || now - row.lastHit > now - slot->lastHit))
			slot = &row;
	}
	FriendlyFireHudRow hit{};
	if (!FriendlyFireName(victim, hit.victim) || (!localAttacker && !FriendlyFireName(attacker, hit.attacker))) return;
	hit.attackerId = attacker.userid;
	hit.victimId = victim.userid;
	hit.lastHit = now;
	hit.damage = damage;
	*slot = hit;
}

// Reserve the damage suffix and verb first. Short names donate their unused
// space to the other player. Never cut a UTF-16 surrogate pair in half.
static void FriendlyFireFitName(unsigned long font, wchar_t* name, int budget) {
	int low = 0, high = (int)wcslen(name);
	while (low < high) {
		const int mid = (low + high + 1) / 2;
		const wchar_t saved = name[mid];
		name[mid] = 0;
		const int width = SurfTextWFont(font, name);
		name[mid] = saved;
		if (width <= budget) low = mid;
		else high = mid - 1;
	}
	if (low && IS_HIGH_SURROGATE(name[low - 1])) --low;
	name[low] = 0;
}

static void FriendlyFireFormatRow(const FriendlyFireHudRow& row, unsigned long font, int width, wchar_t (&line)[96]) {
	const bool peer = row.attacker[0] != 0;
	const wchar_t* format = peer ? UiText(UiId::FriendlyFireHudTeamRow, L"%s 黑了 %s  %d HP")
		: UiText(UiId::FriendlyFireHudRow, L"你黑了 %s  %d HP");
	auto formatLine = [&](const wchar_t* attacker, const wchar_t* victim) {
		if (peer) swprintf_s(line, _countof(line), format, attacker, victim, row.damage);
		else swprintf_s(line, _countof(line), format, victim, row.damage);
	};
	formatLine(row.attacker, row.victim);
	if (SurfTextWFont(font, line) <= width) return;
	formatLine(L"", L"");
	const int available = width - SurfTextWFont(font, line);
	wchar_t attacker[32], victim[32];
	wcscpy_s(attacker, row.attacker);
	wcscpy_s(victim, row.victim);
	int victimBudget = available;
	if (peer) {
		const int victimWidth = SurfTextWFont(font, victim);
		const int attackerBudget = available - (victimWidth < available / 2 ? victimWidth : available / 2);
		FriendlyFireFitName(font, attacker, attackerBudget);
		victimBudget -= SurfTextWFont(font, attacker);
	}
	FriendlyFireFitName(font, victim, victimBudget);
	formatLine(attacker, victim);
}

void FriendlyFireHudPaint() {
	// Demo rows for own page AND peer layout preview (see HudLayoutSubPage rules).
	const bool preview = HudMenuPage(kMenuPageFriendlyFireHud)
		|| HudLayoutPeer(g_optFriendlyFireHud, kMenuPageFriendlyFireHud);
	if (!HudWantsDraw(g_optFriendlyFireHud, kMenuPageFriendlyFireHud)) return;
	if (!preview && (!g_engine || !EngInGame() || EngDrawingLoading())) {
		FriendlyFireHudClear();
		return;
	}
	if (!MenuEnsureSurf()) return;
	FriendlyFireHudClamp();
	const int sc = g_friendlyFireHudScale;
	const int fontPx = HudScalePx(g_friendlyFireHudFont, sc);
	const unsigned long font = HudAcquireLayoutFont(fontPx, friendlyFireHudFontSlot, 750);
	if (!font) return;
	const DWORD now = GetTickCount();
	FriendlyFireHudRow previewRow{};
	if (preview) {
		previewRow.damage = 12;
		if (g_friendlyFireHudAll) wcscpy_s(previewRow.attacker, L"Nick");
		wcsncpy_s(previewRow.victim, UiText(UiId::FriendlyFireHudPreviewName, L"Coach"), _TRUNCATE);
	}
	const FriendlyFireHudRow* rows = preview ? &previewRow : g_friendlyFireHudRows;
	int count = preview ? 1 : 0;
	if (!preview) {
		for (int i = 0; i < kFriendlyFireHudMaxRows; ++i) {
			if (!rows[i].damage) continue;
			if (now - rows[i].lastHit >= 2200u) g_friendlyFireHudRows[i] = {};
			else ++count;
		}
	}
	if (count <= 0) return;
	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh)) return;
	const int padX = HudScalePx(12, sc), padY = HudScalePx(8, sc);
	const int preferred = HudScalePx(g_friendlyFireHudAll ? 390 : 300, sc);
	const int textW = preferred < sw - padX * 2 ? preferred : sw - padX * 2;
	const int titleH = fontPx + HudScalePx(5, sc), rowH = fontPx + HudScalePx(6, sc);
	const int panelW = padX * 2 + textW, panelH = padY * 2 + titleH + 4 + count * rowH;
	int x = 0, y = 0;
	HudFinalizePos(&g_friendlyFireHudAbs, &g_friendlyFireHudOffX, &g_friendlyFireHudOffY,
		g_friendlyFireHudAlign, sw, sh, panelW, panelH, &x, &y);
	const COLORREF accent = RGB(255, 190, 48);
	HudPanelShadow(x, y, panelW, panelH);
	HudGlassBody(x, y, panelW, panelH);
	HudCornerBrackets(x, y, panelW, panelH, 8, accent, preview ? 210 : 155);
	const int tx = x + padX;
	int ty = y + padY;
	SurfTextAt(font, tx, ty, RGB(255, 205, 88), UiText(UiId::FriendlyFireHudTitle, L"黑枪伤害提示"));
	ty += titleH + 4;
	for (int i = 0; i < (preview ? 1 : kFriendlyFireHudMaxRows); ++i) {
		const FriendlyFireHudRow& row = rows[i];
		if (!row.damage) continue;
		wchar_t line[96]{};
		FriendlyFireFormatRow(row, font, textW - HudScalePx(4, sc), line);
		SurfTextAt(font, tx, ty, RGB(255, 239, 205), line);
		ty += rowH;
	}
}

static unsigned long g_capHudFontId = 0;
static int g_capHudFontTall = 0;
static unsigned long g_capHudFontSmId = 0;
static int g_capHudFontSmTall = 0;

void CapHudInvalidateFont() {
	g_capHudFontId = 0;
	g_capHudFontTall = 0;
	g_capHudFontSmId = 0;
	g_capHudFontSmTall = 0;
}

void ReviveHudInvalidateFont() {
	g_revHudFontId = 0;
	g_revHudFontTall = 0;
	g_revHudFontSmId = 0;
	g_revHudFontSmTall = 0;
}

void CapHudEnsureFonts() {
	ClampCapHud();
	const int flags = kFontFlagAntiAlias | kFontFlagDropShadow | kFontFlagOutline;
	int sm = g_capHudSettings.font * 3 / 4;
	if (sm < 15) sm = 15;
	const int mainWant = HudFontPx(g_capHudSettings.font), smWant = HudFontPx(sm);
	if (!g_capHudFontId || g_capHudFontTall != mainWant) {
		static SurfOwnedHudFont captureFont;
		unsigned long f = SurfAcquireOwnedHudFont(captureFont, mainWant, 800, flags);
		if (f) { g_capHudFontId = f; g_capHudFontTall = mainWant; }
	}
	if (!g_capHudFontSmId || g_capHudFontSmTall != smWant) {
		static SurfOwnedHudFont captureSmallFont;
		unsigned long f = SurfAcquireOwnedHudFont(captureSmallFont, smWant, 650, kFontFlagAntiAlias | kFontFlagDropShadow);
		if (f) { g_capHudFontSmId = f; g_capHudFontSmTall = smWant; }
	}
}

void ReviveHudEnsureFonts() {
	ClampReviveHud();
	const int flags = kFontFlagAntiAlias | kFontFlagDropShadow | kFontFlagOutline;
	int sm = g_revHudFont * 3 / 4;
	if (sm < 15) sm = 15;
	const int mainWant = HudFontPx(g_revHudFont), smWant = HudFontPx(sm);
	if (!g_revHudFontId || g_revHudFontTall != mainWant) {
		static SurfOwnedHudFont reviveFont;
		unsigned long f = SurfAcquireOwnedHudFont(reviveFont, mainWant, 800, flags);
		if (f) { g_revHudFontId = f; g_revHudFontTall = mainWant; }
	}
	if (!g_revHudFontSmId || g_revHudFontSmTall != smWant) {
		static SurfOwnedHudFont reviveSmallFont;
		unsigned long f = SurfAcquireOwnedHudFont(reviveSmallFont, smWant, 650, kFontFlagAntiAlias | kFontFlagDropShadow);
		if (f) { g_revHudFontSmId = f; g_revHudFontSmTall = smWant; }
	}
}

void CapHudPaint() {
	const bool preview = HudMenuPage(23);
	if (IdleSwapDeferEntityHud(preview)) return;
	if (!HudWantsDraw(g_capHudSettings.enabled, 23)) return;
	if (!g_run.load(std::memory_order_relaxed)) return;
	if (!SkeetoFeaturesOn()) return;
	if (!g_engine || !EngInGame() || EngDrawingLoading()) return;
	if (!MenuEnsureSurf()) return;
	CapHudEnsureFonts();
	if (!g_capHudFontId) return;
	TeamHudEnsureFonts();
	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh)) return;

	const int sc = g_capHudSettings.scale;

	struct Row { const TeamHudSlot* s; };
	Row rows[kTeamHudMax + 1]{};
	int n = 0;
	auto pushRow = [&](const TeamHudSlot& sl) {
		if (!sl.present || sl.dead || !sl.cap) return;
		if (n < kTeamHudMax + 1) rows[n++].s = &sl;
	};
	pushRow(g_teamHudLocal);
	for (int i = 0; i < kTeamHudMax; ++i)
		pushRow(g_teamHudSlots[i]);
	const bool fake = (preview || HudLayoutPeer(g_capHudSettings.enabled, 23)) && n == 0;
	const int shown = fake ? 4 : n;
	if (shown <= 0) return;

	const int padX = HudScalePx(12, sc);
	const int padY = HudScalePx(8, sc);
	const int icon = HudScalePx(36, sc);
	const int h1 = HudScalePx(g_capHudSettings.layoutFont, sc) + 2;
	const int h2 = HudScalePx(HudSmLayoutBase(g_capHudSettings.layoutFont), sc) + 2;
	const int rowH = (icon > h1 + h2 + HudScalePx(4, sc)) ? icon : (h1 + h2 + HudScalePx(4, sc));
	const int innerW = HudScalePx(360, sc);
	const int panelW = padX * 2 + innerW;
	const int rowBoxH = rowH + padY * 2;
	const int panelH = shown * rowBoxH + (shown - 1) * HudScalePx(8, sc);

	int x = 0, y = 0;
	HudFinalizePos(&g_capHudSettings.absolute, &g_capHudSettings.offsetX, &g_capHudSettings.offsetY, g_capHudSettings.align, sw, sh, panelW, panelH, &x, &y);
	const int tx = x + padX;
	int ty = y + padY;

	for (int r = 0; r < shown; ++r) {
		int cap = kTeamCapHunter;
		bool hanging = false;
		wchar_t who[40]{};
		wchar_t verb[40]{};
		if (fake) {
			static const int kPreviewCaps[4] = {
				kTeamCapHunter, kTeamCapJockey, kTeamCapSmoker, kTeamCapChargerPummel
			};
			static const wchar_t* kPreviewNames[4] = { L"Ellis", L"Rochelle", L"Nick", L"Coach" };
			cap = kPreviewCaps[r];
			swprintf_s(who, 40, L"%s", kPreviewNames[r]);
			wcsncpy(verb, TeamHudCapVerb(cap, false), 39);
			verb[39] = 0;
			hanging = false;
		} else {
			const TeamHudSlot& s = *rows[r].s;
			cap = s.cap;
			hanging = s.hanging;
			StatusHudNameId(who, 40, s.name, s.userid, false);
			wcsncpy(verb, TeamHudCapVerb(s.cap, s.hanging), 39);
			verb[39] = 0;
		}
		const COLORREF cc = CapHudColor(cap);
		const int rowX = x;
		const int rowY = ty - padY;
		const int rowW = panelW;
		HudPanelShadow(rowX, rowY, rowW, rowBoxH);
		SurfColor(8, 10, 16, 92);
		SurfFill(rowX, rowY, rowX + rowW, rowY + rowBoxH);
		SurfColor(GetRValue(cc), GetGValue(cc), GetBValue(cc), 34);
		SurfFill(rowX + 1, rowY + 1, rowX + rowW - 1, rowY + rowBoxH - 1);
		SurfColor(GetRValue(cc), GetGValue(cc), GetBValue(cc), 215);
		SurfFill(rowX, rowY, rowX + 3, rowY + rowBoxH);
		HudCornerBrackets(rowX, rowY, rowW, rowBoxH, 9, cc, preview ? 190 : 125);
		const int iconX = tx;
		const int iconY = ty + (rowH - icon) / 2;
		TeamHudSlot faceSl{};
		if (fake) {
			faceSl.character = r == 0 ? 1 : 2;
			faceSl.cap = cap;
		} else {
			faceSl = *rows[r].s;
		}
		TeamHudPaintFaceAt(faceSl, 0, iconX, iconY, icon, false);
		const int textX = tx + icon + 10;
		SurfTextAt(g_capHudFontId, textX, ty, RGB(255, 236, 228), who);
		if (g_capHudFontSmId)
			SurfTextAt(g_capHudFontSmId, textX, ty + h1, cc, verb);
		(void)hanging;
		ty += rowBoxH + 8;
	}
}

// Screen HUD: the local player's own interaction progress (revive, heal, refuel, hold-E interactions).
// Same visual language as the world notice bar, but laid out through the standard custom-HUD position,
// scale and font settings, so it can be moved and sized like every other screen HUD. Its own menu page
// draws a preview even without an interaction, which is what makes positioning possible.
int g_selfInteractionStyle = interaction_hud::kDefaultStyle;
static unsigned long g_interactHudFontId = 0;
static int g_interactHudFontPx = 0;

void InteractHudDropFont() {
	g_interactHudFontId = 0;
	g_interactHudFontPx = 0;
}

void InteractHudPaint() {
	const bool preview = HudMenuPage(66);   // its own settings page, kMenuPageInteractHud in proxy
	if (!HudWantsDraw(g_optInteractHud, 66)) return;
	if (!g_run.load(std::memory_order_relaxed) || !SkeetoFeaturesOn()) return;
	if (!g_engine || !EngInGame() || EngDrawingLoading()) return;
	if (!MenuEnsureSurf()) return;
	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh) || sw <= 0 || sh <= 0) return;

	float frac = -1.f, remain = -1.f;
	const int local = EngLocal();
	if (local >= 1) {
		void* e = EntGet(local);
		if (EntReadable(e)) frac = TeamHudReadProgressFrac(e, &remain);
	}
	if (frac < 0.f) {
		if (!preview) return;   // not interacting: nothing to draw
		frac = 0.62f;           // preview while its own page is open, so it can be positioned
		remain = 1.4f;
	}
	if (frac > 1.f) frac = 1.f;

	const int sc = g_interactHudScale;
	const int w = HudScalePx(86, sc);
	const int h = HudScalePx(9, sc);
	const int pad = HudScalePx(3, sc);
	const int fontPx = HudScalePx(g_interactHudFont, sc);
	if (!g_interactHudFontId || g_interactHudFontPx != fontPx) {
		g_interactHudFontPx = fontPx;
		static SurfOwnedHudFont interactFont;
		g_interactHudFontId = SurfAcquireOwnedHudFont(interactFont, fontPx, 700,
			kFontFlagAntiAlias | kFontFlagDropShadow);
	}
	if (!g_interactHudFontId) return;

	wchar_t text[40]{};
	swprintf_s(text, 40, UiText(UiId::TextInteractHudLabel, L"互动进度  %.1fs"),
		remain > 0.f ? remain : 0.f);
	const int tw = SurfTextWFont(g_interactHudFontId, text);
	if (g_selfInteractionStyle == interaction_hud::kPrintStyle) {
		const int width = (std::max)(tw+pad*2,HudScalePx(210,sc));
		int x=0, y=0;
		HudFinalizePos(&g_optInteractHudAbs,&g_interactHudOffX,&g_interactHudOffY,
			g_optInteractHudAlign,sw,sh,width,fontPx+h+pad*3,&x,&y);
		SurfTextAt(g_interactHudFontId,x+(width-tw)/2,y,RGB(255,239,208),text);
		interaction_hud::DrawPrint(x+pad,y+fontPx+2*pad,width-pad*2,h,frac);
		return;
	}
	if (const auto skin = interaction_hud::Resolve(g_selfInteractionStyle)) {
		const int minimumW = HudScalePx(180, sc);
		const int textW = tw + tw / 4 + HudScalePx(16, sc);
		const int plateW = minimumW > textW ? minimumW : textW;
		const int plateH = interaction_hud::Height(skin, plateW);
		const bool labelInside = g_selfInteractionStyle == 2;
		const int labelAbove = labelInside ? 0 : fontPx + HudScalePx(3, sc);
		if (plateW <= sw && plateH + labelAbove <= sh) {
			int px = 0, py = 0;
			HudFinalizePos(&g_optInteractHudAbs, &g_interactHudOffX, &g_interactHudOffY,
				g_optInteractHudAlign, sw, sh, plateW, plateH + labelAbove, &px, &py);
			if (interaction_hud::Draw(skin, px, py + labelAbove, plateW, plateH, frac)) {
				const int labelY = labelInside ? py + (plateH * 61 / 100 - fontPx) / 2 : py;
				SurfTextAt(g_interactHudFontId, px + (plateW - tw) / 2, labelY,
					RGB(249, 245, 255), text);
				return;
			}
		}
	}
	const int labelH = fontPx + HudScalePx(4, sc);
	const int panelW = w + HudScalePx(20, sc);
	const int panelH = labelH + HudScalePx(6, sc) + h + pad * 2;
	int x = 0, y = 0;
	HudFinalizePos(&g_optInteractHudAbs, &g_interactHudOffX, &g_interactHudOffY,
		g_optInteractHudAlign, sw, sh, panelW, panelH, &x, &y);
	const int cx = x + panelW / 2;
	const int bx = cx - w / 2;
	const int barY = y + pad + labelH + HudScalePx(6, sc);

	SurfTextAt(g_interactHudFontId, cx - tw / 2, y + pad, RGB(118, 235, 248), text);

	SurfColor(3, 10, 15, 205);
	TeamHudFillChamfer(bx - pad, barY - pad, w + pad * 2, h + pad * 2, HudScalePx(7, sc));
	SurfColor(39, 70, 82, 235);
	TeamHudFillChamfer(bx, barY, w, h, HudScalePx(5, sc));
	const int fill = (int)(w * frac + 0.5f);
	if (fill > 0) {
		SurfColor(50, 220, 242, 245);
		SurfFill(bx, barY, bx + fill, barY + h);
		SurfColor(210, 255, 255, 210);
		SurfFill(bx, barY, bx + fill, barY + HudScalePx(2, sc));
	}
	SurfColor(92, 238, 255, 225);
	SurfLine(bx - HudScalePx(7, sc), barY + h / 2, bx - HudScalePx(2, sc), barY + h / 2);
	SurfLine(bx + w + HudScalePx(2, sc), barY + h / 2, bx + w + HudScalePx(7, sc), barY + h / 2);
}


void ReviveHudResetPos() {
	g_revHudAlign = 4;
	g_revHudOffX = 0;
	g_revHudOffY = 168;
	g_revHudAbs = false;
}

void ReviveHudNudgeScreen(int dx, int dy) {
	HudNudgeAbs(&g_revHudAbs, &g_revHudOffX, &g_revHudOffY, g_revHudAlign, dx, dy);
}

void CapHudNudgeScreen(int dx, int dy) {
	HudNudgeAbs(&g_capHudSettings.absolute, &g_capHudSettings.offsetX, &g_capHudSettings.offsetY, g_capHudSettings.align, dx, dy);
}

void TankTargetHudNudgeScreen(int dx, int dy) {
	HudNudgeAbs(&g_tankTargetHudAbs, &g_tankTargetHudOffX, &g_tankTargetHudOffY,
		g_tankTargetHudAlign, dx, dy);
}

void InteractHudNudgeScreen(int dx, int dy) {
	HudNudgeAbs(&g_optInteractHudAbs, &g_interactHudOffX, &g_interactHudOffY,
		g_optInteractHudAlign, dx, dy);
}

void ReviveHudPaint() {
	const bool preview = HudMenuPage(24);
	if (IdleSwapDeferEntityHud(preview)) return;
	if (!HudWantsDraw(g_optReviveHud, 24)) return;
	if (!g_run.load(std::memory_order_relaxed)) return;
	if (!SkeetoFeaturesOn()) return;
	if (!g_engine || !EngInGame() || EngDrawingLoading()) return;
	if (!MenuEnsureSurf()) return;
	ReviveHudEnsureFonts();
	if (!g_revHudFontId) return;
	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh)) return;

	const int sc = g_revHudScale;

	struct Row { const TeamHudSlot* s; };
	Row rows[kTeamHudMax + 1]{};
	int n = 0;
	auto pushRev = [&](const TeamHudSlot& sl) {
		if (!sl.present || sl.dead || sl.revive < 0.f) return;
		if (n < kTeamHudMax + 1) rows[n++].s = &sl;
	};
	pushRev(g_teamHudLocal);
	for (int i = 0; i < kTeamHudMax; ++i)
		pushRev(g_teamHudSlots[i]);
	const bool fake = (preview || HudLayoutPeer(g_optReviveHud, 24)) && n == 0;
	const int shown = fake ? 1 : n;
	if (shown <= 0) return;

	const int padX = HudScalePx(12, sc);
	const int padY = HudScalePx(8, sc);
	const int h1 = HudScalePx(g_revHudLayoutFont, sc) + 2;
	const int h2 = HudScalePx(HudSmLayoutBase(g_revHudLayoutFont), sc) + 2;
	const int barH = HudScalePx(8, sc);
	const int rowH = h1 + HudScalePx(4, sc) + barH + HudScalePx(4, sc) + h2;
	const int titleH = h2;
	const int innerW = HudScalePx(200, sc);
	const int panelW = padX * 2 + innerW;
	const int panelH = padY * 2 + titleH + HudScalePx(6, sc) + shown * (rowH + HudScalePx(10, sc)) - HudScalePx(10, sc);

	int x = 0, y = 0;
	HudFinalizePos(&g_revHudAbs, &g_revHudOffX, &g_revHudOffY, g_revHudAlign, sw, sh, panelW, panelH, &x, &y);
	const COLORREF accent = RGB(255, 168, 72);
	HudPanelShadow(x, y, panelW, panelH);
	HudGlassBody(x, y, panelW, panelH);
	HudCornerBrackets(x, y, panelW, panelH, 10, accent, preview ? 200 : 120);

	const int tx = x + padX;
	int ty = y + padY;
	if (g_revHudFontSmId)
		SurfTextAt(g_revHudFontSmId, tx, ty, RGB(255, 224, 174), UiText(UiId::Text_8048d5e0, L"倒地救援"));
	ty += titleH + 6;

	for (int r = 0; r < shown; ++r) {
		wchar_t who[40]{};
		wchar_t pct[16]{};
		wchar_t by[48]{};
		float frac = 0.62f;
		if (fake) {
			swprintf_s(who, 40, L"Ellis");
			wcsncpy(pct, L"62%", 15);
			pct[15] = 0;
			swprintf_s(by, 48, UiText(UiId::Text_96b37180, L"救援者  Nick"));
		} else {
			const TeamHudSlot& s = *rows[r].s;
			StatusHudNameId(who, 40, s.name, s.userid, false);
			frac = s.revive;
			if (frac > 1.f) frac = 0.f;
			if (frac < 0.f) frac = 0.f;
			swprintf_s(pct, 16, L"%d%%", (int)(frac * 100.f + 0.5f));
			if (s.reviveByName[0] || s.reviveByUserId > 0) {
				wchar_t bn[32]{};
				StatusHudNameId(bn, 32, s.reviveByName, s.reviveByUserId, false);
				swprintf_s(by, 48, UiText(UiId::Text_99afa0ec, L"救援者  %s"), bn);
			} else {
				wcsncpy(by, UiText(UiId::Text_fda6dd7a, L"正在救援"), 47);
			}
		}
		SurfTextAt(g_revHudFontId, tx, ty, RGB(255, 242, 220), who);
		const int pw = SurfTextWFont(g_revHudFontId, pct);
		const int pctX = x + panelW - padX - pw;
		SurfTextAt(g_revHudFontId, pctX, ty, RGB(255, 202, 112), pct);
		ty += h1 + 4;
		const int barW = innerW;
		int fw = (int)(barW * frac + 0.5f);
		if (fw < 0) fw = 0;
		if (fw > barW) fw = barW;
		SurfColor(255, 255, 255, 28);
		SurfFill(tx, ty, tx + barW, ty + barH);
		SurfColor(255, 168, 64, 220);
		if (fw > 0)
			SurfFill(tx, ty, tx + fw, ty + barH);
		if (fw > 0) {
			SurfColor(255, 244, 210, 50);
			SurfFill(tx, ty, tx + fw, ty + 1);
		}
		SurfColor(255, 214, 140, 80);
		SurfOutline(tx, ty, tx + barW, ty + barH);
		ty += barH + 4;
		if (g_revHudFontSmId && by[0])
			SurfTextAt(g_revHudFontSmId, tx, ty, RGB(210, 198, 180), by);
		ty += h2 + 10;
	}
}

void TankTargetHudClamp() {
	if (g_tankTargetHudAlign < 0 || g_tankTargetHudAlign > 5) g_tankTargetHudAlign = 4;
	g_tankTargetHudScale = HudClampScale(g_tankTargetHudScale);
	HudClampFont(&g_tankTargetHudFont);
	TankTargetHudClampOffsets(g_tankTargetHudAbs, &g_tankTargetHudOffX, &g_tankTargetHudOffY);
}

static void TankTargetHudSample(DWORD now) {
	if (!g_optTankTargetHud || !g_engine || !EngInGame() || EngDrawingLoading()) {
		g_tankTargetHudRowCount = 0;
		memset(g_tankTargetHudRows, 0, sizeof(g_tankTargetHudRows));
		g_tankTargetHudNextSampleAt = 0;
		return;
	}
	if (g_tankTargetHudNextSampleAt && (LONG)(now - g_tankTargetHudNextSampleAt) < 0) return;
	g_tankTargetHudNextSampleAt = now + 250u;
	if (g_offTeam < 0 || g_offZombieClass < 0 || g_offTankLookAtPlayer < 0) {
		g_tankTargetHudRowCount = 0;
		return;
	}

	TankTargetHudRow next[kTankTargetHudMaxRows]{};
	int count = 0;
	// Player entities are bounded to slots 1..32. This scan runs at most 4 Hz
	// and only while this HUD is enabled; menu preview uses a fixed sample row.
	for (int tankEnt = 1; tankEnt <= 32 && count < kTankTargetHudMaxRows; ++tankEnt) {
		void* tank = EntGet(tankEnt);
		int team = 0, zombieClass = 0;
		if (!TankTargetHudReadInt(tank, g_offTeam, &team) || team != 3
			|| !TankTargetHudReadInt(tank, g_offZombieClass, &zombieClass) || zombieClass != 8)
			continue;
		uint8_t lifeState = 0;
		if (!TankTargetHudReadByte(tank, g_offLifeState, &lifeState) || lifeState != 0) continue;
		int rawHandle = 0;
		if (!TankTargetHudReadInt(tank, g_offTankLookAtPlayer, &rawHandle)) continue;
		const int targetEnt = TankTargetHudTargetIndex(rawHandle);
		if (!targetEnt) continue;
		void* target = EntGet(targetEnt);
		int targetTeam = 0;
		if (!TankTargetHudReadInt(target, g_offTeam, &targetTeam) || targetTeam != 2) continue;
		uint8_t targetLifeState = 0;
		if (!TankTargetHudReadByte(target, g_offLifeState, &targetLifeState)
			|| targetLifeState != 0) continue;
		PlayerInfo pi{};
		if (!EngPlayerInfo(targetEnt, &pi) || pi.userid <= 0) continue;

		TankTargetHudRow& row = next[count];
		row.localTarget = targetEnt == EngLocal();
		if (pi.name[0])
			MultiByteToWideChar(CP_UTF8, 0, pi.name, -1, row.targetName,
				(int)(sizeof(row.targetName) / sizeof(row.targetName[0])));
		if (!row.targetName[0])
			wcsncpy_s(row.targetName, UiText(UiId::TankTargetHudFallbackName, L"队友"), _TRUNCATE);
		++count;
	}
	memcpy(g_tankTargetHudRows, next, sizeof(next));
	g_tankTargetHudRowCount = count;
}

void TankTargetHudPaint() {
	// Demo row for own page AND peer layout preview (see HudLayoutSubPage rules).
	const bool preview = HudMenuPage(kMenuPageTankTargetHud)
		|| HudLayoutPeer(g_optTankTargetHud, kMenuPageTankTargetHud);
	if (IdleSwapDeferEntityHud(preview)) return;
	if (!HudWantsDraw(g_optTankTargetHud, kMenuPageTankTargetHud)) return;
	if (!g_run.load(std::memory_order_relaxed) || !SkeetoFeaturesOn()) return;
	if (!preview && (!g_engine || !EngInGame() || EngDrawingLoading())) {
		g_tankTargetHudRowCount = 0;
		return;
	}
	if (!MenuEnsureSurf()) return;
	TankTargetHudClamp();
	const int sc = g_tankTargetHudScale;
	const int fontPx = HudScalePx(g_tankTargetHudFont, sc);
	const unsigned long font = HudAcquireLayoutFont(fontPx, tankTargetHudFontSlot, 800);
	if (!font) return;
	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh)) return;

	TankTargetHudRow previewRow{};
	const TankTargetHudRow* rows = g_tankTargetHudRows;
	int count = 0;
	if (preview) {
		wcsncpy_s(previewRow.targetName, UiText(UiId::TankTargetHudPreviewName, L"Nick"), _TRUNCATE);
		rows = &previewRow;
		count = 1;
	} else {
		TankTargetHudSample(GetTickCount());
		count = g_tankTargetHudRowCount;
	}
	if (count <= 0) return;

	const int padX = HudScalePx(12, sc);
	const int padY = HudScalePx(8, sc);
	const int textW = HudScalePx(270, sc);
	const int titleH = fontPx + HudScalePx(5, sc);
	const int rowH = fontPx + HudScalePx(6, sc);
	const int panelW = padX * 2 + textW;
	const int panelH = padY * 2 + titleH + HudScalePx(4, sc) + count * rowH;
	int x = 0, y = 0;
	HudFinalizePos(&g_tankTargetHudAbs, &g_tankTargetHudOffX, &g_tankTargetHudOffY,
		g_tankTargetHudAlign, sw, sh, panelW, panelH, &x, &y);
	const COLORREF accent = RGB(255, 158, 72);
	HudPanelShadow(x, y, panelW, panelH);
	HudGlassBody(x, y, panelW, panelH);
	HudCornerBrackets(x, y, panelW, panelH, 9, accent, preview ? 200 : 125);
	const int tx = x + padX;
	int ty = y + padY;
	SurfTextAt(font, tx, ty, RGB(255, 207, 151),
		UiText(UiId::TankTargetHudTitle, L"Tank 仇恨目标"));
	ty += titleH + HudScalePx(4, sc);
	for (int i = 0; i < count; ++i) {
		wchar_t name[24]{};
		wcsncpy_s(name, rows[i].targetName, _TRUNCATE);
		wchar_t line[80]{};
		auto formatLine = [&]() {
			swprintf_s(line, _countof(line), UiText(UiId::TankTargetHudRow, L"Tank  >  %s"), name);
		};
		formatLine();
		while (wcslen(name) > 3 && SurfTextWFont(font, line) > textW - HudScalePx(4, sc)) {
			name[wcslen(name) - 1] = 0;
			formatLine();
		}
		SurfTextAt(font, tx, ty, rows[i].localTarget ? RGB(255, 54, 46) : RGB(242, 244, 248), line);
		ty += rowH;
	}
}
// =============================================================================
// SiAggro / WitchRage / BossDmgBoard / Ignite HUDs (all default off).
// Entity reads and sampling run only from Paint, at most 4 Hz, only while the
// module is on. Events stamp atomics or write a bounded ring; Paint resolves.
// =============================================================================

static bool NewHudReadFloat(void* ent, int offset, float* out) {
	if (!out || !EntReadable(ent) || offset < 0 || offset > 0x4000) return false;
	float* field = (float*)((uint8_t*)ent + offset);
	if (!PtrCommitted(field)) return false;
	*out = *field;
	return true;
}

static bool NewHudReadInt(void* ent, int offset, int* out) {
	if (!out || !EntReadable(ent) || offset < 0 || offset > 0x4000) return false;
	int* field = (int*)((uint8_t*)ent + offset);
	if (!PtrCommitted(field)) return false;
	*out = *field;
	return true;
}

static void NewHudClampLayout(bool abs, int* align, int* offX, int* offY, int* font, int* scale) {
	if (*align < 0 || *align > 5) *align = 4;
	*scale = HudClampScale(*scale);
	HudClampFont(font);
	TankTargetHudClampOffsets(abs, offX, offY);
}

static void NewHudPlayerName(int ent, wchar_t* out, int cap) {
	if (!out || cap <= 0) return;
	out[0] = 0;
	PlayerInfo pi{};
	if (ent > 0 && ent <= 64 && EngPlayerInfo(ent, &pi) && pi.name[0])
		MultiByteToWideChar(CP_UTF8, 0, pi.name, -1, out, cap);
	out[cap - 1] = 0;
}

static float NewHudClamp01(float v) {
	if (!(v > 0.f)) return 0.f;
	return v > 1.f ? 1.f : v;
}

// ---- SiAggro: special infected whose m_lookatPlayer is the local player ------
bool g_siAggroHudAbs = false;
int g_siAggroHudAlign = 4;
int g_siAggroHudOffX = 0;
int g_siAggroHudOffY = 112;
int g_siAggroHudFont = 20;
int g_siAggroHudScale = 100;
struct SiAggroHudRow {
	int zombieClass;
	wchar_t label[32];
};
static constexpr int kSiAggroHudMaxRows = 6;
static SiAggroHudRow g_siAggroHudRows[kSiAggroHudMaxRows]{};
static int g_siAggroHudRowCount = 0;
static DWORD g_siAggroHudNextSampleAt = 0;

void SiAggroHudResetPos() {
	g_siAggroHudAlign = 4;
	g_siAggroHudOffX = 0;
	g_siAggroHudOffY = 112;
	g_siAggroHudAbs = false;
}

void SiAggroHudNudgeScreen(int dx, int dy) {
	HudNudgeAbs(&g_siAggroHudAbs, &g_siAggroHudOffX, &g_siAggroHudOffY,
		g_siAggroHudAlign, dx, dy);
}

void SiAggroHudClamp() {
	NewHudClampLayout(g_siAggroHudAbs, &g_siAggroHudAlign, &g_siAggroHudOffX,
		&g_siAggroHudOffY, &g_siAggroHudFont, &g_siAggroHudScale);
}

void SiAggroHudClear() {
	memset(g_siAggroHudRows, 0, sizeof(g_siAggroHudRows));
	g_siAggroHudRowCount = 0;
	g_siAggroHudNextSampleAt = 0;
}

static const wchar_t* SiAggroClassName(int zombieClass) {
	switch (zombieClass) {
	case 1: return UiText(UiId::TabBoardZcSmoker, L"Smoker");
	case 2: return UiText(UiId::TabBoardZcBoomer, L"Boomer");
	case 3: return UiText(UiId::TabBoardZcHunter, L"Hunter");
	case 4: return UiText(UiId::TabBoardZcSpitter, L"Spitter");
	case 5: return UiText(UiId::TabBoardZcJockey, L"Jockey");
	case 6: return UiText(UiId::TabBoardZcCharger, L"Charger");
	}
	return L"SI";
}

static void SiAggroHudSample(DWORD now) {
	if (!g_optSiAggroHud || !g_engine || !EngInGame() || EngDrawingLoading()) {
		SiAggroHudClear();
		return;
	}
	if (g_siAggroHudNextSampleAt && (LONG)(now - g_siAggroHudNextSampleAt) < 0) return;
	g_siAggroHudNextSampleAt = now + 250u;
	g_siAggroHudRowCount = 0;
	if (g_offTeam < 0 || g_offZombieClass < 0 || g_offTankLookAtPlayer < 0
		|| g_offLifeState < 0) return;
	const int local = EngLocal();
	if (local <= 0 || local > 32) return;
	void* me = EntGet(local);
	int myTeam = 0;
	uint8_t myLife = 0;
	if (!TankTargetHudReadInt(me, g_offTeam, &myTeam) || myTeam != 2
		|| !TankTargetHudReadByte(me, g_offLifeState, &myLife) || myLife != 0)
		return;

	SiAggroHudRow next[kSiAggroHudMaxRows]{};
	int count = 0;
	// Player slots 1..32 only, <= 4 Hz, only while this HUD is enabled.
	for (int ent = 1; ent <= 32 && count < kSiAggroHudMaxRows; ++ent) {
		if (ent == local) continue;
		void* si = EntGet(ent);
		int team = 0, zombieClass = 0;
		if (!TankTargetHudReadInt(si, g_offTeam, &team) || team != 3
			|| !TankTargetHudReadInt(si, g_offZombieClass, &zombieClass)
			|| zombieClass < 1 || zombieClass > 6)
			continue;
		uint8_t life = 0;
		if (!TankTargetHudReadByte(si, g_offLifeState, &life) || life != 0) continue;
		int rawHandle = 0;
		if (!TankTargetHudReadInt(si, g_offTankLookAtPlayer, &rawHandle)) continue;
		if (TankTargetHudTargetIndex(rawHandle) != local) continue;
		SiAggroHudRow& row = next[count++];
		row.zombieClass = zombieClass;
		wchar_t name[32]{};
		NewHudPlayerName(ent, name, (int)_countof(name));
		// Bots are named after their class; only show a label that adds information.
		if (name[0] && _wcsicmp(name, SiAggroClassName(zombieClass)) != 0)
			wcsncpy_s(row.label, name, _TRUNCATE);
	}
	memcpy(g_siAggroHudRows, next, sizeof(next));
	g_siAggroHudRowCount = count;
}

void SiAggroHudPaint() {
	const bool preview = HudMenuPage(kMenuPageSiAggroHud)
		|| HudLayoutPeer(g_optSiAggroHud, kMenuPageSiAggroHud);
	if (IdleSwapDeferEntityHud(preview)) return;
	if (!HudWantsDraw(g_optSiAggroHud, kMenuPageSiAggroHud)) return;
	if (!g_run.load(std::memory_order_relaxed) || !SkeetoFeaturesOn()) return;
	if (!preview && (!g_engine || !EngInGame() || EngDrawingLoading())) {
		SiAggroHudClear();
		return;
	}
	if (!MenuEnsureSurf()) return;
	SiAggroHudClamp();
	const int sc = g_siAggroHudScale;
	const int fontPx = HudScalePx(g_siAggroHudFont, sc);
	const unsigned long font = HudAcquireLayoutFont(fontPx, siAggroHudFontSlot, 800);
	if (!font) return;
	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh)) return;

	SiAggroHudRow previewRow{};
	const SiAggroHudRow* rows = g_siAggroHudRows;
	int count = 0;
	if (preview) {
		previewRow.zombieClass = 3;
		wcsncpy_s(previewRow.label, UiText(UiId::SiAggroHudPreviewLabel, L"Nick"), _TRUNCATE);
		rows = &previewRow;
		count = 1;
	} else {
		SiAggroHudSample(GetTickCount());
		count = g_siAggroHudRowCount;
	}
	if (count <= 0) return;

	const int padX = HudScalePx(12, sc);
	const int padY = HudScalePx(8, sc);
	const int textW = HudScalePx(250, sc);
	const int titleH = fontPx + HudScalePx(5, sc);
	const int rowH = fontPx + HudScalePx(6, sc);
	const int panelW = padX * 2 + textW;
	const int panelH = padY * 2 + titleH + HudScalePx(4, sc) + count * rowH;
	int x = 0, y = 0;
	HudFinalizePos(&g_siAggroHudAbs, &g_siAggroHudOffX, &g_siAggroHudOffY,
		g_siAggroHudAlign, sw, sh, panelW, panelH, &x, &y);
	const COLORREF accent = RGB(255, 64, 56);
	HudPanelShadow(x, y, panelW, panelH);
	HudGlassBody(x, y, panelW, panelH);
	HudCornerBrackets(x, y, panelW, panelH, 9, accent, preview ? 200 : 170);
	const int tx = x + padX;
	int ty = y + padY;
	SurfTextAt(font, tx, ty, RGB(255, 150, 140),
		UiText(UiId::SiAggroHudTitle, L"特感仇恨"));
	ty += titleH + HudScalePx(4, sc);
	for (int i = 0; i < count; ++i) {
		wchar_t label[32]{};
		wcsncpy_s(label, rows[i].label, _TRUNCATE);
		wchar_t line[96]{};
		auto formatLine = [&]() {
			if (label[0])
				swprintf_s(line, _countof(line), UiText(UiId::SiAggroHudRowLabel, L"%s  (%s)"),
					SiAggroClassName(rows[i].zombieClass), label);
			else
				wcsncpy_s(line, SiAggroClassName(rows[i].zombieClass), _TRUNCATE);
		};
		formatLine();
		while (label[0] && wcslen(label) > 3 && SurfTextWFont(font, line) > textW - HudScalePx(4, sc)) {
			label[wcslen(label) - 1] = 0;
			formatLine();
		}
		SurfTextAt(font, tx, ty, RGB(255, 96, 86), line);
		ty += rowH;
	}
}

// ---- WitchRage: Witch m_rage (startle) with optional m_wanderRage bar ---------
bool g_witchRageHudAbs = false;
int g_witchRageHudAlign = 4;
int g_witchRageHudOffX = 0;
int g_witchRageHudOffY = 196;
int g_witchRageHudFont = 18;
int g_witchRageHudScale = 100;
bool g_witchRageHudWander = true;
struct WitchRageTrack {
	int ent;          // 0 = free slot
	float rage;
	float wander;
	DWORD lastActiveAt; // 0 = never active; hidden ~2 s after the last activity
};
static constexpr int kWitchRageMaxTrack = 8;
static constexpr int kWitchRageMaxRows = 3;
static constexpr int kWitchRageScanPerTick = 48;
static constexpr DWORD kWitchRageIdleMs = 2000u;
static WitchRageTrack g_witchRageTrack[kWitchRageMaxTrack]{};
static int g_witchRageScanCursor = 33;
static DWORD g_witchRageNextSampleAt = 0;
static std::atomic<int> g_witchRageHint[4]{};
static std::atomic<unsigned> g_witchRageHintSeq{0};

void WitchRageHudResetPos() {
	g_witchRageHudAlign = 4;
	g_witchRageHudOffX = 0;
	g_witchRageHudOffY = 196;
	g_witchRageHudAbs = false;
}

void WitchRageHudNudgeScreen(int dx, int dy) {
	HudNudgeAbs(&g_witchRageHudAbs, &g_witchRageHudOffX, &g_witchRageHudOffY,
		g_witchRageHudAlign, dx, dy);
}

void WitchRageHudClamp() {
	NewHudClampLayout(g_witchRageHudAbs, &g_witchRageHudAlign, &g_witchRageHudOffX,
		&g_witchRageHudOffY, &g_witchRageHudFont, &g_witchRageHudScale);
}

void WitchRageHudClear() {
	memset(g_witchRageTrack, 0, sizeof(g_witchRageTrack));
	g_witchRageScanCursor = 33;
	g_witchRageNextSampleAt = 0;
	for (auto& hint : g_witchRageHint) hint.store(0, std::memory_order_relaxed);
}

// witch_spawn: remember the entity so Paint does not wait for the slow scan.
void WitchRageHudNoteSpawn(int ent) {
	if (!g_optWitchRageHud || ent <= 32 || ent >= 2048) return;
	const unsigned i = g_witchRageHintSeq.fetch_add(1, std::memory_order_relaxed) & 3u;
	g_witchRageHint[i].store(ent, std::memory_order_relaxed);
}

static bool WitchRageIsWitchClass(int ent) {
	const char* cn = EntNetClassName(ent);
	return cn && (!_stricmp(cn, "Witch") || !_stricmp(cn, "C_Witch"));
}

static void WitchRageTrackAdd(int ent, DWORD now) {
	WitchRageTrack* freeSlot = nullptr;
	for (WitchRageTrack& t : g_witchRageTrack) {
		if (t.ent == ent) return;
		if (!t.ent && !freeSlot) freeSlot = &t;
	}
	if (!freeSlot) return;
	float rage = 0.f;
	if (!NewHudReadFloat(EntGet(ent), g_offWitchRage, &rage) || !(rage >= 0.f)) return;
	freeSlot->ent = ent;
	freeSlot->rage = NewHudClamp01(rage);
	freeSlot->wander = 0.f;
	freeSlot->lastActiveAt = rage > 0.01f ? now : 0;
}

static void WitchRageHudSample(DWORD now) {
	if (!g_optWitchRageHud || !g_engine || !g_entlist || !EngInGame() || EngDrawingLoading()) {
		WitchRageHudClear();
		return;
	}
	if (g_witchRageNextSampleAt && (LONG)(now - g_witchRageNextSampleAt) < 0) return;
	g_witchRageNextSampleAt = now + 250u;
	if (g_offWitchRage < 0) return;

	// Tracked Witches: at most 8, cheap class + float reads.
	for (WitchRageTrack& t : g_witchRageTrack) {
		if (!t.ent) continue;
		float rage = 0.f;
		if (!WitchRageIsWitchClass(t.ent)
			|| !NewHudReadFloat(EntGet(t.ent), g_offWitchRage, &rage) || !(rage >= 0.f)) {
			t = {};
			continue;
		}
		rage = NewHudClamp01(rage);
		float wander = 0.f;
		if (g_witchRageHudWander && g_offWitchWanderRage >= 0
			&& !NewHudReadFloat(EntGet(t.ent), g_offWitchWanderRage, &wander))
			wander = 0.f;
		if (rage > 0.01f || fabsf(rage - t.rage) > 0.004f) t.lastActiveAt = now;
		t.rage = rage;
		t.wander = NewHudClamp01(wander);
	}

	for (auto& hint : g_witchRageHint) {
		const int ent = hint.exchange(0, std::memory_order_relaxed);
		if (ent > 32 && ent < 2048 && WitchRageIsWitchClass(ent)) WitchRageTrackAdd(ent, now);
	}

	// Rotating discovery scan, <= 48 entities per tick (4 Hz) over non-player slots.
	int hi = EntHighestIndex();
	if (hi > 2047) hi = 2047;
	if (hi >= 33) {
		int n = hi - 32;
		if (n > kWitchRageScanPerTick) n = kWitchRageScanPerTick;
		int cur = g_witchRageScanCursor;
		if (cur < 33 || cur > hi) cur = 33;
		for (int i = 0; i < n; ++i) {
			if (WitchRageIsWitchClass(cur)) WitchRageTrackAdd(cur, now);
			if (++cur > hi) cur = 33;
		}
		g_witchRageScanCursor = cur;
	}
}

void WitchRageHudPaint() {
	const bool preview = HudMenuPage(kMenuPageWitchRageHud)
		|| HudLayoutPeer(g_optWitchRageHud, kMenuPageWitchRageHud);
	if (IdleSwapDeferEntityHud(preview)) return;
	if (!HudWantsDraw(g_optWitchRageHud, kMenuPageWitchRageHud)) return;
	if (!g_run.load(std::memory_order_relaxed) || !SkeetoFeaturesOn()) return;
	if (!preview && (!g_engine || !EngInGame() || EngDrawingLoading())) {
		WitchRageHudClear();
		return;
	}
	if (!MenuEnsureSurf()) return;
	WitchRageHudClamp();
	const int sc = g_witchRageHudScale;
	const int fontPx = HudScalePx(g_witchRageHudFont, sc);
	const unsigned long font = HudAcquireLayoutFont(fontPx, witchRageHudFontSlot, 800);
	if (!font) return;
	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh)) return;

	WitchRageTrack previewRows[2]{};
	const WitchRageTrack* shown[kWitchRageMaxRows]{};
	int count = 0;
	if (preview) {
		previewRows[0].rage = 0.62f;
		previewRows[0].wander = 0.35f;
		previewRows[1].rage = 0.18f;
		previewRows[1].wander = 0.f;
		shown[count++] = &previewRows[0];
		shown[count++] = &previewRows[1];
	} else {
		const DWORD now = GetTickCount();
		WitchRageHudSample(now);
		// Visible rows only; keep the highest rage first (<= 3 rows).
		for (const WitchRageTrack& t : g_witchRageTrack) {
			if (!t.ent || !t.lastActiveAt || (LONG)(now - t.lastActiveAt) >= (LONG)kWitchRageIdleMs)
				continue;
			int at = count < kWitchRageMaxRows ? count : kWitchRageMaxRows - 1;
			if (count >= kWitchRageMaxRows && shown[at]->rage >= t.rage) continue;
			if (count < kWitchRageMaxRows) ++count;
			shown[at] = &t;
			for (; at > 0 && shown[at - 1]->rage < shown[at]->rage; --at) {
				const WitchRageTrack* tmp = shown[at];
				shown[at] = shown[at - 1];
				shown[at - 1] = tmp;
			}
		}
	}
	if (count <= 0) return;

	const bool wander = g_witchRageHudWander && (preview || g_offWitchWanderRage >= 0);
	const int padX = HudScalePx(12, sc);
	const int padY = HudScalePx(8, sc);
	const int textW = HudScalePx(230, sc);
	const int titleH = fontPx + HudScalePx(5, sc);
	const int rowH = fontPx + HudScalePx(4, sc);
	const int barH = HudScalePx(6, sc) > 3 ? HudScalePx(6, sc) : 3;
	const int thinH = HudScalePx(3, sc) > 2 ? HudScalePx(3, sc) : 2;
	const int gap = HudScalePx(6, sc);
	const int blockH = rowH + barH + (wander ? thinH + HudScalePx(2, sc) : 0) + gap;
	const int panelW = padX * 2 + textW;
	const int panelH = padY * 2 + titleH + HudScalePx(4, sc) + count * blockH;
	int x = 0, y = 0;
	HudFinalizePos(&g_witchRageHudAbs, &g_witchRageHudOffX, &g_witchRageHudOffY,
		g_witchRageHudAlign, sw, sh, panelW, panelH, &x, &y);
	const COLORREF accent = RGB(255, 120, 190);
	HudPanelShadow(x, y, panelW, panelH);
	HudGlassBody(x, y, panelW, panelH);
	HudCornerBrackets(x, y, panelW, panelH, 9, accent, preview ? 200 : 140);
	const int tx = x + padX;
	int ty = y + padY;
	SurfTextAt(font, tx, ty, RGB(255, 170, 214),
		UiText(UiId::WitchRageHudTitle, L"坐妹惊扰度"));
	ty += titleH + HudScalePx(4, sc);
	for (int i = 0; i < count; ++i) {
		const WitchRageTrack& t = *shown[i];
		wchar_t line[48]{};
		swprintf_s(line, _countof(line), UiText(UiId::WitchRageHudRow, L"Witch  %d%%"),
			(int)(t.rage * 100.f + 0.5f));
		SurfTextAt(font, tx, ty, RGB(242, 244, 248), line);
		ty += rowH;
		SurfColor(255, 255, 255, 38);
		SurfFill(tx, ty, tx + textW, ty + barH);
		const int fillW = (int)(textW * t.rage + 0.5f);
		if (fillW > 0) {
			SurfColor(255, 200 - (int)(t.rage * 140.f), 70, 225);
			SurfFill(tx, ty, tx + fillW, ty + barH);
		}
		ty += barH;
		if (wander) {
			ty += HudScalePx(2, sc);
			SurfColor(255, 255, 255, 26);
			SurfFill(tx, ty, tx + textW, ty + thinH);
			const int wanderW = (int)(textW * t.wander + 0.5f);
			if (wanderW > 0) {
				SurfColor(120, 180, 255, 210);
				SurfFill(tx, ty, tx + wanderW, ty + thinH);
			}
			ty += thinH;
		}
		ty += gap;
	}
}

// ---- WitchHp: screen bar from survivors' m_checkpointDamageToWitch ------------
// Client DT_Witch has no networked m_iHealth (verified). Damage totals on each
// survivor are networked; remaining HP = z_witch_health - delta since fight start.
bool g_witchHpHudAbs = false;
int g_witchHpHudAlign = 4;
int g_witchHpHudOffX = 0;
int g_witchHpHudOffY = 248;
int g_witchHpHudFont = 18;
int g_witchHpHudScale = 100;
static constexpr DWORD kWitchHpIdleMs = 2000u;
static constexpr int kWitchHpDefaultMax = 1000;
static DWORD g_witchHpNextSampleAt = 0;
static bool g_witchHpBaseValid = false;
static int g_witchHpBaseSum = 0;
static int g_witchHpLastDmg = 0;
static int g_witchHpRemain = 0;
static int g_witchHpMax = kWitchHpDefaultMax;
static DWORD g_witchHpLastActiveAt = 0;
static std::atomic_bool g_witchHpSpawnPending{false};
static std::atomic_bool g_witchHpKillPending{false};

void WitchHpHudResetPos() {
	g_witchHpHudAlign = 4;
	g_witchHpHudOffX = 0;
	g_witchHpHudOffY = 248;
	g_witchHpHudAbs = false;
}

void WitchHpHudNudgeScreen(int dx, int dy) {
	HudNudgeAbs(&g_witchHpHudAbs, &g_witchHpHudOffX, &g_witchHpHudOffY,
		g_witchHpHudAlign, dx, dy);
}

void WitchHpHudClamp() {
	NewHudClampLayout(g_witchHpHudAbs, &g_witchHpHudAlign, &g_witchHpHudOffX,
		&g_witchHpHudOffY, &g_witchHpHudFont, &g_witchHpHudScale);
}

void WitchHpHudClear() {
	g_witchHpNextSampleAt = 0;
	g_witchHpBaseValid = false;
	g_witchHpBaseSum = 0;
	g_witchHpLastDmg = 0;
	g_witchHpRemain = 0;
	g_witchHpMax = kWitchHpDefaultMax;
	g_witchHpLastActiveAt = 0;
	g_witchHpSpawnPending.store(false, std::memory_order_relaxed);
	g_witchHpKillPending.store(false, std::memory_order_relaxed);
}

void WitchHpHudNoteSpawn(int ent) {
	if (!g_optWitchHpHud) return;
	(void)ent;
	g_witchHpSpawnPending.store(true, std::memory_order_relaxed);
}

void WitchHpHudNoteKilled() {
	if (!g_optWitchHpHud) return;
	g_witchHpKillPending.store(true, std::memory_order_relaxed);
}

static int WitchHpMaxHp() {
	return CvarGetIntRange("z_witch_health", 1, 100000, kWitchHpDefaultMax);
}

static int WitchHpSumCheckpointDmg() {
	if (g_offCheckpointDamageToWitch < 0 || g_offTeam < 0) return -1;
	int sum = 0;
	for (int ent = 1; ent <= 32; ++ent) {
		void* e = EntGet(ent);
		int team = 0;
		if (!TankTargetHudReadInt(e, g_offTeam, &team) || team != 2) continue;
		int dmg = 0;
		if (!TankTargetHudReadInt(e, g_offCheckpointDamageToWitch, &dmg)) continue;
		if (dmg < 0 || dmg > 1000000) continue;
		sum += dmg;
	}
	return sum;
}

static void WitchHpCaptureBaseline() {
	const int sum = WitchHpSumCheckpointDmg();
	if (sum < 0) return;
	g_witchHpBaseSum = sum;
	g_witchHpLastDmg = 0;
	g_witchHpRemain = WitchHpMaxHp();
	g_witchHpMax = g_witchHpRemain;
	g_witchHpBaseValid = true;
	g_witchHpLastActiveAt = 0;
}

static void WitchHpHudSample(DWORD now) {
	if (!g_optWitchHpHud || !g_engine || !g_entlist || !EngInGame() || EngDrawingLoading()) {
		WitchHpHudClear();
		return;
	}
	if (g_witchHpNextSampleAt && (LONG)(now - g_witchHpNextSampleAt) < 0) return;
	g_witchHpNextSampleAt = now + 250u;

	if (g_witchHpSpawnPending.exchange(false, std::memory_order_relaxed))
		WitchHpCaptureBaseline();
	if (g_witchHpKillPending.exchange(false, std::memory_order_relaxed)) {
		g_witchHpRemain = 0;
		g_witchHpLastDmg = g_witchHpMax;
		g_witchHpLastActiveAt = now;
		g_witchHpBaseValid = false; // next fight re-baselines on spawn or first sample
		return;
	}
	if (ListenIsHost() && g_ckptWitchCachedId > 0) {
		int health = 0, maximum = 0;
		if (ListenReadWitchHealth(g_ckptWitchCachedId, &health, &maximum)) {
			const bool changed = health < maximum && (health != g_witchHpRemain || maximum != g_witchHpMax);
			g_witchHpRemain = health;
			g_witchHpMax = maximum;
			if (changed) g_witchHpLastActiveAt = now;
			return;
		}
	}
	if (g_offCheckpointDamageToWitch < 0) return;
	if (!g_witchHpBaseValid) WitchHpCaptureBaseline();
	if (!g_witchHpBaseValid) return;

	const int sum = WitchHpSumCheckpointDmg();
	if (sum < 0) return;
	if (sum < g_witchHpBaseSum) {
		WitchHpCaptureBaseline();
		return;
	}
	const int dmg = sum - g_witchHpBaseSum;
	g_witchHpMax = WitchHpMaxHp();
	int remain = g_witchHpMax - dmg;
	if (remain < 0) remain = 0;
	if (dmg != g_witchHpLastDmg) {
		g_witchHpLastDmg = dmg;
		g_witchHpRemain = remain;
		if (dmg > 0) g_witchHpLastActiveAt = now;
	} else {
		g_witchHpRemain = remain;
	}
}

void WitchHpHudPaint() {
	const bool preview = HudMenuPage(kMenuPageWitchHpHud)
		|| HudLayoutPeer(g_optWitchHpHud, kMenuPageWitchHpHud);
	if (IdleSwapDeferEntityHud(preview)) return;
	if (!HudWantsDraw(g_optWitchHpHud, kMenuPageWitchHpHud)) return;
	if (!g_run.load(std::memory_order_relaxed) || !SkeetoFeaturesOn()) return;
	if (!preview && (!g_engine || !EngInGame() || EngDrawingLoading())) {
		WitchHpHudClear();
		return;
	}
	if (!MenuEnsureSurf()) return;
	WitchHpHudClamp();
	const int sc = g_witchHpHudScale;
	const int fontPx = HudScalePx(g_witchHpHudFont, sc);
	const unsigned long font = HudAcquireLayoutFont(fontPx, witchHpHudFontSlot, 800);
	if (!font) return;
	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh)) return;

	int nowHp = 0, maxHp = kWitchHpDefaultMax;
	bool show = false;
	if (preview) {
		nowHp = 720;
		maxHp = 1000;
		show = true;
	} else {
		const DWORD now = GetTickCount();
		WitchHpHudSample(now);
		if (g_witchHpLastActiveAt && (LONG)(now - g_witchHpLastActiveAt) < (LONG)kWitchHpIdleMs) {
			nowHp = g_witchHpRemain;
			maxHp = g_witchHpMax > 0 ? g_witchHpMax : kWitchHpDefaultMax;
			show = true;
		}
	}
	if (!show) return;
	if (nowHp < 0) nowHp = 0;
	if (nowHp > maxHp) nowHp = maxHp;
	const float ratio = (float)nowHp / (float)(maxHp > 0 ? maxHp : 1);

	const int padX = HudScalePx(12, sc);
	const int padY = HudScalePx(8, sc);
	const int textW = HudScalePx(230, sc);
	const int titleH = fontPx + HudScalePx(5, sc);
	const int rowH = fontPx + HudScalePx(4, sc);
	const int barH = HudScalePx(7, sc) > 4 ? HudScalePx(7, sc) : 4;
	const int gap = HudScalePx(6, sc);
	const int panelW = padX * 2 + textW;
	const int panelH = padY * 2 + titleH + HudScalePx(4, sc) + rowH + barH + gap;
	int x = 0, y = 0;
	HudFinalizePos(&g_witchHpHudAbs, &g_witchHpHudOffX, &g_witchHpHudOffY,
		g_witchHpHudAlign, sw, sh, panelW, panelH, &x, &y);
	const COLORREF accent = RGB(70, 210, 90);
	HudPanelShadow(x, y, panelW, panelH);
	HudGlassBody(x, y, panelW, panelH);
	HudCornerBrackets(x, y, panelW, panelH, 9, accent, preview ? 200 : 140);
	const int tx = x + padX;
	int ty = y + padY;
	SurfTextAt(font, tx, ty, RGB(180, 240, 190),
		UiText(UiId::WitchHpHudTitle, L"Witch 血量"));
	ty += titleH + HudScalePx(4, sc);
	wchar_t line[48]{};
	swprintf_s(line, _countof(line), L"Witch  %d/%d", nowHp, maxHp);
	SurfTextAt(font, tx, ty, RGB(255, 245, 220), line);
	ty += rowH;
	int fr = 70, fg = 210, fb = 90;
	if (ratio <= 0.25f) { fr = 230; fg = 55; fb = 55; }
	else if (ratio <= 0.5f) { fr = 240; fg = 190; fb = 50; }
	SurfColor(0, 0, 0, 160);
	SurfFill(tx - 2, ty - 2, tx + textW + 2, ty + barH + 2);
	SurfColor(35, 35, 35, 220);
	SurfFill(tx, ty, tx + textW, ty + barH);
	const int fillW = (int)(textW * ratio + 0.5f);
	if (fillW > 0) {
		SurfColor(fr, fg, fb, 235);
		SurfFill(tx, ty, tx + fillW, ty + barH);
	}
	SurfColor(255, 255, 255, 40);
	SurfFill(tx, ty, tx + textW, ty + 1);
}

// ---- BossDmgBoard: survivors' damage to the Tank/Witch that just died ---------
bool g_bossDmgBoardHudAbs = false;
int g_bossDmgBoardHudAlign = 1;
int g_bossDmgBoardHudOffX = 20;
int g_bossDmgBoardHudOffY = 180;
int g_bossDmgBoardHudFont = 18;
int g_bossDmgBoardHudScale = 100;
struct BossDmgSlot {
	int userid;
	int tank;
	int witch;
};
struct BossDmgRow {
	wchar_t name[32];
	int ent;
	int damage;
	bool local;
};
static constexpr int kBossDmgBoardMaxRows = 8;
static constexpr DWORD kBossDmgBoardShowMs = 10000u;
static constexpr DWORD kBossDmgBoardSettleMs = 300u; // let the last hit's netvar land
static BossDmgSlot g_bossDmgPrev[33]{};
static bool g_bossDmgBaseValid = false;
static DWORD g_bossDmgBaseRetryAt = 0;
static DWORD g_bossDmgBaseNotBefore = 0;
static BossDmgRow g_bossDmgRows[kBossDmgBoardMaxRows]{};
static int g_bossDmgRowCount = 0;
static bool g_bossDmgRowsTank = true;
static DWORD g_bossDmgRowsUntil = 0;
static std::atomic<DWORD> g_bossDmgTankKillAt{0};
static std::atomic<DWORD> g_bossDmgWitchKillAt{0};
static std::atomic<DWORD> g_bossDmgRoundStartAt{0};
static std::atomic<int> g_listenBossKilled[2]{};
struct ListenBossDmg {
	int boss;
	bool tank;
	unsigned epoch;
	bool complete;
	struct Contribution { int userId; int damage; } rows[32];
};
static ListenBossDmg g_listenBossDmg[8]{}; // Paint only

static ListenBossDmg* FindListenBoss(bool tank, int boss) {
	if (boss <= 0) return nullptr;
	const unsigned epoch = g_feedbackQueueEpoch.load(std::memory_order_relaxed);
	for (auto& record : g_listenBossDmg) {
		if (record.epoch == epoch && record.boss == boss && record.tank == tank) return &record;
	}
	return nullptr;
}

void BossDmgBoardListenInvalidate() {
	for (auto& record : g_listenBossDmg) record = {};
}

void BossDmgBoardListenSpawn(bool tank, int boss) {
	if (!BossDmgBoardListenWanted()) return;
	if (auto* record = FindListenBoss(tank, boss)) {
		*record = {boss, tank, record->epoch, true, {}};
		return;
	}
	const unsigned epoch = g_feedbackQueueEpoch.load(std::memory_order_relaxed);
	for (auto& record : g_listenBossDmg) {
		if (!record.boss || record.epoch != epoch) {
			record = {boss, tank, epoch, true, {}};
			return;
		}
	}
}

void BossDmgBoardListenDamage(bool tank, int boss, int attacker, int attackerUserId, int damage) {
	auto* record = FindListenBoss(tank, boss);
	if (!record || !record->complete) return;
	int team = 0;
	if (attacker <= 0 || !EntRead(EntGet(attacker), g_offTeam, &team)) {
		record->complete = false;
		return;
	}
	if (team != 2) return;
	for (auto& row : record->rows) {
		if (!row.userId || row.userId == attackerUserId) {
			row.userId = attackerUserId;
			row.damage += (std::min)(damage, INT_MAX - row.damage);
			return;
		}
	}
	record->complete = false;
}

void BossDmgBoardResetPos() {
	g_bossDmgBoardHudAlign = 1;
	g_bossDmgBoardHudOffX = 20;
	g_bossDmgBoardHudOffY = 180;
	g_bossDmgBoardHudAbs = false;
}

void BossDmgBoardNudgeScreen(int dx, int dy) {
	HudNudgeAbs(&g_bossDmgBoardHudAbs, &g_bossDmgBoardHudOffX, &g_bossDmgBoardHudOffY,
		g_bossDmgBoardHudAlign, dx, dy);
}

void BossDmgBoardClamp() {
	NewHudClampLayout(g_bossDmgBoardHudAbs, &g_bossDmgBoardHudAlign, &g_bossDmgBoardHudOffX,
		&g_bossDmgBoardHudOffY, &g_bossDmgBoardHudFont, &g_bossDmgBoardHudScale);
}

void BossDmgBoardClear() {
	memset(g_bossDmgPrev, 0, sizeof(g_bossDmgPrev));
	memset(g_bossDmgRows, 0, sizeof(g_bossDmgRows));
	g_bossDmgBaseValid = false;
	g_bossDmgBaseRetryAt = 0;
	g_bossDmgBaseNotBefore = 0;
	g_bossDmgRowCount = 0;
	g_bossDmgRowsUntil = 0;
	g_bossDmgTankKillAt.store(0, std::memory_order_relaxed);
	g_bossDmgWitchKillAt.store(0, std::memory_order_relaxed);
	g_bossDmgRoundStartAt.store(0, std::memory_order_relaxed);
	for (auto& token : g_listenBossKilled) token.store(0, std::memory_order_relaxed);
	BossDmgBoardListenInvalidate();
}

static DWORD BossDmgStamp() {
	const DWORD now = GetTickCount();
	return now ? now : 1u;
}

static bool BossDmgTrackingWanted() {
	return g_optBossDmgBoardHud || g_optWorldTankKill || g_optWorldWitchKill;
}

bool BossDmgBoardListenWanted() { return BossDmgTrackingWanted(); }

void BossDmgBoardOnTankKilled(int userId) {
	if (g_optBossDmgBoardHud || g_optWorldTankKill) {
		if (userId > 0 && ListenIsHost()) g_listenBossKilled[0].store(userId, std::memory_order_relaxed);
		g_bossDmgTankKillAt.store(BossDmgStamp(), std::memory_order_relaxed);
	}
}

void BossDmgBoardOnWitchKilled(int entity) {
	if (g_optBossDmgBoardHud || g_optWorldWitchKill) {
		if (entity > 0 && ListenIsHost()) g_listenBossKilled[1].store(entity, std::memory_order_relaxed);
		g_bossDmgWitchKillAt.store(BossDmgStamp(), std::memory_order_relaxed);
	}
}

void BossDmgBoardOnRoundStart() {
	if (BossDmgTrackingWanted())
		g_bossDmgRoundStartAt.store(BossDmgStamp(), std::memory_order_relaxed);
}

// Reads one survivor's checkpoint totals. Returns false when the slot is not a
// readable survivor with a valid userid.
static bool BossDmgReadSurvivor(int ent, int* userid, int* tankDmg, int* witchDmg) {
	void* e = EntGet(ent);
	int team = 0;
	if (!TankTargetHudReadInt(e, g_offTeam, &team) || team != 2) return false;
	PlayerInfo pi{};
	if (!EngPlayerInfo(ent, &pi) || pi.userid <= 0) return false;
	int tank = 0, witch = 0;
	if (g_offCheckpointDamageToTank >= 0 && !TankTargetHudReadInt(e, g_offCheckpointDamageToTank, &tank))
		return false;
	if (g_offCheckpointDamageToWitch >= 0 && !TankTargetHudReadInt(e, g_offCheckpointDamageToWitch, &witch))
		return false;
	if (tank < 0 || tank > 1000000) tank = 0;
	if (witch < 0 || witch > 1000000) witch = 0;
	*userid = pi.userid;
	*tankDmg = tank;
	*witchDmg = witch;
	return true;
}

static void BossDmgCaptureBaseline() {
	BossDmgSlot next[33]{};
	for (int ent = 1; ent <= 32; ++ent) {
		int uid = 0, tank = 0, witch = 0;
		if (!BossDmgReadSurvivor(ent, &uid, &tank, &witch)) continue;
		next[ent] = { uid, tank, witch };
	}
	memcpy(g_bossDmgPrev, next, sizeof(next));
	g_bossDmgBaseValid = true;
}

// Deltas since the last baseline for the boss that just died, then prev = current.
// Returns the highest-damage survivor ent (0 if none); optionally fills the board HUD.
static int BossDmgBuildBoard(bool tank, DWORD now, bool fillBoard, ListenBossDmg* server) {
	BossDmgRow all[32]{};
	int total = 0;
	const int local = EngLocal();
	for (int ent = 1; ent <= 32; ++ent) {
		int uid = 0, tankDmg = 0, witchDmg = 0;
		if (!BossDmgReadSurvivor(ent, &uid, &tankDmg, &witchDmg)) continue;
		BossDmgSlot& prev = g_bossDmgPrev[ent];
		const bool known = g_bossDmgBaseValid && prev.userid == uid;
		const int cur = tank ? tankDmg : witchDmg;
		const int before = known ? (tank ? prev.tank : prev.witch) : 0;
		const int delta = cur - before;
		if (!known) { // new or replaced slot: track the other boss type from now on
			prev.userid = uid;
			if (tank) prev.witch = witchDmg; else prev.tank = tankDmg;
		}
		if (tank) prev.tank = cur; else prev.witch = cur;
		int damage = delta;
		if (server && server->complete) {
			damage = 0;
			for (const auto& item : server->rows) {
				if (item.userId == uid) { damage = item.damage; break; }
			}
		}
		if (damage <= 0) continue;
		BossDmgRow& row = all[total++];
		row.ent = ent;
		NewHudPlayerName(ent, row.name, (int)_countof(row.name));
		if (!row.name[0])
			wcsncpy_s(row.name, UiText(UiId::TankTargetHudFallbackName, L"队友"), _TRUNCATE);
		row.damage = damage;
		row.local = ent == local;
	}
	g_bossDmgBaseValid = true;
	// Top 8 by damage (insertion sort over <= 32 rows).
	for (int i = 1; i < total; ++i) {
		BossDmgRow key = all[i];
		int j = i - 1;
		for (; j >= 0 && all[j].damage < key.damage; --j) all[j + 1] = all[j];
		all[j + 1] = key;
	}
	// World trophy only on the true damage leader. Local #1 → no trophy (do not
	// promote #2). Killer fallback is suppressed by returning -1 in that case.
	int topEnt = 0;
	if (total > 0) {
		if (all[0].local || all[0].ent == local)
			topEnt = -1;
		else if (WorldNoticeSurvivorEnt(all[0].ent))
			topEnt = all[0].ent;
	}
	if (fillBoard) {
		int boardN = total;
		if (boardN > kBossDmgBoardMaxRows) boardN = kBossDmgBoardMaxRows;
		if (boardN > 0) {
			memset(g_bossDmgRows, 0, sizeof(g_bossDmgRows));
			memcpy(g_bossDmgRows, all, sizeof(BossDmgRow) * boardN);
			g_bossDmgRowCount = boardN;
			g_bossDmgRowsTank = tank;
			g_bossDmgRowsUntil = now + kBossDmgBoardShowMs;
		}
	}
	return topEnt;
}

void BossDmgBoardPump(DWORD now) {
	if (!BossDmgTrackingWanted() || !g_engine || !EngInGame() || EngDrawingLoading()) {
		if (g_bossDmgBaseValid || g_bossDmgRowCount) BossDmgBoardClear();
		return;
	}
	if (g_offTeam < 0 || (!ListenIsHost() && g_offCheckpointDamageToTank < 0 && g_offCheckpointDamageToWitch < 0)) return;
	if (g_bossDmgRoundStartAt.exchange(0, std::memory_order_relaxed)) {
		// round_start: totals restart; wait briefly for the new round's entities.
		g_bossDmgBaseValid = false;
		g_bossDmgRowCount = 0;
		g_bossDmgRowsUntil = 0;
		g_bossDmgTankKillAt.store(0, std::memory_order_relaxed);
		g_bossDmgWitchKillAt.store(0, std::memory_order_relaxed);
		WorldNoticeBossDmgClearTrophyState();
		g_bossDmgBaseNotBefore = now + 1500u;
	}
	if (!g_bossDmgBaseValid) {
		if (g_bossDmgBaseNotBefore && (LONG)(now - g_bossDmgBaseNotBefore) < 0) return;
		if (g_bossDmgBaseRetryAt && (LONG)(now - g_bossDmgBaseRetryAt) < 0) return;
		g_bossDmgBaseRetryAt = now + 250u;
		if (EngLocal() > 0 && EntReadable(EntGet(EngLocal())))
			BossDmgCaptureBaseline();
		return;
	}
	for (int pass = 0; pass < 2; ++pass) {
		const bool tank = pass == 0;
		std::atomic<DWORD>& stamp = tank ? g_bossDmgTankKillAt : g_bossDmgWitchKillAt;
		const DWORD at = stamp.load(std::memory_order_relaxed);
		if (!at) continue;
		const LONG age = (LONG)(now - at);
		if (age < (LONG)kBossDmgBoardSettleMs) continue;
		stamp.store(0, std::memory_order_relaxed);
		if (age > 5000) continue; // Paint was hidden for a while; skip stale kills
		const bool wantBoard = g_optBossDmgBoardHud;
		const bool wantTrophy = tank ? g_optWorldTankKill : g_optWorldWitchKill;
		if (!wantBoard && !wantTrophy) continue;
		const int token = g_listenBossKilled[pass].exchange(0, std::memory_order_relaxed);
		auto* exact = ListenIsHost() ? FindListenBoss(tank, token) : nullptr;
		const bool haveDamage = exact && exact->complete && exact->rows[0].userId;
		const int topEnt = BossDmgBuildBoard(tank, now, wantBoard, haveDamage ? exact : nullptr);
		if (exact) *exact = {};
		if (wantTrophy) {
			if (topEnt >= 0)
				WorldNoticeBossDmgApplyTrophy(tank, topEnt);
			else
				WorldNoticeBossDmgClearTrophyState();
		}
	}
}

void BossDmgBoardPaint() {
	const bool preview = HudMenuPage(kMenuPageBossDmgBoardHud)
		|| HudLayoutPeer(g_optBossDmgBoardHud, kMenuPageBossDmgBoardHud);
	if (IdleSwapDeferEntityHud(preview)) return;
	if (!HudWantsDraw(g_optBossDmgBoardHud, kMenuPageBossDmgBoardHud)) return;
	if (!g_run.load(std::memory_order_relaxed) || !SkeetoFeaturesOn()) return;
	if (!preview && (!g_engine || !EngInGame() || EngDrawingLoading())) {
		BossDmgBoardClear();
		return;
	}
	if (!MenuEnsureSurf()) return;
	BossDmgBoardClamp();
	const DWORD now = GetTickCount();
	BossDmgRow previewRows[4]{};
	const BossDmgRow* rows = g_bossDmgRows;
	int count = 0;
	bool tank = true;
	if (preview) {
		static const int kDemoDmg[4] = { 1520, 980, 640, 210 };
		static const wchar_t* const kDemoName[4] = { L"Coach", L"Nick", L"Ellis", L"Rochelle" };
		for (int i = 0; i < 4; ++i) {
			wcsncpy_s(previewRows[i].name, kDemoName[i], _TRUNCATE);
			previewRows[i].damage = kDemoDmg[i];
			previewRows[i].local = i == 1;
		}
		rows = previewRows;
		count = 4;
	} else {
		BossDmgBoardPump(now);
		if (g_bossDmgRowCount > 0 && (LONG)(now - g_bossDmgRowsUntil) >= 0) {
			memset(g_bossDmgRows, 0, sizeof(g_bossDmgRows));
			g_bossDmgRowCount = 0;
		}
		count = g_bossDmgRowCount;
		tank = g_bossDmgRowsTank;
	}
	if (count <= 0) return;

	const int sc = g_bossDmgBoardHudScale;
	const int fontPx = HudScalePx(g_bossDmgBoardHudFont, sc);
	const unsigned long font = HudAcquireLayoutFont(fontPx, bossDmgBoardFontSlot, 750);
	if (!font) return;
	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh)) return;

	const int padX = HudScalePx(12, sc), padY = HudScalePx(8, sc);
	const int textW = HudScalePx(280, sc);
	const int titleH = fontPx + HudScalePx(5, sc);
	const int rowH = fontPx + HudScalePx(8, sc);
	const int barH = HudScalePx(2, sc) > 1 ? HudScalePx(2, sc) : 1;
	const int panelW = padX * 2 + textW;
	const int panelH = padY * 2 + titleH + HudScalePx(4, sc) + count * rowH;
	int x = 0, y = 0;
	HudFinalizePos(&g_bossDmgBoardHudAbs, &g_bossDmgBoardHudOffX, &g_bossDmgBoardHudOffY,
		g_bossDmgBoardHudAlign, sw, sh, panelW, panelH, &x, &y);
	const COLORREF accent = tank ? RGB(255, 158, 72) : RGB(255, 120, 190);
	HudPanelShadow(x, y, panelW, panelH);
	HudGlassBody(x, y, panelW, panelH);
	HudCornerBrackets(x, y, panelW, panelH, 9, accent, preview ? 200 : 150);
	const int tx = x + padX;
	int ty = y + padY;
	SurfTextAt(font, tx, ty, tank ? RGB(255, 207, 151) : RGB(255, 170, 214),
		tank ? UiText(UiId::BossDmgBoardTitleTank, L"Tank 伤害榜")
			: UiText(UiId::BossDmgBoardTitleWitch, L"Witch 伤害榜"));
	ty += titleH + HudScalePx(4, sc);
	const int topDmg = rows[0].damage > 0 ? rows[0].damage : 1;
	for (int i = 0; i < count; ++i) {
		wchar_t dmg[16]{};
		swprintf_s(dmg, _countof(dmg), L"%d", rows[i].damage);
		const int dmgW = SurfTextWFont(font, dmg);
		wchar_t name[40]{};
		auto formatName = [&](const wchar_t* src) {
			swprintf_s(name, _countof(name), L"%d. %s", i + 1, src);
		};
		wchar_t shortName[32]{};
		wcsncpy_s(shortName, rows[i].name, _TRUNCATE);
		formatName(shortName);
		const int maxNameW = textW - dmgW - HudScalePx(10, sc);
		while (wcslen(shortName) > 2 && SurfTextWFont(font, name) > maxNameW) {
			shortName[wcslen(shortName) - 1] = 0;
			formatName(shortName);
		}
		const COLORREF col = rows[i].local ? RGB(255, 214, 96) : RGB(242, 244, 248);
		SurfTextAt(font, tx, ty, col, name);
		SurfTextAt(font, tx + textW - dmgW, ty, col, dmg);
		const int barY = ty + fontPx + HudScalePx(3, sc);
		const int barW = (int)((long long)textW * rows[i].damage / topDmg);
		if (barW > 0) {
			SurfColor(GetRValue(accent), GetGValue(accent), GetBValue(accent), rows[i].local ? 200 : 140);
			SurfFill(tx, barY, tx + barW, barY + barH);
		}
		ty += rowH;
	}
}

// ---- IgniteHud: zombie_ignited on a Witch or Tank -----------------------------
bool g_igniteHudAbs = false;
int g_igniteHudAlign = 4;
int g_igniteHudOffX = 0;
int g_igniteHudOffY = 300;
int g_igniteHudFont = 18;
int g_igniteHudScale = 100;
struct IgniteEvt {
	int userid;
	int entityid;
	int kind; // 0 unresolved, 1 Witch, 2 Tank
};
struct IgniteHudRow {
	int entityid;
	int kind;
	bool local;
	DWORD until;
	wchar_t igniter[32];
};
static constexpr int kIgniteHudQueue = 16; // power of two
static constexpr int kIgniteHudMaxRows = 3;
static constexpr DWORD kIgniteHudShowMs = 3000u;
static IgniteEvt g_igniteQ[kIgniteHudQueue]{};
static std::atomic<unsigned> g_igniteHead{0};
static std::atomic<unsigned> g_igniteTail{0};
static IgniteHudRow g_igniteRows[kIgniteHudMaxRows]{};

void IgniteHudResetPos() {
	g_igniteHudAlign = 4;
	g_igniteHudOffX = 0;
	g_igniteHudOffY = 300;
	g_igniteHudAbs = false;
}

void IgniteHudNudgeScreen(int dx, int dy) {
	HudNudgeAbs(&g_igniteHudAbs, &g_igniteHudOffX, &g_igniteHudOffY,
		g_igniteHudAlign, dx, dy);
}

void IgniteHudClamp() {
	NewHudClampLayout(g_igniteHudAbs, &g_igniteHudAlign, &g_igniteHudOffX,
		&g_igniteHudOffY, &g_igniteHudFont, &g_igniteHudScale);
}

void IgniteHudClear() {
	memset(g_igniteRows, 0, sizeof(g_igniteRows));
	g_igniteTail.store(g_igniteHead.load(std::memory_order_acquire), std::memory_order_relaxed);
}

static int IgniteVictimKind(const char* victimName) {
	if (!victimName || !victimName[0]) return 0;
	if (!_stricmp(victimName, "Witch")) return 1;
	if (!_stricmp(victimName, "Tank")) return 2;
	return -1; // some other infected: ignore
}

void IgniteHudOnEvent(void* ev) {
	if (!g_optIgniteHud || !ev) return;
	const int kind = IgniteVictimKind(EvStr(ev, "victimname", ""));
	if (kind < 0) return;
	IgniteEvt rec{};
	rec.userid = EvInt(ev, "userid", 0);
	rec.entityid = EvInt(ev, "entityid", 0);
	rec.kind = kind;
	if (kind == 0 && (rec.entityid <= 0 || rec.entityid >= 2048)) return;
	const unsigned head = g_igniteHead.load(std::memory_order_relaxed);
	const unsigned tail = g_igniteTail.load(std::memory_order_acquire);
	// Unresolved records are low priority; never let them crowd out named ones.
	if (head - tail >= (unsigned)(kind == 0 ? kIgniteHudQueue / 2 : kIgniteHudQueue)) return;
	g_igniteQ[head & (kIgniteHudQueue - 1)] = rec;
	g_igniteHead.store(head + 1, std::memory_order_release);
}

// Paint thread: resolves unresolved victims and igniter names, then updates rows.
static void IgniteHudDrain(DWORD now) {
	unsigned tail = g_igniteTail.load(std::memory_order_relaxed);
	const unsigned head = g_igniteHead.load(std::memory_order_acquire);
	int budget = kIgniteHudQueue;
	while (tail != head && budget-- > 0) {
		const IgniteEvt rec = g_igniteQ[tail & (kIgniteHudQueue - 1)];
		++tail;
		int kind = rec.kind;
		if (kind == 0) {
			const char* cn = EntNetClassName(rec.entityid);
			if (cn && (!_stricmp(cn, "Witch") || !_stricmp(cn, "C_Witch"))) kind = 1;
			else if (rec.entityid <= 32 && g_offTeam >= 0 && g_offZombieClass >= 0) {
				void* e = EntGet(rec.entityid);
				int team = 0, zombieClass = 0;
				if (TankTargetHudReadInt(e, g_offTeam, &team) && team == 3
					&& TankTargetHudReadInt(e, g_offZombieClass, &zombieClass) && zombieClass == 8)
					kind = 2;
			}
			if (kind == 0) continue;
		}
		int slot = -1;
		for (int i = 0; i < kIgniteHudMaxRows; ++i) {
			const IgniteHudRow& r = g_igniteRows[i];
			if (r.until && (LONG)(r.until - now) > 0 && r.entityid == rec.entityid && r.kind == kind) {
				slot = i;
				break;
			}
			if (slot < 0 && (!r.until || (LONG)(r.until - now) <= 0)) slot = i;
		}
		if (slot < 0) {
			slot = 0;
			for (int i = 1; i < kIgniteHudMaxRows; ++i)
				if ((LONG)(g_igniteRows[i].until - g_igniteRows[slot].until) < 0) slot = i;
		}
		IgniteHudRow& row = g_igniteRows[slot];
		row = {};
		row.entityid = rec.entityid;
		row.kind = kind;
		row.until = now + kIgniteHudShowMs;
		const int igniterEnt = rec.userid > 0 ? EngPlayerForUserID(rec.userid) : 0;
		NewHudPlayerName(igniterEnt, row.igniter, (int)_countof(row.igniter));
		row.local = igniterEnt > 0 && igniterEnt == EngLocal();
		if (!row.igniter[0])
			wcsncpy_s(row.igniter, UiText(UiId::IgniteHudUnknownSource, L"火焰"), _TRUNCATE);
	}
	g_igniteTail.store(tail, std::memory_order_relaxed);
}

void IgniteHudPaint() {
	const bool preview = HudMenuPage(kMenuPageIgniteHud)
		|| HudLayoutPeer(g_optIgniteHud, kMenuPageIgniteHud);
	if (!HudWantsDraw(g_optIgniteHud, kMenuPageIgniteHud)) return;
	if (!g_run.load(std::memory_order_relaxed) || !SkeetoFeaturesOn()) return;
	if (!preview && (!g_engine || !EngInGame() || EngDrawingLoading())) {
		IgniteHudClear();
		return;
	}
	if (!MenuEnsureSurf()) return;
	IgniteHudClamp();
	const DWORD now = GetTickCount();
	IgniteHudRow previewRow{};
	const IgniteHudRow* rows = g_igniteRows;
	int count = 0;
	if (preview) {
		previewRow.kind = 1;
		previewRow.until = now + 1u;
		wcsncpy_s(previewRow.igniter, UiText(UiId::IgniteHudPreviewName, L"Nick"), _TRUNCATE);
		rows = &previewRow;
		count = 1;
	} else {
		IgniteHudDrain(now);
		for (int i = 0; i < kIgniteHudMaxRows; ++i) {
			if (!g_igniteRows[i].until) continue;
			if ((LONG)(g_igniteRows[i].until - now) <= 0) g_igniteRows[i] = {};
			else ++count;
		}
	}
	if (count <= 0) return;

	const int sc = g_igniteHudScale;
	const int fontPx = HudScalePx(g_igniteHudFont, sc);
	const unsigned long font = HudAcquireLayoutFont(fontPx, igniteHudFontSlot, 800);
	if (!font) return;
	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh)) return;

	const int padX = HudScalePx(12, sc), padY = HudScalePx(7, sc);
	const int textW = HudScalePx(260, sc);
	const int rowH = fontPx + HudScalePx(6, sc);
	const int panelW = padX * 2 + textW;
	const int panelH = padY * 2 + count * rowH - HudScalePx(2, sc);
	int x = 0, y = 0;
	HudFinalizePos(&g_igniteHudAbs, &g_igniteHudOffX, &g_igniteHudOffY,
		g_igniteHudAlign, sw, sh, panelW, panelH, &x, &y);
	HudPanelShadow(x, y, panelW, panelH);
	HudGlassBody(x, y, panelW, panelH);
	HudCornerBrackets(x, y, panelW, panelH, 8, RGB(255, 132, 48), preview ? 210 : 165);
	const int tx = x + padX;
	int ty = y + padY;
	const wchar_t* verb = UiText(UiId::IgniteHudVerb, L"点燃了");
	const COLORREF cName = RGB(255, 255, 255);
	const COLORREF cVerb = RGB(255, 214, 96);
	for (int i = 0; i < (preview ? 1 : kIgniteHudMaxRows); ++i) {
		const IgniteHudRow& row = rows[i];
		if (!row.until) continue;
		wchar_t igniter[32]{};
		wcsncpy_s(igniter, row.igniter, _TRUNCATE);
		const wchar_t* target = row.kind == 2 ? L"Tank" : L"Witch";
		auto lineW = [&]() {
			return SurfTextWFont(font, igniter) + SurfTextWFont(font, verb)
				+ SurfTextWFont(font, target);
		};
		while (wcslen(igniter) > 3 && lineW() > textW - HudScalePx(4, sc))
			igniter[wcslen(igniter) - 1] = 0;
		int cx = tx;
		SurfTextAt(font, cx, ty, cName, igniter);
		cx += SurfTextWFont(font, igniter);
		SurfTextAt(font, cx, ty, cVerb, verb);
		cx += SurfTextWFont(font, verb);
		SurfTextAt(font, cx, ty, cName, target);
		ty += rowH;
	}
}
