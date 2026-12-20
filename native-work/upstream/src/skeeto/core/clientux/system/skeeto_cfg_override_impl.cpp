#include "clientux/system/skeeto_cfg_override_externs.h"
#include "clientux/system/skeeto_cfg_override_impl.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "shared/skeeto_fcvar_bits.h"
#include "bus/skeeto_host.h"
#include <Windows.h>
#include <cmath>
#include <cstdio>
#include <cstring>

extern char g_gameL4d2Dir[MAX_PATH];
bool SkeetoFeaturesOn();
void EngClientCmd(const char* cmd);

using CfgOvLimits::kCfgOvMaxPresets;
using CfgOvLimits::kCfgOvMaxLines;
using CfgOvLimits::kCfgOvLineMax;
using CfgOvLimits::kCfgOvIdMax;
using CfgOvLimits::kCfgOvMaxFileBytes;
using CfgOvLimits::kCfgOvMaxTracked;
// cfg_override persisted keys -> skeeto_cfg_override_settings.*
static_assert(kCfgOvIdMax == kCfgOverridePresetMax, "cfg preset id cap mismatch");
char g_cfgOvPresets[kCfgOvMaxPresets][kCfgOvIdMax]{};
int g_cfgOvPresetCount = 0;
int g_cfgOvPresetIdx = -1;
char g_cfgOvLines[kCfgOvMaxLines][kCfgOvLineMax]{};
int g_cfgOvLineCount = 0;
// g_cfgOvNeedScan / g_cfgOvLoaded -> skeeto_cfg_override_settings.*
static bool g_cfgOvApplying = false;
static int g_cfgOvApplyLogLeft = 8;
struct CfgOvTouch {
	char name[64];
	CvarValueSnapshot baseline;
};
static CfgOvTouch g_cfgOvTouched[kCfgOvMaxTracked]{};
int g_cfgOvTouchedCount = 0;
void CfgOvScanPresets();
bool CfgOvLoadCurrent();
void CfgOvApply(bool chapterEdge);
void CfgOvSelectPreset(const char* id);
bool CfgOvCycle(int delta, bool applyNow);
bool CfgOvSetById(const char* id, bool applyNow);
void CfgOvRestoreTouched();
static bool CfgOvSafeIdChar(char c) {
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')
		|| (c >= '0' && c <= '9') || c == '_' || c == '-';
}

static bool CfgOvLooksLikeCfgName(const char* leaf) {
	if (!leaf || _strnicmp(leaf, "skeeto_", 7) != 0) return false;
	const size_t len = strlen(leaf);
	if (len <= 11 || len >= (size_t)kCfgOvIdMax + 4) return false;
	if (_stricmp(leaf + len - 4, ".cfg") != 0) return false;
	for (size_t i = 0; i + 4 < len; ++i) {
		if (!CfgOvSafeIdChar(leaf[i])) return false;
	}
	return true;
}

static void CfgOvAddPresetLeaf(const char* leaf) {
	if (g_cfgOvPresetCount >= kCfgOvMaxPresets) return;
	if (!CfgOvLooksLikeCfgName(leaf)) return;
	char id[kCfgOvIdMax]{};
	const size_t stemLen = strlen(leaf) - 4;
	if (stemLen == 0 || stemLen >= sizeof(id)) return;
	memcpy(id, leaf, stemLen);
	id[stemLen] = 0;
	for (int i = 0; i < g_cfgOvPresetCount; ++i) {
		if (!_stricmp(g_cfgOvPresets[i], id)) return;
	}
	strncpy(g_cfgOvPresets[g_cfgOvPresetCount], id, sizeof(g_cfgOvPresets[0]) - 1);
	g_cfgOvPresets[g_cfgOvPresetCount][sizeof(g_cfgOvPresets[0]) - 1] = 0;
	++g_cfgOvPresetCount;
}

static int CfgOvPresetIndexOf(const char* id) {
	if (!id || !id[0]) return -1;
	for (int i = 0; i < g_cfgOvPresetCount; ++i) {
		if (!_stricmp(g_cfgOvPresets[i], id)) return i;
	}
	return -1;
}

void CfgOvSelectPreset(const char* id) {
	g_cfgOvLoaded = false;
	g_cfgOvLineCount = 0;
	if (!id || !id[0]) {
		g_cfgOverridePreset[0] = 0;
		g_cfgOvPresetIdx = -1;
		return;
	}
	strncpy(g_cfgOverridePreset, id, sizeof(g_cfgOverridePreset) - 1);
	g_cfgOverridePreset[sizeof(g_cfgOverridePreset) - 1] = 0;
	g_cfgOvPresetIdx = CfgOvPresetIndexOf(g_cfgOverridePreset);
}

static bool CfgOvDiskPath(char* out, size_t outN, const char* stem) {
	if (!out || outN < 8 || !stem || !stem[0] || !g_gameL4d2Dir[0]) return false;
	const int n = snprintf(out, outN, "%s\\cfg\\%s.cfg", g_gameL4d2Dir, stem);
	return n > 0 && (size_t)n < outN;
}

// Loose cfg/skeeto_*.cfg only — same path Host_Exec_f uses (exec <stem>).
void CfgOvScanPresets() {
	g_cfgOvPresetCount = 0;
	g_cfgOvPresetIdx = -1;
	g_cfgOvNeedScan = false;
	if (g_gameL4d2Dir[0]) {
		char pat[MAX_PATH]{};
		snprintf(pat, sizeof(pat), "%s\\cfg\\skeeto_*.cfg", g_gameL4d2Dir);
		WIN32_FIND_DATAA fd{};
		HANDLE h = FindFirstFileA(pat, &fd);
		if (h != INVALID_HANDLE_VALUE) {
			do {
				if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
				CfgOvAddPresetLeaf(fd.cFileName);
			} while (FindNextFileA(h, &fd) && g_cfgOvPresetCount < kCfgOvMaxPresets);
			FindClose(h);
		}
	}
	for (int i = 0; i + 1 < g_cfgOvPresetCount; ++i) {
		for (int j = i + 1; j < g_cfgOvPresetCount; ++j) {
			if (_stricmp(g_cfgOvPresets[j], g_cfgOvPresets[i]) < 0) {
				char tmp[kCfgOvIdMax]{};
				strncpy(tmp, g_cfgOvPresets[i], sizeof(tmp) - 1);
				strncpy(g_cfgOvPresets[i], g_cfgOvPresets[j], sizeof(g_cfgOvPresets[i]) - 1);
				strncpy(g_cfgOvPresets[j], tmp, sizeof(g_cfgOvPresets[j]) - 1);
			}
		}
	}
	int idx = CfgOvPresetIndexOf(g_cfgOverridePreset);
	if (idx < 0 && g_cfgOvPresetCount > 0)
		CfgOvSelectPreset(g_cfgOvPresets[0]);
	else if (idx >= 0)
		g_cfgOvPresetIdx = idx;
	else {
		g_cfgOverridePreset[0] = 0;
		g_cfgOvPresetIdx = -1;
	}
	g_cfgOvLoaded = false;
	g_cfgOvLineCount = 0;
	Log("cfg_override: scanned %d preset(s), current=%s",
		g_cfgOvPresetCount, g_cfgOverridePreset[0] ? g_cfgOverridePreset : "(none)");
}

// Menu preview only — raw file lines, no format filtering.
// On any open/read failure still mark loaded so the menu Paint path does not
// fopen every frame; Scan/SelectPreset clear g_cfgOvLoaded to retry.
bool CfgOvLoadCurrent() {
	g_cfgOvLineCount = 0;
	g_cfgOvLoaded = false;
	if (!g_cfgOverridePreset[0]) return false;
	char path[MAX_PATH]{};
	if (!CfgOvDiskPath(path, sizeof(path), g_cfgOverridePreset)) return false;
	FILE* f = fopen(path, "rb");
	if (!f) {
		g_cfgOvLoaded = true;
		Log("cfg_override: read failed %s", path);
		return false;
	}
	char* text = (char*)malloc(kCfgOvMaxFileBytes + 1);
	if (!text) {
		fclose(f);
		g_cfgOvLoaded = true;
		return false;
	}
	const size_t rd = fread(text, 1, kCfgOvMaxFileBytes, f);
	fclose(f);
	text[rd] = 0;
	char* body = text;
	int size = (int)rd;
	if (size >= 3 && (unsigned char)body[0] == 0xEF
		&& (unsigned char)body[1] == 0xBB && (unsigned char)body[2] == 0xBF) {
		body += 3;
		size -= 3;
	}
	int cursor = 0;
	while (cursor < size && g_cfgOvLineCount < kCfgOvMaxLines) {
		int lineStart = cursor;
		while (cursor < size && body[cursor] != '\n' && body[cursor] != '\r') ++cursor;
		const int lineLen = cursor - lineStart;
		if (cursor < size && body[cursor] == '\r') ++cursor;
		if (cursor < size && body[cursor] == '\n') ++cursor;
		if (lineLen <= 0) continue;
		const int copy = lineLen < (kCfgOvLineMax - 1) ? lineLen : (kCfgOvLineMax - 1);
		memcpy(g_cfgOvLines[g_cfgOvLineCount], body + lineStart, (size_t)copy);
		g_cfgOvLines[g_cfgOvLineCount][copy] = 0;
		++g_cfgOvLineCount;
	}
	free(text);
	g_cfgOvLoaded = true;
	Log("cfg_override: preview %s lines=%d", g_cfgOverridePreset, g_cfgOvLineCount);
	return true;
}

static void CfgOvUnlockExec() {
	static bool s_done = false;
	if (s_done || !g_cvar) return;
	// ClientCmd (vtable 7) ignores commands without FCVAR_CLIENTCMD_CAN_EXECUTE.
	// Console typing bypasses that filter — that is why manual `exec` worked.
	s_done = UnlockConCommand("exec", 0, kFCvarClientCmdCanExecute);
}

// ClientCmd("exec x") still filters each line inside the cfg the same way.
// autoexec / console typing do not. Unlock every first token so official cfg
// lines (l4n_cvar, aliases, plain cvars, ...) match console behavior.
static void CfgOvUnlockCommandsInFile(const char* path) {
	FILE* f = fopen(path, "rb");
	if (!f) return;
	char* text = (char*)malloc(kCfgOvMaxFileBytes + 1);
	if (!text) {
		fclose(f);
		return;
	}
	const size_t rd = fread(text, 1, kCfgOvMaxFileBytes, f);
	fclose(f);
	text[rd] = 0;
	char* body = text;
	int size = (int)rd;
	if (size >= 3 && (unsigned char)body[0] == 0xEF
		&& (unsigned char)body[1] == 0xBB && (unsigned char)body[2] == 0xBF) {
		body += 3;
		size -= 3;
	}
	int cursor = 0;
	while (cursor < size) {
		int lineStart = cursor;
		while (cursor < size && body[cursor] != '\n' && body[cursor] != '\r') ++cursor;
		const int lineLen = cursor - lineStart;
		if (cursor < size && body[cursor] == '\r') ++cursor;
		if (cursor < size && body[cursor] == '\n') ++cursor;
		if (lineLen <= 0 || lineLen >= 240) continue;
		char line[256]{};
		memcpy(line, body + lineStart, (size_t)lineLen);
		line[lineLen] = 0;
		char* p = line;
		while (*p == ' ' || *p == '\t') ++p;
		if (!*p || *p == '#' || (*p == '/' && p[1] == '/')) continue;
		char name[64]{};
		int ni = 0;
		while (*p && *p != ' ' && *p != '\t' && ni < (int)sizeof(name) - 1)
			name[ni++] = *p++;
		name[ni] = 0;
		if (name[0])
			UnlockConCommand(name, 0, kFCvarClientCmdCanExecute);
	}
	free(text);
}

void CfgOvRestoreTouched() {
	int restored = 0;
	int unavailable = 0;
	for (int i = 0; i < g_cfgOvTouchedCount; ++i) {
		const auto& touched = g_cfgOvTouched[i];
		void* var = CvarFind(touched.name);
		const bool confirmed = CvarRestoreNativeClientValue(var, touched.baseline) == CvarTextResult::Applied;
		if (confirmed) ++restored;
		else ++unavailable;
	}
	if (g_cfgOvTouchedCount && g_cfgOvApplyLogLeft > 0) {
		--g_cfgOvApplyLogLeft;
		Log("cfg_override: %d restored/already matched; %d restricted or not verified", restored, unavailable);
	}
	g_cfgOvTouchedCount = 0;
}

// Track ConVar writes inside a cfg so chapter-edge can undo leftovers the
// engine did not reset (same-chapter switching stays additive on purpose).
static bool CfgOvExtractCvarName(char* line, char* nameOut, size_t nameN) {
	if (!line || !nameOut || nameN < 2) return false;
	while (*line == ' ' || *line == '\t') ++line;
	if (!*line || *line == '#' || (*line == '/' && line[1] == '/')) return false;
	const char* name = line;
	char* tail = line;
	while (*tail && *tail != ' ' && *tail != '\t') ++tail;
	if (!*tail) return false;
	*tail++ = 0;
	while (*tail == ' ' || *tail == '\t') ++tail;
	if (!_stricmp(name, "skt_cvar") || !_stricmp(name, "skeeto_cvar")) {
		name = tail;
		while (*tail && *tail != ' ' && *tail != '\t') ++tail;
		if (!*tail) return false;
		*tail++ = 0;
		while (*tail == ' ' || *tail == '\t') ++tail;
	}
	if (!*tail || *tail == '#' || (*tail == '/' && tail[1] == '/')) return false;
	if (!name[0] || strlen(name) >= nameN) return false;
	strncpy(nameOut, name, nameN - 1);
	nameOut[nameN - 1] = 0;
	return true;
}

static void CfgOvNoteTouchesFromFile(const char* path) {
	FILE* f = fopen(path, "rb");
	if (!f) return;
	char* text = (char*)malloc(kCfgOvMaxFileBytes + 1);
	if (!text) {
		fclose(f);
		return;
	}
	const size_t rd = fread(text, 1, kCfgOvMaxFileBytes, f);
	fclose(f);
	text[rd] = 0;
	char* body = text;
	int size = (int)rd;
	if (size >= 3 && (unsigned char)body[0] == 0xEF
		&& (unsigned char)body[1] == 0xBB && (unsigned char)body[2] == 0xBF) {
		body += 3;
		size -= 3;
	}
	int cursor = 0;
	while (cursor < size && g_cfgOvTouchedCount < kCfgOvMaxTracked) {
		int lineStart = cursor;
		while (cursor < size && body[cursor] != '\n' && body[cursor] != '\r') ++cursor;
		const int lineLen = cursor - lineStart;
		if (cursor < size && body[cursor] == '\r') ++cursor;
		if (cursor < size && body[cursor] == '\n') ++cursor;
		if (lineLen <= 0 || lineLen >= 240) continue;
		char line[256]{};
		memcpy(line, body + lineStart, (size_t)lineLen);
		line[lineLen] = 0;
		char name[64]{};
		if (!CfgOvExtractCvarName(line, name, sizeof(name))) continue;
		bool exists = false;
		for (int i = 0; i < g_cfgOvTouchedCount; ++i) {
			if (!_stricmp(g_cfgOvTouched[i].name, name)) {
				exists = true;
				break;
			}
		}
		if (exists) continue;
		void* var = CvarFind(name);
		if (!var) continue;
		CfgOvTouch& t = g_cfgOvTouched[g_cfgOvTouchedCount];
		if (!CvarReadValueSnapshot(var, t.baseline)) continue;
		strcpy_s(t.name, name);
		++g_cfgOvTouchedCount;
	}
	free(text);
}

void CfgOvApply(bool chapterEdge) {
	if (!g_optCfgOverride || !SkeetoFeaturesOn()) return;
	if (g_cfgOvApplying) return;
	if (g_cfgOvNeedScan) CfgOvScanPresets();
	if (!g_cfgOverridePreset[0]) return;
	char path[MAX_PATH]{};
	if (!CfgOvDiskPath(path, sizeof(path), g_cfgOverridePreset)) return;
	if (GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES) {
		if (g_cfgOvApplyLogLeft > 0) {
			--g_cfgOvApplyLogLeft;
			Log("cfg_override: missing %s", path);
		}
		return;
	}
	// Optional: undo ConVars written by earlier presets this session before
	// chapter exec. Default off — cvars that naturally survive chapters stay.
	if (chapterEdge && g_optCfgOverrideRestore)
		CfgOvRestoreTouched();
	if (g_optCfgOverrideRestore)
		CfgOvNoteTouchesFromFile(path);
	CfgOvUnlockExec();
	CfgOvUnlockCommandsInFile(path);
	char cmd[96]{};
	snprintf(cmd, sizeof(cmd), "exec %s", g_cfgOverridePreset);
	g_cfgOvApplying = true;
	EngClientCmd(cmd);
	g_cfgOvApplying = false;
	if (g_cfgOvApplyLogLeft > 0) {
		--g_cfgOvApplyLogLeft;
		Log("cfg_override: %s chapter=%d restore=%d touched=%d",
			cmd, chapterEdge ? 1 : 0, g_optCfgOverrideRestore ? 1 : 0, g_cfgOvTouchedCount);
	}
}

bool CfgOvCycle(int delta, bool applyNow) {
	if (g_cfgOvNeedScan) CfgOvScanPresets();
	if (g_cfgOvPresetCount <= 0) return false;
	int idx = g_cfgOvPresetIdx;
	if (idx < 0) idx = 0;
	else {
		idx += (delta >= 0) ? 1 : -1;
		if (idx < 0) idx = g_cfgOvPresetCount - 1;
		if (idx >= g_cfgOvPresetCount) idx = 0;
	}
	CfgOvSelectPreset(g_cfgOvPresets[idx]);
	CfgOvLoadCurrent();
	if (applyNow) {
		g_optCfgOverride = true;
		CfgOvApply(false);
	}
	return true;
}

bool CfgOvSetById(const char* id, bool applyNow) {
	if (!id || !id[0]) return false;
	if (g_cfgOvNeedScan) CfgOvScanPresets();
	char stem[kCfgOvIdMax]{};
	strncpy(stem, id, sizeof(stem) - 1);
	stem[sizeof(stem) - 1] = 0;
	size_t n = strlen(stem);
	if (n > 4 && !_stricmp(stem + n - 4, ".cfg"))
		stem[n - 4] = 0;
	int idx = CfgOvPresetIndexOf(stem);
	if (idx < 0) return false;
	CfgOvSelectPreset(g_cfgOvPresets[idx]);
	CfgOvLoadCurrent();
	if (applyNow) {
		g_optCfgOverride = true;
		CfgOvApply(false);
	}
	return true;
}
