#include "clientux/system/skeeto_skt_cvar.h"
#include "clientux/system/skeeto_skt_cvar_bus_externs.h"
#include "shared/skeeto_bootstrap_common.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "ui_esc/skeeto_escui_editor.h"
#include "bus/skeeto_host.h"
#include "clientux/system/skeeto_idle_flashlight.h"
#include "bus/helpers/skeeto_memread.h"
#include "shared/skeeto_fcvar_bits.h"
#include <Windows.h>
#include <ShlObj.h>
#include <atomic>
#include <cfloat>
#include <cstdio>
#include <cstring>
#include <cmath>

static void SktCvarApplyLoaded();
static bool SktCvarSetFromString(void* var, const char* name, const char* value, char* actual, size_t cap);
static bool SktCvarRestore(void* var, const char* name, const CvarValueSnapshot& original);
static bool SktCvarNameOk(const char* name);
static bool SktCvarPinValueOk(const char* value);

int CmdArgC(const int* cmd);
const char* CmdArg(const int* cmd, int i);
void ConEcho(const char* s);
void Log(const char* fmt, ...);
bool SkeetoFeaturesOn();
void MenuMarkDirty();
bool UiResolveEnglish(int mode, const char* language);
extern void* g_cvar;
extern bool g_optSktCvarRemember;
extern int g_uiLang;
extern std::atomic_bool g_uiEnglish;
extern std::atomic_bool g_run;

struct SktCvarSlot {
	char name[80];
	CvarValueSnapshot original;
	char desired[192];
	bool haveOriginal;
	bool haveDesired;
	bool appliedLive;
};
static SktCvarSlot g_sktCvarSlots[kSktCvarMax]{};
static int g_sktCvarN = 0;
static bool g_sktCvarSuspended = false;
static bool g_sktCvarLoading = false;
bool g_sktCvarPinsLoaded = false;
DWORD g_sktCvarSaveAt = 0;
struct SktCvarPinJob { int n = 0; char name[kSktCvarMax][80]{}; char desired[kSktCvarMax][192]{}; };
static SktCvarPinJob g_sktCvarJob{};
static std::atomic_int g_sktCvarJobPending{0};

static SktCvarSlot* SktCvarFindSlot(const char* name, bool add) {
	if (!name || !name[0]) return nullptr;
	for (int i = 0; i < g_sktCvarN; ++i) {
		if (!_stricmp(g_sktCvarSlots[i].name, name))
			return &g_sktCvarSlots[i];
	}
	if (!add || g_sktCvarN >= kSktCvarMax) return nullptr;
	SktCvarSlot& s = g_sktCvarSlots[g_sktCvarN++];
	memset(&s, 0, sizeof(s));
	strncpy(s.name, name, sizeof(s.name) - 1);
	return &s;
}

static void SktCvarRemember(const char* name, const CvarValueSnapshot* original, const char* desired, bool applied = false) {
	if (!SktCvarNameOk(name) || !SktCvarPinValueOk(desired)) return;
	SktCvarSlot* s = SktCvarFindSlot(name, true);
	if (!s) {
		Log("skt_cvar: track table full (%s)", name ? name : "?");
		return;
	}
	if (!s->haveOriginal && original) {
		s->original = *original;
		s->haveOriginal = true;
	}
	strcpy_s(s->desired, desired);
	s->haveDesired = true;
	if (applied) s->appliedLive = true;
	if (!g_sktCvarLoading && g_optSktCvarRemember)
		g_sktCvarSaveAt = GetTickCount() + 400u;
}

// Table stays process-lifetime. Only the live ConVar is restored while addon-ban
// policy is on; leaving the server writes desired values back.
void SktCvarSuspendLive() {
	if (g_sktCvarSuspended) return;
	g_sktCvarSuspended = true;
	int n = 0;
	for (int i = 0; i < g_sktCvarN; ++i) {
		SktCvarSlot& s = g_sktCvarSlots[i];
		if (!s.appliedLive || !s.haveOriginal || !s.name[0]) continue;
		if (SktCvarRestore(CvarFind(s.name), s.name, s.original)) {
			s.appliedLive = false;
			++n;
		}
	}
	if (n)
		Log("skt_cvar: suspended %d poke(s) for mod-ban policy", n);
}

void SktCvarResumeLive() {
	if (!g_sktCvarSuspended) return;
	g_sktCvarSuspended = false;
	SktCvarApplyLoaded();
}

// The engine can reset client ConVars during map loading. Reapply values
// recorded by skt_cvar once on the first ready Paint, never from the worker
// or a per-frame path. Server policy remains the authority while suspended.
void SktCvarReapplyOnMapEnter() {
	SktCvarApplyLoaded();
}
void SktCvarConPrint(const char* line) {
	if (!line || !line[0]) return;
	char safe[280]{};
	int o = 0;
	for (const char* p = line; *p && o < 268; ++p) {
		const char c = *p;
		safe[o++] = (c == '"' || c == ';' || c == '\n' || c == '\r') ? ' ' : c;
	}
	ConEcho(safe);
}

static bool SktCvarNameOk(const char* s) {
	if (!s || !s[0]) return false;
	size_t n = 0;
	for (; s[n]; ++n) {
		if (n >= sizeof(SktCvarSlot::name) - 1) return false;
		const unsigned char c = (unsigned char)s[n];
		if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
			|| (c >= '0' && c <= '9') || c == '_'))
			return false;
	}
	return n >= 1;
}

const char* SktCvarReadCString(void* var) {
	void* parent = CvarParent(var);
	if (!parent) return nullptr;
	const char* str = *(const char**)((uint8_t*)parent + 0x24);
	const int slen = *(int*)((uint8_t*)parent + 0x28);
	if (!str || !PtrCommitted(str) || slen < 0 || slen > 1024) return nullptr;
	return str;
}

void MenuShellLanguagePublish() {
	const bool english = g_uiLang == 2 || (g_uiLang == 0 && g_uiAutoEnglish);
	if (g_uiEnglish.exchange(english, std::memory_order_relaxed) != english) {
		g_mapHudLayoutStem[0] = 0;
		g_botNameMenuStatus[0] = 0;
		MenuMarkDirty();
	}
}

bool UiReadGameLanguage(char (&language)[32]) {
	// Paint thread only. Use the existing ConVar layout; never retain engine strings.
	__try {
		const char* value = SktCvarReadCString(CvarFind("cl_language"));
		if (!value || !value[0]) return false;
		for (size_t i = 0; i < sizeof(language); ++i) {
			language[i] = value[i];
			if (!language[i]) return true;
		}
	} __except (EXCEPTION_EXECUTE_HANDLER) {}
	language[0] = 0;
	return false;
}

void UiLanguagePump() {
	if (g_uiLanguageReady || !g_run.load(std::memory_order_relaxed)) return;
	static DWORD nextAttempt = 0;
	static unsigned attempts = 0;
	const DWORD now = GetTickCount();
	if (nextAttempt && (LONG)(now - nextAttempt) < 0) return;
	nextAttempt = now + 500;
	char language[32]{};
	const bool found = g_cvar && UiReadGameLanguage(language);
	if (found || ++attempts >= 20) {
		g_uiAutoEnglish = found && UiResolveEnglish(0, language);
		g_uiLanguageReady = true;
		MenuShellLanguagePublish();
	}
}

static bool SktCvarPinValueOk(const char* value) {
	return value && strnlen_s(value, sizeof(SktCvarSlot::desired)) < sizeof(SktCvarSlot::desired)
		&& !strchr(value, '\r') && !strchr(value, '\n');
}

static bool SktCvarUsesLegacyNumeric(void* var, const char* name) {
	if (!_stricmp(name, "r_flashlightbrightness")) return true;
	// The existing explicit numeric path historically accepts game/debug
	// variables. No ordinary ABI failure is eligible for this route.
	constexpr int legacy = kFCvarGameDll | kFCvarReplicated | kFCvarCheat | kFCvarDevOnly | kFCvarHidden;
	const int flags = CvarFlagsOf(var);
	return (flags & legacy) && !(flags & (1 << 5) /* PROTECTED */);
}

static bool SktCvarParseLegacyNumber(const char* value, float& number) {
	char* end = nullptr;
	number = strtof(value, &end);
	return end != value && !*end && _finite(number);
}

static bool SktCvarBaseline(void* var, const char* name, CvarValueSnapshot& original) {
	if (!CvarReadValueSnapshot(var, original)) return false;
	// This renderer setting is queried and restored through its numeric value.
	if (!_stricmp(name, "r_flashlightbrightness")) IdleFlashlightDeferredBrightness(original.number);
	return true;
}

static bool SktCvarReadTrackedValue(void* var, const char* name, char* out, size_t cap) {
	if (!CvarReadNativeText(var, out, cap)) return false;
	if (!SktCvarUsesLegacyNumeric(var, name)) return true;
	float value = 0.f;
	if (!CvarReadPair(var, nullptr, &value) || !_finite(value)) return false;
	const int n = snprintf(out, cap, "%.9g", double(value));
	return n >= 0 && static_cast<size_t>(n) < cap;
}

static bool SktCvarCanRecordWhilePaused(void* var, const char* name, const char* value) {
	float number = 0.f;
	return SktCvarUsesLegacyNumeric(var, name) ? SktCvarParseLegacyNumber(value, number)
		: CvarCanSetNativeClientText(var);
}

static bool SktCvarSetFromString(void* var, const char* name, const char* value, char* actual, size_t cap) {
	if (!var || !actual || cap == 0) return false;
	const bool flashlight = !_stricmp(name, "r_flashlightbrightness");
	if (!flashlight) {
		const auto native = CvarSetNativeClientText(var, value, actual, cap);
		if (native == CvarTextResult::Applied) return true; // Preserve actual clamp/normalization.
		if (native != CvarTextResult::Restricted) return false; // Never fall back after an ABI/read failure.
		if (!SktCvarUsesLegacyNumeric(var, name)) return false;
	}
	float expected = 0.f;
	if (!SktCvarParseLegacyNumber(value, expected)) return false;
	if (flashlight) {
		IdleFlashlightBrightWrite(expected);
		float deferred;
		if (IdleFlashlightDeferredBrightness(deferred))
			return deferred == expected && snprintf(actual, cap, "%.9g", double(deferred)) > 0;
	} else if (!CvarWriteValue(name, value))
		return false;
	// The legacy path updates the numeric fields synchronously but may leave
	// its text stale. Do not assert an exact string or renderer change here.
	float observed = 0.f;
	if (!CvarReadPair(var, nullptr, &observed) || observed != expected) return false;
	return snprintf(actual, cap, "%.9g", double(observed)) > 0;
}

static bool SktCvarRestore(void* var, const char* name, const CvarValueSnapshot& original) {
	if (!var) return false;
	const bool flashlight = !_stricmp(name, "r_flashlightbrightness");
	if (!flashlight) {
		const auto native = CvarRestoreNativeClientValue(var, original);
		if (native == CvarTextResult::Applied) return true;
		if (native != CvarTextResult::Restricted || !SktCvarUsesLegacyNumeric(var, name)) return false;
	}
	if (!flashlight && CvarMatchesNumericSnapshot(var, original)) return true;
	if (!_finite(original.number)) return false;
	char value[48]{}, actual[48]{};
	snprintf(value, sizeof(value), "%.9g", double(original.number));
	return SktCvarSetFromString(var, name, value, actual, sizeof(actual))
		&& (flashlight || CvarMatchesNumericSnapshot(var, original));
}

static void SktCvarPrintValue(const char* name, void* var) {
	char cur[kCvarNativeTextCapacity]{};
	if (!SktCvarReadTrackedValue(var, name, cur, sizeof(cur)) && !CvarReadNativeText(var, cur, sizeof(cur))) {
		SktCvarConPrint("[Skeeto] skt_cvar: value unavailable or too long");
		return;
	}
	char line[352]{};
	snprintf(line, sizeof(line), "%s: %s", name, cur);
	SktCvarConPrint(line);
}

// Paint action edge only; like the console action this must have a complete
// baseline before writing, and may not mutate a variable the table cannot hold.
int SktCvarMenuWrite(const char* name, float value) {
	if (!SktCvarNameOk(name) || !_finite(value)) return 0;
	void* var = CvarFind(name);
	if (!var) return 0;
	auto* slot = SktCvarFindSlot(name, false);
	if (!slot && g_sktCvarN >= kSktCvarMax) return 0;
	CvarValueSnapshot original{};
	char desired[48]{};
	const bool needOriginal = !slot || !slot->haveOriginal;
	if (needOriginal && !SktCvarBaseline(var, name, original)) return 0;
	snprintf(desired, sizeof(desired), "%.9g", double(value));
	if (g_pureSuppress.load(std::memory_order_relaxed)) {
		if (!SktCvarCanRecordWhilePaused(var, name, desired)) return 0;
		SktCvarRemember(name, nullptr, desired);
		return 2;
	}
	char actual[kCvarNativeTextCapacity]{};
	if (!SktCvarSetFromString(var, name, desired, actual, sizeof(actual)) || !SktCvarPinValueOk(actual)) return 0;
	SktCvarRemember(name, needOriginal ? &original : nullptr, actual, true);
	return 1;
}

void SkCmd_Cvar(int* cmd) {
	const int argc = CmdArgC(cmd);
	if (argc < 2) {
		SktCvarConPrint("[Skeeto] skt_cvar <name> [value]");
		return;
	}
	const char* name = CmdArg(cmd, 1);
	if (!SktCvarNameOk(name)) {
		SktCvarConPrint("[Skeeto] skt_cvar: bad or overlong ConVar name");
		return;
	}
	void* var = CvarFind(name);
	if (!var) {
		char line[280]{};
		snprintf(line, sizeof(line), "[Skeeto] skt_cvar: ConVar not found: %s", name);
		SktCvarConPrint(line);
		return;
	}
	if (argc < 3) {
		SktCvarPrintValue(name, var);
		return;
	}
	char value[sizeof(SktCvarSlot::desired)]{};
	size_t count = 0;
	for (int i = 2; i < argc; ++i) {
		const char* token = CmdArg(cmd, i);
		if (!token) token = "";
		const size_t n = strnlen_s(token, sizeof(value));
		const size_t separator = i == 2 ? 0 : 1;
		if (n + separator >= sizeof(value) - count) {
			SktCvarConPrint("[Skeeto] skt_cvar: value too long (nothing changed)");
			return;
		}
		if (separator) value[count++] = ' ';
		memcpy(value + count, token, n);
		count += n;
	}
	if (!SktCvarPinValueOk(value)) {
		SktCvarConPrint("[Skeeto] skt_cvar: value cannot be stored");
		return;
	}
	if (!SktCvarFindSlot(name, false) && g_sktCvarN >= kSktCvarMax) {
		SktCvarConPrint("[Skeeto] skt_cvar: pin table full (nothing changed)");
		return;
	}
	CvarValueSnapshot original{};
	if (!SktCvarBaseline(var, name, original)) {
		SktCvarConPrint("[Skeeto] skt_cvar: unable to read complete baseline (nothing changed)");
		return;
	}
	char line[620]{};
	if (g_pureSuppress.load(std::memory_order_relaxed)) {
		if (!SktCvarCanRecordWhilePaused(var, name, value)) {
			SktCvarConPrint("[Skeeto] skt_cvar: unsupported value or variable (not pinned)");
			return;
		}
		SktCvarRemember(name, nullptr, value);
		snprintf(line, sizeof(line), "%s: recorded %s (inactive on addon-ban server)", name, value);
		SktCvarConPrint(line);
		return;
	}
	char oldNumber[48]{};
	const char* oldVal = original.text;
	if (SktCvarUsesLegacyNumeric(var, name)) {
		snprintf(oldNumber, sizeof(oldNumber), "%.9g", double(original.number));
		oldVal = oldNumber;
	}
	char actual[kCvarNativeTextCapacity]{};
	if (!SktCvarSetFromString(var, name, value, actual, sizeof(actual)) || !SktCvarPinValueOk(actual)) {
		SktCvarConPrint("[Skeeto] skt_cvar: set refused or not verified (not pinned)");
		return;
	}
	SktCvarRemember(name, &original, actual, true);
	snprintf(line, sizeof(line), "%s: %s -> %s", name, oldVal, actual);
	SktCvarConPrint(line);
	Log("skt_cvar %s: %s -> %s", name, oldVal, actual);
}
void SktCvarPinPath(wchar_t* out, int cap) {
	if (!out || cap < 8) return;
	out[0] = 0;
	const wchar_t* directory = EscUiConfigDirectory();
	if (!directory[0]) return;
	swprintf_s(out, cap, L"%s\\skt_cvar_pins.txt", directory);
}

void SktCvarEnsureLoaded() {
	if (g_sktCvarPinsLoaded || !g_optSktCvarRemember || !EscUiConfigDirectory()[0]) return;
	g_sktCvarPinsLoaded = true;
	wchar_t path[SKT_PATH_CAP]{};
	SktCvarPinPath(path, SKT_PATH_CAP);
	if (!path[0]) return;
	FILE* f = _wfopen(path, L"rb");
	if (!f) return;
	g_sktCvarLoading = true;
	char line[320]{};
	while (fgets(line, (int)sizeof(line), f)) {
		char* eq = strchr(line, '=');
		if (!eq || eq == line) continue;
		*eq = 0;
		char* val = eq + 1;
		val[strcspn(val, "\r\n")] = 0;
		if (!SktCvarNameOk(line) || !SktCvarPinValueOk(val)) continue;
		SktCvarRemember(line, nullptr, val);
	}
	fclose(f);
	g_sktCvarLoading = false;
	g_sktCvarSaveAt = 0;
}

void SktCvarApplyLoaded() {
	SktCvarEnsureLoaded();
	if (g_sktCvarSuspended || !SkeetoFeaturesOn()) return;
	int refused = 0;
	for (int i = 0; i < g_sktCvarN; ++i) {
		SktCvarSlot& s = g_sktCvarSlots[i];
		if (!s.name[0] || !s.haveDesired) continue;
		void* var = CvarFind(s.name);
		CvarValueSnapshot original{};
		char actual[kCvarNativeTextCapacity]{};
		if (!var || (!s.haveOriginal && !SktCvarBaseline(var, s.name, original))
			|| !SktCvarSetFromString(var, s.name, s.desired, actual, sizeof(actual))) {
			++refused;
			continue;
		}
		if (!s.haveOriginal) {
			s.original = original;
			s.haveOriginal = true;
		}
		s.appliedLive = true;
	}
	if (refused) Log("skt_cvar: %d remembered value(s) refused or unverified", refused);
}

void SktCvarFlushPins(bool force) {
	if (!EscUiConfigDirectory()[0]) return;
	if (!force) {
		if (!g_sktCvarSaveAt || (LONG)(GetTickCount() - g_sktCvarSaveAt) < 0) return;
	} else if (!g_sktCvarSaveAt && !g_sktCvarJobPending.load(std::memory_order_acquire)) {
		return;
	}
	if (g_sktCvarJobPending.load(std::memory_order_acquire)) return;
	g_sktCvarSaveAt = 0;
	if (!g_optSktCvarRemember) return;
	SktCvarPinJob job{};
	job.n = 0;
	for (int i = 0; i < g_sktCvarN && job.n < kSktCvarMax; ++i) {
		const SktCvarSlot& s = g_sktCvarSlots[i];
		if (!s.name[0] || !s.haveDesired || !SktCvarNameOk(s.name)) continue;
		strncpy(job.name[job.n], s.name, 79);
		strncpy(job.desired[job.n], s.desired, 191);
		++job.n;
	}
	g_sktCvarJob = job;
	g_sktCvarJobPending.store(1, std::memory_order_release);
}

void SktCvarClearPins() {
	int unverified = 0;
	for (int i = 0; i < g_sktCvarN; ++i) {
		SktCvarSlot& s = g_sktCvarSlots[i];
		if (s.appliedLive && s.haveOriginal && s.name[0] && !SktCvarRestore(CvarFind(s.name), s.name, s.original))
			++unverified;
	}
	if (unverified) Log("skt_cvar: %d original value(s) could not be verified on clear", unverified);
	g_sktCvarN = 0;
	memset(g_sktCvarSlots, 0, sizeof(g_sktCvarSlots));
	g_sktCvarSaveAt = 0;
	g_sktCvarPinsLoaded = true;
	if (g_sktCvarJobPending.load(std::memory_order_acquire)) return;
	g_sktCvarJob = {};
	g_sktCvarJob.n = -1;
	g_sktCvarJobPending.store(1, std::memory_order_release);
}

void SktCvarWritePinJob() {
	if (!g_sktCvarJobPending.exchange(0, std::memory_order_acq_rel)) return;
	wchar_t path[SKT_PATH_CAP]{};
	SktCvarPinPath(path, SKT_PATH_CAP);
	if (!path[0]) return;
	if (g_sktCvarJob.n < 0) {
		DeleteFileW(path);
		return;
	}
	wchar_t directory[SKT_PATH_CAP]{};
	wcscpy_s(directory, EscUiConfigDirectory());
	const int made = SHCreateDirectoryExW(nullptr, directory, nullptr);
	if (made != ERROR_SUCCESS && made != ERROR_ALREADY_EXISTS && made != ERROR_FILE_EXISTS) {
		Log("skt_cvar: pin directory unavailable");
		return;
	}
	wchar_t temporary[SKT_PATH_CAP + 8]{};
	swprintf_s(temporary, L"%s.tmp", path);
	FILE* f = _wfopen(temporary, L"wb");
	if (!f) {
		Log("skt_cvar: pin file not written");
		return;
	}
	for (int i = 0; i < g_sktCvarJob.n; ++i)
		fprintf(f, "%s=%s\n", g_sktCvarJob.name[i], g_sktCvarJob.desired[i]);
	fclose(f);
	if (!MoveFileExW(temporary, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
		DeleteFileW(temporary);
		Log("skt_cvar: pin file not replaced");
	}
}
