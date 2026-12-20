// skeeto_style.cpp — load/resolve DIY kill-feedback styles
#ifdef _MSC_VER
#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#endif
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <shlobj.h>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cstdint>
#include <cctype>
#include <new>
#include <algorithm>
#include "clientux/combat/skeeto_style.h"
#include "platform/skeeto_game_files.h"
#include "platform/skeeto_game_files_internal.h"
#include "shared/skeeto_filesystem.h"

static DlcCatalog g_cat{};
static unsigned g_catalogGeneration = 0;
unsigned DlcCatalogGeneration() { return g_catalogGeneration; }
static int g_styleLimit = 64;
static bool g_styleLimitPending = false;

int DlcStyleLimit() { return g_styleLimit; }
bool DlcStyleLimitPending() { return g_styleLimitPending; }
void DlcSetStyleLimit(int limit) {
	const auto* end = kDlcStyleLimits + _countof(kDlcStyleLimits);
	if (std::find(kDlcStyleLimits, end, limit) == end) limit = kDlcStyleLimits[0];
	if (g_styleLimit == limit) return;
	g_styleLimit = limit;
	g_styleLimitPending = true;
}
static int g_lastEngineJson = 0;
static int g_lastLooseJson = 0;
static int g_lastReloadMs = 0;
static bool g_catalogLoaded = false;
static bool g_engineGlobTried = false;
static DWORD g_engineGlobRetryAt = 0;
static int g_engineGlobEmptyTries = 0;

// Addon VPKs may join GAME after the first menu sample. Two identical
// hashes, or eight changes, then a scan is allowed to stick.
static unsigned g_gamePathHash = 0;
static unsigned g_engineGlobAtPath = 0;

static unsigned HashGameSearchPath() {
	IFileSystem* fs = FsGet();
	if (!fs) return 0;
	char paths[4096];
	paths[0] = 0;
	fs->GetSearchPath("GAME", true, paths, (int)sizeof(paths) - 1);
	paths[sizeof(paths) - 1] = 0;
	unsigned hash = 2166136261u;
	for (const char* p = paths; *p; ++p) {
		hash ^= (unsigned char)*p;
		hash *= 16777619u;
	}
	return hash ? hash : 1;
}

static void DlcRememberEngineGlobPath() {
	if (!g_gamePathHash) g_gamePathHash = HashGameSearchPath();
	g_engineGlobAtPath = g_gamePathHash;
}

void DlcNoteGameSearchPath() {
	if (!FsGet()) return;
	const unsigned hash = HashGameSearchPath();
	if (!hash) return;
	g_gamePathHash = hash;
	if (g_engineGlobAtPath && hash != g_engineGlobAtPath) {
		g_engineGlobTried = false;
		g_engineGlobEmptyTries = 0;
		g_engineGlobAtPath = 0;
	}
}

void DlcAllowEngineGlobAgain() {
	g_engineGlobTried = false;
	g_engineGlobEmptyTries = 0;
	g_engineGlobAtPath = 0;
	g_engineGlobRetryAt = 0;
}

static bool DlcGamePathSettled() {
	const unsigned hash = HashGameSearchPath();
	if (!hash) return false;
	g_gamePathHash = hash;
	static unsigned last = 0;
	static int stable = 0;
	static int waits = 0;
	if (hash == last) {
		if (stable < 2) ++stable;
	} else {
		last = hash;
		stable = 0;
	}
	if (stable >= 2) {
		waits = 0;
		return true;
	}
	if (++waits >= 8) {
		waits = 0;
		stable = 2;
		return true;
	}
	return false;
}

// ---- tiny JSON helpers (controlled schema only) ----
static const char* SkipWs(const char* p) {
	while (*p && (unsigned char)*p <= 32) ++p;
	return p;
}

static bool MatchKey(const char* p, const char* key, const char** after) {
	p = SkipWs(p);
	if (*p != '"') return false;
	++p;
	size_t n = strlen(key);
	if (strncmp(p, key, n) != 0 || p[n] != '"') return false;
	p = SkipWs(p + n + 1);
	if (*p != ':') return false;
	*after = SkipWs(p + 1);
	return true;
}

static bool ParseString(const char* p, char* out, size_t outN, const char** after) {
	p = SkipWs(p);
	if (*p != '"') return false;
	++p;
	size_t i = 0;
	while (*p && *p != '"') {
		if (*p == '\\' && p[1]) ++p;
		if (i + 1 < outN) out[i++] = *p;
		++p;
	}
	if (*p != '"') return false;
	out[i] = 0;
	*after = p + 1;
	return true;
}

static bool ParseInt(const char* p, int* out, const char** after) {
	p = SkipWs(p);
	char* end = nullptr;
	long v = strtol(p, &end, 10);
	if (end == p) return false;
	*out = (int)v;
	*after = end;
	return true;
}

static bool ParseBool(const char* p, bool* out, const char** after) {
	p = SkipWs(p);
	if (!strncmp(p, "true", 4)) { *out = true; *after = p + 4; return true; }
	if (!strncmp(p, "false", 5)) { *out = false; *after = p + 5; return true; }
	int v = 0;
	if (ParseInt(p, &v, after)) { *out = v != 0; return true; }
	return false;
}

static const char* FindObjectEnd(const char* p) {
	p = SkipWs(p);
	if (*p != '{') return nullptr;
	int depth = 0;
	bool inStr = false;
	for (const char* q = p; *q; ++q) {
		if (inStr) {
			if (*q == '\\' && q[1]) { ++q; continue; }
			if (*q == '"') inStr = false;
			continue;
		}
		if (*q == '"') { inStr = true; continue; }
		if (*q == '{') ++depth;
		else if (*q == '}') {
			if (--depth == 0) return q + 1;
		}
	}
	return nullptr;
}

// Optional JSON string array: ["a","b"]. Caps at maxN. elemCap includes trailing NUL budget.
static bool ParseStringArraySized(const char* p, char* base, int stride, int maxN, int elemCap,
	int* count, const char** after) {
	p = SkipWs(p);
	if (*p != '[') return false;
	++p;
	*count = 0;
	while (*p) {
		p = SkipWs(p);
		if (*p == ']') { ++p; break; }
		if (*p == ',') { ++p; continue; }
		char tmp[128]{};
		const char* next = nullptr;
		if (!ParseString(p, tmp, sizeof(tmp), &next)) {
			++p;
			continue;
		}
		if (*count < maxN && tmp[0] && elemCap > 1) {
			char* slot = base + (*count) * stride;
			strncpy(slot, tmp, (size_t)elemCap - 1);
			slot[elemCap - 1] = 0;
			++(*count);
		}
		p = next;
	}
	*after = p;
	return true;
}

static bool ParseStringArray(const char* p, char out[][64], int maxN, int* count, const char** after) {
	return ParseStringArraySized(p, &out[0][0], 64, maxN, 64, count, after);
}

static bool ExtractFx(const char* objStart, DlcFx* fx) {
	*fx = {};
	const char* end = FindObjectEnd(objStart);
	if (!end) return false;
	const char* p = objStart;
	while (p < end) {
		const char* after = nullptr;
		char tmp[96]{};
		int iv = 0;
		bool bv = false;
		if (MatchKey(p, "overlay", &after) && ParseString(after, tmp, sizeof(tmp), &p)) {
			strncpy(fx->overlay, tmp, sizeof(fx->overlay) - 1);
			fx->used = true;
			continue;
		}
		if (MatchKey(p, "overlay_sequence", &after)) {
			std::array<char, 96> frames[kDlcMaxOverlaySequence];
			int count = 0;
			if (ParseStringArraySized(after, reinterpret_cast<char*>(&frames), sizeof(frames[0]),
				kDlcMaxOverlaySequence, static_cast<int>(frames[0].size()), &count, &p)) {
				fx->overlaySequence = count > 0
					? std::make_shared<DlcOverlaySequence>(frames, frames + count) : nullptr;
				if (count > 0) fx->used = true;
				continue;
			}
		}
		if (MatchKey(p, "overlay_step_ms", &after) && ParseInt(after, &iv, &p)) {
			if (iv < 0) iv = 0;
			if (iv > 1000) iv = 1000;
			fx->overlayStepMs = iv;
			continue;
		}
		if (MatchKey(p, "particles", &after)
			&& ParseStringArray(after, fx->particleExtra, kDlcMaxParticleExtra, &fx->particleExtraCount, &p)) {
			if (fx->particleExtraCount > 0) fx->used = true;
			continue;
		}
		if (MatchKey(p, "particle", &after) && ParseString(after, tmp, sizeof(tmp), &p)) {
			strncpy(fx->particle, tmp, sizeof(fx->particle) - 1);
			fx->used = true;
			continue;
		}
		// Optional random pool (check before "sound").
		if (MatchKey(p, "sounds", &after)
			&& ParseStringArraySized(after, &fx->soundExtra[0][0], 96, kDlcMaxSoundExtra, 96,
				&fx->soundExtraCount, &p)) {
			if (fx->soundExtraCount > 0) fx->used = true;
			continue;
		}
		if (MatchKey(p, "sound", &after) && ParseString(after, tmp, sizeof(tmp), &p)) {
			strncpy(fx->sound, tmp, sizeof(fx->sound) - 1);
			fx->used = true;
			continue;
		}
		if (MatchKey(p, "priority", &after) && ParseInt(after, &iv, &p)) {
			fx->priority = iv;
			continue;
		}
		// Optional overlay lifetime (ms). Alias: duration / overlay_duration.
		// Omitted or 0 → DLL default (hit shorter; kill/etc. keep legacy ~240ms).
		if ((MatchKey(p, "overlay_ms", &after) || MatchKey(p, "duration", &after)
				|| MatchKey(p, "overlay_duration", &after))
			&& ParseInt(after, &iv, &p)) {
			if (iv < 0) iv = 0;
			if (iv > 5000) iv = 5000;
			fx->overlayMs = iv;
			continue;
		}
		if (MatchKey(p, "world", &after) && ParseBool(after, &bv, &p)) {
			fx->worldSpace = bv;
			continue;
		}
		++p;
	}
	if (fx->overlay[0] || fx->overlaySequence || fx->particle[0] || fx->sound[0]
		|| fx->particleExtraCount > 0 || fx->soundExtraCount > 0)
		fx->used = true;
	return fx->used;
}

static bool IsReservedStyleKey(const char* key) {
	return !_stricmp(key, "id") || !_stricmp(key, "name") || !_stricmp(key, "channel")
		|| !_stricmp(key, "sort") || !_stricmp(key, "streak") || !_stricmp(key, "note")
		|| !_stricmp(key, "hit") || !_stricmp(key, "hit_head") || !_stricmp(key, "kill") || !_stricmp(key, "headshot")
		|| !_stricmp(key, "melee") || !_stricmp(key, "grenade") || !_stricmp(key, "streak_default")
		|| !_strnicmp(key, "streak_", 7);
}

static bool ParseStyleJson(const char* json, DlcStyle* st) {
	*st = {};
	const char* p = json;
	const char* after = nullptr;
	char tmp[96]{};
	int iv = 0;
	bool bv = false;

	// top-level fields
	const char* q = json;
	while (*q) {
		if (MatchKey(q, "id", &after) && ParseString(after, tmp, sizeof(tmp), &q))
			strncpy(st->id, tmp, sizeof(st->id) - 1);
		else if (MatchKey(q, "name", &after) && ParseString(after, tmp, sizeof(tmp), &q))
			strncpy(st->name, tmp, sizeof(st->name) - 1);
		else if (MatchKey(q, "channel", &after) && ParseString(after, tmp, sizeof(tmp), &q))
			strncpy(st->channel, tmp, sizeof(st->channel) - 1);
		else if (MatchKey(q, "sort", &after) && ParseInt(after, &iv, &q))
			st->sort = iv;
		else
			++q;
	}

	// streak block
	q = json;
	while (*q) {
		if (MatchKey(q, "streak", &after)) {
			after = SkipWs(after);
			const char* end = FindObjectEnd(after);
			if (!end) break;
			const char* s = after;
			while (s < end) {
				if (MatchKey(s, "enabled", &after) && ParseBool(after, &bv, &s))
					st->streakEnabled = bv;
				else if (MatchKey(s, "wrap", &after) && ParseInt(after, &iv, &s))
					st->streakWrap = iv;
				else if (MatchKey(s, "priority", &after) && ParseInt(after, &iv, &s))
					st->streakPriority = iv;
				else
					++s;
			}
			break;
		}
		++q;
	}

	auto grabEvent = [&](const char* key, DlcFx* dst) {
		const char* t = json;
		while (*t) {
			if (MatchKey(t, key, &after)) {
				after = SkipWs(after);
				if (*after == '{')
					ExtractFx(after, dst);
				return;
			}
			++t;
		}
	};
	grabEvent("hit", &st->hit);
	grabEvent("kill", &st->kill);
	grabEvent("headshot", &st->headshot);
	grabEvent("melee", &st->melee);
	if (!_stricmp(st->channel, "ci") || !_stricmp(st->channel, "si")) {
		grabEvent("hit_head", &st->hitHead);
		grabEvent("grenade", &st->grenade);
	}

	for (int i = 1; i <= 10; ++i) {
		char key[16];
		snprintf(key, sizeof(key), "streak_%d", i);
		DlcFx fx{};
		grabEvent(key, &fx);
		if (fx.used) {
			st->streak[i] = fx;
			if (!st->streak[i].priority)
				st->streak[i].priority = st->streakPriority ? st->streakPriority : 10;
			st->streakSlot[i] = true;
		}
	}
	{
		DlcFx fx{};
		grabEvent("streak_default", &fx);
		if (fx.used) {
			st->streak[11] = fx;
			st->streakSlot[11] = true;
		}
	}

	const bool combatChannel = !_stricmp(st->channel, "ci") || !_stricmp(st->channel, "si");
	if (combatChannel) {
		// Dedicated melee multi-kill badges. The first melee kill keeps the ordinary
		// melee (knife) badge, so slots start at 2; [11] is the default overflow.
		for (int i = 2; i <= 10; ++i) {
			char mkey[24];
			snprintf(mkey, sizeof(mkey), "melee_streak_%d", i);
			DlcFx fx{};
			grabEvent(mkey, &fx);
			if (fx.used) {
				st->meleeStreak[i] = fx;
				st->meleeStreakSlot[i] = true;
			}
		}
		{
			DlcFx fx{};
			grabEvent("melee_streak_default", &fx);
			if (fx.used) {
				st->meleeStreak[11] = fx;
				st->meleeStreakSlot[11] = true;
			}
		}
	}

	// Extra named events (skeet/crown/etc.) — any other top-level object keys.
	q = json;
	while (*q && st->namedCount < kDlcMaxNamed) {
		q = SkipWs(q);
		if (*q != '"') { ++q; continue; }
		char key[40]{};
		const char* afterKey = nullptr;
		if (!ParseString(q, key, sizeof(key), &afterKey)) { ++q; continue; }
		afterKey = SkipWs(afterKey);
		if (*afterKey != ':') { q = afterKey; continue; }
		afterKey = SkipWs(afterKey + 1);
		if (*afterKey != '{') { q = afterKey; continue; }
		const char* tier = !_strnicmp(key, "melee_streak_", 13) ? key + 13 : "";
		const bool meleeKey = combatChannel && (!_stricmp(tier, "default") || !strcmp(tier, "10")
			|| (tier[0] >= '2' && tier[0] <= '9' && !tier[1]));
		if (IsReservedStyleKey(key) || meleeKey) {
			q = FindObjectEnd(afterKey);
			if (!q) break;
			continue;
		}
		DlcFx fx{};
		if (ExtractFx(afterKey, &fx) && fx.used) {
			strncpy(st->named[st->namedCount].key, key, sizeof(st->named[0].key) - 1);
			st->named[st->namedCount].fx = fx;
			++st->namedCount;
		}
		q = FindObjectEnd(afterKey);
		if (!q) break;
	}

	if (!st->id[0] || !st->channel[0])
		return false;
	if (!st->name[0])
		strncpy(st->name, st->id, sizeof(st->name) - 1);
	return true;
}

static bool ParseStyleJsonGuarded(const char* json, DlcStyle* st) {
	if (!json || !st) return false;
#ifdef _MSC_VER
	// Style JSON is user/workshop supplied and parsed only while rebuilding the
	// catalog.  A malformed buffer must disable that one style, never take down
	// the client during startup.
	__try {
		return ParseStyleJson(json, st);
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		return false; // The caller discards the partially parsed style.
	}
#else
	return ParseStyleJson(json, st);
#endif
}

static bool LooksLikeStyleJsonName(const char* n) {
	if (!n || _strnicmp(n, "skeeto_", 7) != 0) return false;
	const size_t len = strlen(n);
	return len > 5 && !_stricmp(n + len - 5, ".json");
}

static void AddStyleFromJson(const char* json);

static int ScanEngineGlob(const char* glob, const char* dirPrefix) {
	IFileSystem* fs = FsGet();
	if (!fs) return 0;
	// Keep enumeration in the same Source search-path domain used below by
	// FsReadGAME.  Plain FindFirst relies on the filesystem's implicit/default
	// path and can omit a subscribed workshop VPK even though Open(..., "GAME")
	// would read it once named.  FindFirstEx does not add a scan; it only makes
	// this one bounded scan enumerate the intended GAME mounts.
	FileFindHandle_t handle{};
	const char* name = fs->FindFirstEx(glob, "GAME", &handle);
	if (!name) return 0;
	int n = 0;
	while (name) {
		if (LooksLikeStyleJsonName(name)) {
			char full[260]{};
			snprintf(full, sizeof(full), "%s%s", dirPrefix, name);
			char* buf = nullptr;
			int len = 0;
			if (FsReadGAME(full, &buf, &len) && buf) {
				AddStyleFromJson(buf);
				free(buf);
				++n;
			}
		}
		name = fs->FindNext(handle);
	}
	fs->FindClose(handle);
	return n;
}

static void AddStyleFromJson(const char* json) {
	DlcStyle st{};
	if (!ParseStyleJsonGuarded(json, &st)) return;
	// de-dupe by id
	for (int i = 0; i < g_cat.count; ++i) {
		if (!_stricmp(g_cat.styles[i]->id, st.id)) {
			*g_cat.styles[i] = st;
			++g_catalogGeneration;
			return;
		}
	}
	if (g_cat.count >= g_styleLimit) return;
	auto style = std::unique_ptr<DlcStyle>(new (std::nothrow) DlcStyle(std::move(st)));
	if (style) { g_cat.styles[g_cat.count++] = std::move(style); ++g_catalogGeneration; }
}

static void ScanLooseDir(const char* dir) {
	char pattern[MAX_PATH]{};
	snprintf(pattern, sizeof(pattern), "%s\\skeeto_*.json", dir);
	WIN32_FIND_DATAA fd{};
	HANDLE h = FindFirstFileA(pattern, &fd);
	if (h == INVALID_HANDLE_VALUE) return;
	do {
		if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
		char path[MAX_PATH]{};
		snprintf(path, sizeof(path), "%s\\%s", dir, fd.cFileName);
		char* buf = nullptr;
		int len = 0;
		if (ReadWholeFileDisk(path, &buf, &len) && buf) {
			AddStyleFromJson(buf);
			free(buf);
		}
	} while (FindNextFileA(h, &fd));
	FindClose(h);
}

static bool StyleLess(const std::unique_ptr<DlcStyle>& a, const std::unique_ptr<DlcStyle>& b) {
	if (a->sort != b->sort) return a->sort < b->sort;
	const int name = _stricmp(a->name, b->name);
	return name ? name < 0 : _stricmp(a->id, b->id) < 0;
}

void DlcReloadCatalog(const char* gameLeft4Dead2Dir, bool allowEngineGlob) {
	if (allowEngineGlob && g_cat.count == 0 && !DlcGamePathSettled()) {
		g_engineGlobRetryAt = GetTickCount() + 500;
		return;
	}
	const DWORD t0 = GetTickCount();
	char ci[48]{}, si[48]{}, ff[48]{}, fx[48]{};
	char ciVoice[48]{}, siVoice[48]{};
	strncpy(ci, g_cat.ciId, sizeof(ci) - 1);
	strncpy(si, g_cat.siId, sizeof(si) - 1);
	strncpy(ff, g_cat.ffId, sizeof(ff) - 1);
	strncpy(fx, g_cat.fxId, sizeof(fx) - 1);
	strncpy(ciVoice, g_cat.ciSoundId, sizeof(ciVoice) - 1);
	strncpy(siVoice, g_cat.siSoundId, sizeof(siVoice) - 1);

	while (g_cat.count > 0) g_cat.styles[--g_cat.count].reset();
	strncpy(g_cat.ciId, ci, sizeof(g_cat.ciId) - 1);
	strncpy(g_cat.siId, si, sizeof(g_cat.siId) - 1);
	strncpy(g_cat.ffId, ff, sizeof(g_cat.ffId) - 1);
	strncpy(g_cat.fxId, fx, sizeof(g_cat.fxId) - 1);
	strncpy(g_cat.ciSoundId, ciVoice, sizeof(g_cat.ciSoundId) - 1);
	strncpy(g_cat.siSoundId, siVoice, sizeof(g_cat.siSoundId) - 1);

	g_lastEngineJson = 0;
	g_lastLooseJson = 0;

	// Loose disk first (cheap). Never glob GAME during map load — FindFirst on a
	// huge addon/VPK search path (e.g. 终极特感训练) can stall the loading bar for seconds
	// per call, and Paint used to call this every frame.
	if (gameLeft4Dead2Dir && gameLeft4Dead2Dir[0]) {
		char skeetoDir[MAX_PATH]{};
		snprintf(skeetoDir, sizeof(skeetoDir), "%s\\skeeto", gameLeft4Dead2Dir);
		const int before = g_cat.count;
		ScanLooseDir(skeetoDir);
		g_lastLooseJson = g_cat.count - before;
	}

	if (allowEngineGlob && FsGet()) {
		g_lastEngineJson += ScanEngineGlob("skeeto/skeeto_*.json", "skeeto/");
		if (g_lastEngineJson <= 0 && g_lastLooseJson <= 0)
			g_lastEngineJson += ScanEngineGlob("particles/skeeto_*.json", "particles/");
		if (g_lastEngineJson > 0) {
			g_engineGlobTried = true;
			g_engineGlobEmptyTries = 0;
		} else if (++g_engineGlobEmptyTries >= 4) {
			g_engineGlobTried = true;
		} else {
			g_engineGlobRetryAt = GetTickCount() + 500;
		}
		DlcRememberEngineGlobPath();
		DlcOpenSelectedStyleFiles();
	}

	if (g_cat.count > 1)
		std::sort(g_cat.styles, g_cat.styles + g_cat.count, StyleLess);
	g_catalogLoaded = true;
	g_styleLimitPending = false;
	g_lastReloadMs = (int)(GetTickCount() - t0);
	++g_catalogGeneration;
}

bool DlcEnsureCatalog(const char* gameLeft4Dead2Dir, bool allowEngineGlob) {
	if (allowEngineGlob) {
		// A successful loose scan is not proof that GAME/VPK styles have been
		// discovered.  Retried when the GAME search path changes.
		DlcNoteGameSearchPath();
		if (g_engineGlobTried && !g_styleLimitPending) return false;
		const DWORD now = GetTickCount();
		if (g_engineGlobRetryAt && (LONG)(now - g_engineGlobRetryAt) < 0)
			return false;
		if (!FsGet()) {
			// Engine startup can expose Paint before filesystem_stdio is ready.
			// Do not turn that transient condition into a per-Paint interface probe.
			g_engineGlobRetryAt = now + 500;
			return false;
		}
		g_engineGlobRetryAt = 0;
		DlcReloadCatalog(gameLeft4Dead2Dir, true);
		return true;
	}
	if (g_catalogLoaded) return false;
	DlcReloadCatalog(gameLeft4Dead2Dir, allowEngineGlob);
	return true;
}

bool DlcEngineGlobTried() { return g_engineGlobTried; }
bool DlcEngineCatalogReady() { return FsGet() != nullptr; }

static bool StyleIdTokenOk(const char* id) {
	if (!id || !id[0]) return false;
	int n = 0;
	for (const unsigned char* p = (const unsigned char*)id; *p; ++p, ++n) {
		if (n >= 40) return false;
		if (!isalnum(*p) && *p != '_' && *p != '-') return false;
	}
	return true;
}

bool DlcSelectedStyleMissing() {
	static const char* kChannels[] = { "ci", "si", "ff", "fx" };
	for (int i = 0; i < 4; ++i) {
		const char* id = DlcGetSelected(kChannels[i]);
		if (id && id[0] && _stricmp(id, "off") != 0 && !DlcFindStyle(id))
			return true;
	}
	return false;
}

int DlcOpenSelectedStyleFiles() {
	if (!FsGet()) return 0;
	static const char* kChannels[] = { "ci", "si", "ff", "fx" };
	static const char* kFmts[] = { "skeeto/skeeto_%s.json", "particles/skeeto_%s.json" };
	int added = 0;
	for (int i = 0; i < 4; ++i) {
		const char* id = DlcGetSelected(kChannels[i]);
		if (!id || !id[0] || _stricmp(id, "off") == 0 || DlcFindStyle(id)) continue;
		if (!StyleIdTokenOk(id)) continue;
		for (int f = 0; f < 2; ++f) {
			char path[260]{};
			snprintf(path, sizeof(path), kFmts[f], id);
			char* buf = nullptr;
			int len = 0;
			if (!FsReadGAME(path, &buf, &len) || !buf) continue;
			const int before = g_cat.count;
			AddStyleFromJson(buf);
			free(buf);
			if (g_cat.count > before || DlcFindStyle(id)) {
				++added;
				break;
			}
		}
	}
	return added;
}
int DlcLastEngineJsonCount() { return g_lastEngineJson; }
int DlcLastLooseJsonCount() { return g_lastLooseJson; }
int DlcLastReloadMs() { return g_lastReloadMs; }

const DlcCatalog* DlcGetCatalog() { return &g_cat; }

const DlcStyle* DlcFindStyle(const char* id) {
	if (!id || !id[0] || !_stricmp(id, "off")) return nullptr;
	for (int i = 0; i < g_cat.count; ++i)
		if (!_stricmp(g_cat.styles[i]->id, id))
			return g_cat.styles[i].get();
	return nullptr;
}

int DlcCountChannel(const char* channel) {
	int n = 0;
	for (int i = 0; i < g_cat.count; ++i)
		if (!_stricmp(g_cat.styles[i]->channel, channel))
			++n;
	return n;
}

const char* DlcChannelIdAt(const char* channel, int index) {
	int n = 0;
	for (int i = 0; i < g_cat.count; ++i) {
		if (_stricmp(g_cat.styles[i]->channel, channel)) continue;
		if (n == index) return g_cat.styles[i]->id;
		++n;
	}
	return nullptr;
}

const char* DlcChannelNameAt(const char* channel, int index) {
	int n = 0;
	for (int i = 0; i < g_cat.count; ++i) {
		if (_stricmp(g_cat.styles[i]->channel, channel)) continue;
		if (n == index) return g_cat.styles[i]->name;
		++n;
	}
	return nullptr;
}

const DlcStyle* DlcStyleByChannelIndex(const char* channel, int index) {
	const char* id = DlcChannelIdAt(channel, index);
	return id ? DlcFindStyle(id) : nullptr;
}

void DlcSetSelected(const char* channel, const char* id) {
	if (!channel) return;
	char* dst = nullptr;
	if (!_stricmp(channel, "ci")) dst = g_cat.ciId;
	else if (!_stricmp(channel, "si")) dst = g_cat.siId;
	else if (!_stricmp(channel, "ff")) dst = g_cat.ffId;
	else if (!_stricmp(channel, "fx")) dst = g_cat.fxId;
	if (!dst) return;
	if (!id || !_stricmp(id, "off")) dst[0] = 0;
	else {
		strncpy(dst, id, 47);
		dst[47] = 0;
	}
}

const char* DlcGetSelected(const char* channel) {
	if (!channel) return "";
	if (!_stricmp(channel, "ci")) return g_cat.ciId;
	if (!_stricmp(channel, "si")) return g_cat.siId;
	if (!_stricmp(channel, "ff")) return g_cat.ffId;
	if (!_stricmp(channel, "fx")) return g_cat.fxId;
	return "";
}

void DlcSetSoundSelected(const char* channel, const char* id) {
	if (!channel) return;
	char* dst = !_stricmp(channel, "ci") ? g_cat.ciSoundId
		: !_stricmp(channel, "si") ? g_cat.siSoundId : nullptr;
	if (!dst) return;
	if (!id || !_stricmp(id, "follow")) dst[0] = 0;
	else { strncpy(dst, id, 47); dst[47] = 0; }
}

const char* DlcGetSoundSelected(const char* channel) {
	if (!channel) return "follow";
	const char* value = !_stricmp(channel, "ci") ? g_cat.ciSoundId
		: !_stricmp(channel, "si") ? g_cat.siSoundId : "";
	return value[0] ? value : "follow";
}

int DlcIndexOfSelected(const char* channel) {
	const char* selected = DlcGetSelected(channel);
	if (!selected || !selected[0]) return -1;
	int index = 0;
	for (int i = 0; i < g_cat.count; ++i) {
		const auto& style = *g_cat.styles[i];
		if (_stricmp(style.channel, channel)) continue;
		if (!_stricmp(style.id, selected)) return index;
		++index;
	}
	return -1;
}

const char* DlcCycleChannel(const char* channel, int dir) {
	const int count = DlcCountChannel(channel);
	if (count <= 0) {
		// Keep the saved ID while its workshop pack is unavailable.
		const char* selected = DlcGetSelected(channel);
		return selected[0] ? selected : "off";
	}
	int index = DlcIndexOfSelected(channel);
	index += dir;
	if (index < -1) index = count - 1;
	if (index >= count) index = -1;
	const char* id = index < 0 ? "off" : DlcChannelIdAt(channel, index);
	DlcSetSelected(channel, id);
	return id;
}

static void Consider(DlcFx* best, const DlcFx* cand, bool soundOnly = false) {
	if (!cand || !cand->used) return;
	if (soundOnly && !cand->sound[0] && cand->soundExtraCount <= 0) return;
	if (!cand->overlay[0] && !cand->overlaySequence
		&& !cand->particle[0] && !cand->sound[0] && cand->particleExtraCount <= 0 && cand->soundExtraCount <= 0)
		return;
	if (!best->used || cand->priority > best->priority)
		*best = *cand;
}

// Whether an effect carries the media requested for this resolution (audio for
// sound-only voice selection, otherwise any visual/audio). Used to walk a
// fallback chain instead of stopping at a slot that has no usable media.
static bool FxMediaPresent(const DlcFx& fx, bool soundOnly) {
	if (soundOnly)
		return fx.sound[0] || fx.soundExtraCount > 0;
	return fx.overlay[0] || fx.overlaySequence || fx.particle[0]
		|| fx.particleExtraCount > 0 || fx.sound[0] || fx.soundExtraCount > 0;
}

bool DlcResolveForStyle(const DlcStyle* st, const char* kindHint, bool headshot, bool melee,
	int streakCount, int meleeStreakCount, DlcFx* out, bool soundOnly) {
	*out = {};
	if (!st) return false;

	DlcFx best{};
	const bool wantHeadHit = kindHint && !_stricmp(kindHint, "hit_head");

	if (wantHeadHit || (kindHint && !_stricmp(kindHint, "hit"))) {
		if (wantHeadHit) Consider(&best, &st->hitHead, soundOnly);
		if (!best.used) Consider(&best, &st->hit, soundOnly);
		if (!best.used) return false;
		*out = best;
		return true;
	}

	// Kill path: shared streak is the base (gun/HS/melee all inherit one counter).
	// melee/headshot only override when their priority is STRICTLY higher (CF knifed/HS).
	int n = streakCount;
	if (st->streakEnabled && st->streakWrap > 0) {
		if (n <= 0) n = 1;
		while (n > st->streakWrap) n -= st->streakWrap;
	}

	if (st->streakEnabled) {
		if (n >= 1 && n <= 10 && st->streakSlot[n])
			Consider(&best, &st->streak[n], soundOnly);
		else if (st->streakSlot[11])
			Consider(&best, &st->streak[11], soundOnly);
		else
			Consider(&best, &st->kill, soundOnly);
	} else {
		Consider(&best, &st->kill, soundOnly);
	}

	if (melee) {
		// Melee-streak badges follow the consecutive knife-kill count, not the
		// shared kill streak. Walk the badge-for-count, melee default, then knife
		// badge chain, taking the first entry with the requested media.
		int mn = meleeStreakCount;
		if (st->streakWrap > 0) {
			if (mn <= 0) mn = 1;
			while (mn > st->streakWrap) mn -= st->streakWrap;
		}
		const DlcFx* picks[3]{};
		int pc = 0;
		if (mn >= 2 && mn <= 10 && st->meleeStreakSlot[mn])
			picks[pc++] = &st->meleeStreak[mn];
		if (mn >= 2 && st->meleeStreakSlot[11])
			picks[pc++] = &st->meleeStreak[11];
		// CI's explicit headshot route historically excludes the ordinary knife
		// effect. Keep that presentation for old JSON while optional melee tiers
		// can use the actual weapon count. SI uses the ordinary kill route.
		if (!kindHint || _stricmp(kindHint, "headshot"))
			picks[pc++] = &st->melee;
		for (int i = 0; i < pc; ++i) {
			if (FxMediaPresent(*picks[i], soundOnly)) {
				Consider(&best, picks[i], soundOnly);
				break;
			}
		}
	}
	if (headshot)
		Consider(&best, &st->headshot, soundOnly);
	if (kindHint && !_stricmp(kindHint, "grenade"))
		Consider(&best, &st->grenade, soundOnly);

	if (!best.used) return false;
	*out = best;
	return true;
}

bool DlcResolve(const char* channel, const char* kindHint, bool headshot, bool melee,
	int streakCount, int meleeStreakCount, DlcFx* out) {
	return DlcResolveForStyle(DlcFindStyle(DlcGetSelected(channel)), kindHint,
		headshot, melee, streakCount, meleeStreakCount, out, false);
}

const DlcFx* DlcFindNamedFx(const DlcStyle* st, const char* eventKey) {
	if (!st || !eventKey || !eventKey[0]) return nullptr;
	for (int i = 0; i < st->namedCount; ++i) {
		if (!_stricmp(st->named[i].key, eventKey) && st->named[i].fx.used)
			return &st->named[i].fx;
	}
	return nullptr;
}

bool DlcResolveNamed(const char* channel, const char* eventKey, DlcFx* out) {
	const auto* fx = DlcFindNamedFx(DlcFindStyle(DlcGetSelected(channel)), eventKey);
	*out = fx ? *fx : DlcFx{};
	return fx != nullptr;
}

bool DlcResolveKillVoiceNamed(const char* channel, const char* eventKey, DlcFx* out) {
	*out = {};
	if (!eventKey || !eventKey[0]) return false;
	const char* id = DlcGetSoundSelected(channel);
	if (!_stricmp(id, "off")) return false;
	const DlcStyle* st = DlcFindStyle(!_stricmp(id, "follow") ? DlcGetSelected(channel) : id);
	if (!st || _stricmp(st->channel, channel)) return false;
	const DlcFx* fx = DlcFindNamedFx(st, eventKey);
	if (!fx || (!fx->sound[0] && fx->soundExtraCount <= 0)) return false;
	*out = *fx;
	return true;
}

const char* DlcPickSound(const DlcFx* fx, char* out, size_t outN) {
	if (!out || outN == 0) return nullptr;
	out[0] = 0;
	if (!fx) return nullptr;

	const char* cands[1 + kDlcMaxSoundExtra];
	int n = 0;
	if (fx->soundExtraCount > 0) {
		for (int i = 0; i < fx->soundExtraCount; ++i) {
			if (fx->soundExtra[i][0])
				cands[n++] = fx->soundExtra[i];
		}
		// Include singular "sound" in the pool when both are set.
		if (fx->sound[0])
			cands[n++] = fx->sound;
	} else if (fx->sound[0]) {
		strncpy(out, fx->sound, outN - 1);
		out[outN - 1] = 0;
		return out;
	}
	if (n <= 0) return nullptr;
	if (n == 1) {
		strncpy(out, cands[0], outN - 1);
		out[outN - 1] = 0;
		return out;
	}
	static unsigned s_rng = 0xA5A5u;
	s_rng = s_rng * 1664525u + 1013904223u;
	const unsigned idx = s_rng % (unsigned)n;
	strncpy(out, cands[idx], outN - 1);
	out[outN - 1] = 0;
	return out;
}

struct DlcCatalogRecovery {
	DlcGameGlobScan* scan = nullptr;
	int json = 0;
	int elapsedMs = 0;
	bool legacy = false;
};
static DlcCatalogRecovery g_catalogRecovery;

void DlcCatalogRecoveryCancel() {
	DlcGameGlobScanCancel(g_catalogRecovery.scan);
	g_catalogRecovery = DlcCatalogRecovery{};
}

bool DlcCatalogRecoveryBegin() {
	const DWORD t0 = GetTickCount();
	// Keep a capacity change pending until the new scan finishes. If cancelled,
	// the ordinary menu path can still rebuild it; never erase the live catalog
	// or acknowledge the setting merely because recovery started.
	while (g_cat.count > g_styleLimit) g_cat.styles[--g_cat.count].reset();
	g_catalogRecovery = DlcCatalogRecovery{};
	g_catalogRecovery.scan = DlcGameGlobScanBegin("skeeto/skeeto_*.json");
	g_catalogRecovery.elapsedMs = (int)(GetTickCount() - t0);
	return g_catalogRecovery.scan != nullptr;
}

static void DlcCatalogRecoveryRead(const char* name, void*) {
	if (!LooksLikeStyleJsonName(name)) return;
	char path[260]{};
	snprintf(path, sizeof(path), "%s%s", g_catalogRecovery.legacy ? "particles/" : "skeeto/", name);
	char* json = nullptr;
	int length = 0;
	if (FsReadGAME(path, &json, &length) && json) {
		AddStyleFromJson(json);
		free(json);
		++g_catalogRecovery.json;
	}
}

int DlcCatalogRecoveryPump() {
	const DWORD t0 = GetTickCount();
	int result = DlcGameGlobScanPump(g_catalogRecovery.scan, 1, &DlcCatalogRecoveryRead, nullptr);
	if (result == 1 && !g_catalogRecovery.legacy && !g_catalogRecovery.json && !g_cat.count) {
		DlcGameGlobScanCancel(g_catalogRecovery.scan);
		g_catalogRecovery.legacy = true;
		g_catalogRecovery.scan = DlcGameGlobScanBegin("particles/skeeto_*.json");
		result = g_catalogRecovery.scan ? 0 : -1;
	}
	if (result != 0) {
		DlcGameGlobScanCancel(g_catalogRecovery.scan);
		g_catalogRecovery.scan = nullptr;
		if (g_cat.count > 1) {
			std::sort(g_cat.styles, g_cat.styles + g_cat.count, StyleLess);
			++g_catalogGeneration; // Picker indexes change even if the last slice adds nothing.
		}
		if (result == 1) {
			if (g_catalogRecovery.json > 0) {
				g_engineGlobTried = true;
				g_engineGlobEmptyTries = 0;
			} else if (++g_engineGlobEmptyTries >= 4) {
				g_engineGlobTried = true;
			} else {
				g_engineGlobRetryAt = GetTickCount() + 500;
			}
			DlcRememberEngineGlobPath();
			g_catalogLoaded = true;
			g_styleLimitPending = false;
		}
		g_lastEngineJson = g_catalogRecovery.json;
	}
	g_catalogRecovery.elapsedMs += (int)(GetTickCount() - t0);
	if (result != 0) g_lastReloadMs = g_catalogRecovery.elapsedMs;
	return result == 0 ? 0 : result == 1 ? 1 : -1;
}
