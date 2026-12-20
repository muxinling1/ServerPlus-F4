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
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include "bus/commands/skeeto_kb_section_files.h"
#include "platform/skeeto_game_files_internal.h"
#include "shared/skeeto_filesystem.h"

// -----------------------------------------------------------------------------
// Keyboard options "Edit keys" list (scripts/kb_act.lst): Skeeto section.
// No hook: a generated kb_act.lst lives in a Skeeto-owned loose directory that is
// added as the head GAME search path at runtime (never persisted).
// Split by thread: the engine-filesystem helpers below run on the game thread
// (only on state edges); the Win32 file writes/deletes run on the existing worker
// thread (KbActFile*), so Paint never touches the disk directly.
// -----------------------------------------------------------------------------
static const char kKbActRel[] = "scripts/kb_act.lst";
static const char kKbActMarker[] = "\"blank\"\t\t\"Skeeto\"";

static void KbActPathNorm(const char* in, char* out, int outN) {
	int o = 0;
	for (const char* p = in; p && *p && o < outN - 1; ++p) {
		char c = *p;
		if (c == '\\') c = '/';
		if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
		out[o++] = c;
	}
	while (o > 0 && out[o - 1] == '/') --o;
	out[o] = 0;
}

bool FsKbActSectionPresent(const char* ownDir) {
	IFileSystem* fs = FsGet();
	if (!fs || !ownDir || !ownDir[0]) return false;
	static char s_paths[8192];
	s_paths[0] = 0;
	fs->GetSearchPath("GAME", false, s_paths, (int)sizeof(s_paths));
	s_paths[sizeof(s_paths) - 1] = 0;
	char want[MAX_PATH]{};
	KbActPathNorm(ownDir, want, MAX_PATH);
	if (!want[0]) return false;
	char one[MAX_PATH]{};
	const char* p = s_paths;
	while (*p) {
		const char* e = strchr(p, ';');
		const size_t n = e ? (size_t)(e - p) : strlen(p);
		if (n > 0 && n < MAX_PATH) {
			char raw[MAX_PATH]{};
			memcpy(raw, p, n);
			raw[n] = 0;
			KbActPathNorm(raw, one, MAX_PATH);
			if (!strcmp(one, want)) return true;
		}
		if (!e) break;
		p = e + 1;
	}
	return false;
}

bool FsKbActSectionAtHead(const char* ownDir) {
	IFileSystem* fs = FsGet();
	if (!fs || !ownDir || !ownDir[0]) return false;
	char paths[MAX_PATH + 1]{};
	// Include pack paths: a later addon may precede our still-present loose path.
	fs->GetSearchPath("GAME", true, paths, static_cast<int>(sizeof(paths)));
	paths[sizeof(paths) - 1] = 0;
	const char* end = strchr(paths, ';');
	const size_t firstLen = end ? static_cast<size_t>(end - paths) : strlen(paths);
	if (!firstLen || firstLen >= MAX_PATH) return false;
	char first[MAX_PATH]{}, want[MAX_PATH]{};
	memcpy(first, paths, firstLen);
	char normalized[MAX_PATH]{};
	KbActPathNorm(first, normalized, MAX_PATH);
	KbActPathNorm(ownDir, want, MAX_PATH);
	return want[0] && !strcmp(normalized, want);
}

void FsKbActAddPath(const char* ownDir) {
	IFileSystem* fs = FsGet();
	if (fs && ownDir && ownDir[0]) {
		// Existing entries can be deduplicated without moving to the requested head.
		// Called only on state edges; detach our own path before restoring priority.
		fs->RemoveSearchPath(ownDir, "GAME");
		fs->AddSearchPath(ownDir, "GAME", PATH_ADD_TO_HEAD, 0);
	}
}

void FsKbActRemovePath(const char* ownDir) {
	IFileSystem* fs = FsGet();
	if (fs && ownDir && ownDir[0]) fs->RemoveSearchPath(ownDir, "GAME");
}

int FsKbActReadOriginal(const char* ownDir, char** outBuf, int* outLen) {
	*outBuf = nullptr;
	*outLen = 0;
	if (!FsGet() || !ownDir || !ownDir[0]) return 0;
	// Never read our own generated file back as the "original" list. Open/Read
	// (not ReadFile) so a ReadFile detour (Left 4 Neko) does not inject here.
	FsKbActRemovePath(ownDir);
	char* orig = nullptr;
	int origLen = 0;
	// Match GameUI's null path ID. Require a complete read before composing.
	IFileSystem* fs = FsGet();
	FileHandle_t file = fs->Open(kKbActRel, "rb", nullptr);
	if (!file || file == SKEETO_FS_INVALID_HANDLE) return 0;
	const unsigned size = fs->Size(file);
	if (!size || size > 256u * 1024u) { fs->Close(file); return 0; }
	orig = static_cast<char*>(malloc(size + 1));
	if (!orig) { fs->Close(file); return 0; }
	origLen = fs->Read(orig, static_cast<int>(size), file);
	fs->Close(file);
	if (origLen != static_cast<int>(size)) { free(orig); return 0; }
	orig[origLen] = 0;
	const unsigned char* ub = (const unsigned char*)orig;
	if (origLen >= 2 && ((ub[0] == 0xFF && ub[1] == 0xFE) || (ub[0] == 0xFE && ub[1] == 0xFF))) {
		free(orig);
		return -1; // UTF-16 list: do not mix encodings
	}
	if (strstr(orig, kKbActMarker)) {
		free(orig);
		return -1; // some other copy already carries a Skeeto section
	}
	*outBuf = orig;
	*outLen = origLen;
	return 1;
}

bool FsKbActVerify(const char* expected, int len) {
	IFileSystem* fs = FsGet();
	if (!fs || !expected || len <= 0) return false;
	FileHandle_t file = fs->Open(kKbActRel, "rb", nullptr);
	if (!file || file == SKEETO_FS_INVALID_HANDLE) return false;
	char prefix[256];
	const int count = len < static_cast<int>(sizeof(prefix)) ? len : static_cast<int>(sizeof(prefix));
	const bool sameSize = fs->Size(file) == static_cast<unsigned>(len);
	const int read = sameSize ? fs->Read(prefix, count, file) : 0;
	fs->Close(file);
	return sameSize && read == count && !memcmp(prefix, expected, count);
}

// ---- worker thread (Win32 only) ----------------------------------------------
static void KbActFilePaths(const char* ownDir, char* scripts, char* file, char* tmp) {
	snprintf(scripts, MAX_PATH, "%s\\scripts", ownDir);
	snprintf(file, MAX_PATH, "%s\\kb_act.lst", scripts);
	snprintf(tmp, MAX_PATH, "%s\\kb_act.lst.tmp", scripts);
}

bool KbActFileExists(const char* ownDir) {
	if (!ownDir || !ownDir[0]) return false;
	char scripts[MAX_PATH]{}, file[MAX_PATH]{}, tmp[MAX_PATH]{};
	KbActFilePaths(ownDir, scripts, file, tmp);
	return GetFileAttributesA(file) != INVALID_FILE_ATTRIBUTES
		|| GetFileAttributesA(ownDir) != INVALID_FILE_ATTRIBUTES;
}

int KbActFileSync(const char* ownDir, const char* data, int len) {
	if (!ownDir || !ownDir[0] || !data || len <= 0) return 0;
	char scripts[MAX_PATH]{}, file[MAX_PATH]{}, tmp[MAX_PATH]{};
	KbActFilePaths(ownDir, scripts, file, tmp);
	// Same bytes already on disk: no write at all (the common startup case).
	{
		HANDLE h = CreateFileA(file, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
			nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
		if (h != INVALID_HANDLE_VALUE) {
			bool same = false;
			LARGE_INTEGER sz{};
			if (GetFileSizeEx(h, &sz) && sz.QuadPart == len) {
				static char s_cur[65536];
				DWORD rd = 0;
				if (len <= (int)sizeof(s_cur) && ::ReadFile(h, s_cur, (DWORD)len, &rd, nullptr) && (int)rd == len)
					same = memcmp(s_cur, data, (size_t)len) == 0;
			}
			CloseHandle(h);
			if (same) return 2;
		}
	}
	CreateDirectoryA(ownDir, nullptr);
	CreateDirectoryA(scripts, nullptr);
	FILE* f = fopen(tmp, "wb");
	if (!f) return 0;
	bool ok = fwrite(data, 1, (size_t)len, f) == (size_t)len;
	if (fclose(f) != 0) ok = false;
	if (!ok || !MoveFileExA(tmp, file, MOVEFILE_REPLACE_EXISTING)) {
		DeleteFileA(tmp);
		return 0;
	}
	return 1;
}

void KbActFileDelete(const char* ownDir) {
	if (!ownDir || !ownDir[0]) return;
	char scripts[MAX_PATH]{}, file[MAX_PATH]{}, tmp[MAX_PATH]{};
	KbActFilePaths(ownDir, scripts, file, tmp);
	DeleteFileA(file);
	DeleteFileA(tmp);
	RemoveDirectoryA(scripts); // only succeeds when empty
	RemoveDirectoryA(ownDir);
}
