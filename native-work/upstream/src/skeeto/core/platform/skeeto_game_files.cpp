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
#include <new>
#include "platform/skeeto_game_files.h"
#include "platform/skeeto_game_files_internal.h"
#include "shared/skeeto_filesystem.h"

using CreateInterfaceFn = void* (*)(const char*, int*);

static IFileSystem* g_fs = nullptr;

static void* GetIface(const char* mod, const char* name) {
	HMODULE h = GetModuleHandleA(mod);
	if (!h) h = LoadLibraryA(mod);
	if (!h) return nullptr;
	auto fn = (CreateInterfaceFn)GetProcAddress(h, "CreateInterface");
	return fn ? fn(name, nullptr) : nullptr;
}

IFileSystem* FsGet() {
	if (!g_fs)
		g_fs = (IFileSystem*)GetIface("filesystem_stdio.dll", "VFileSystem018");
	return g_fs;
}

// Necola InGameMenu::LoadConfigOptions: Open / Read / Close on path ID GAME.
bool FsReadGAME(const char* relPath, char** outBuf, int* outLen,
	unsigned int maxBytes) {
	*outBuf = nullptr;
	*outLen = 0;
	IFileSystem* fs = FsGet();
	if (!fs || !relPath || !relPath[0]) return false;
	FileHandle_t f = fs->Open(relPath, "rb", "GAME");
	if (!f || f == SKEETO_FS_INVALID_HANDLE) return false;
	unsigned sz = fs->Size(f);
	if (sz == 0 || sz > maxBytes || sz > 0x7fffffffu) {
		fs->Close(f);
		return false;
	}
	char* buf = (char*)malloc(sz + 1);
	if (!buf) {
		fs->Close(f);
		return false;
	}
	int rd = fs->Read(buf, (int)sz, f);
	fs->Close(f);
	if (rd <= 0) {
		free(buf);
		return false;
	}
	buf[rd] = 0;
	*outBuf = buf;
	*outLen = rd;
	return true;
}

bool ReadWholeFileDisk(const char* path, char** outBuf, int* outLen,
	unsigned int maxBytes) {

	HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
	if (h == INVALID_HANDLE_VALUE) return false;
	DWORD sz = GetFileSize(h, nullptr);
	if (sz == INVALID_FILE_SIZE || sz == 0 || sz > maxBytes || sz > 0x7fffffffu) {
		CloseHandle(h);
		return false;
	}
	char* buf = (char*)malloc(sz + 1);
	if (!buf) { CloseHandle(h); return false; }
	DWORD rd = 0;
	if (!ReadFile(h, buf, sz, &rd, nullptr) || rd != sz) {
		free(buf);
		CloseHandle(h);
		return false;
	}
	CloseHandle(h);
	buf[sz] = 0;
	*outBuf = buf;
	*outLen = (int)sz;
	return true;
}

bool DlcReadGameBinary(const char* gameLeft4Dead2Dir, const char* relPath, void** outData, int* outSize) {
	return DlcReadGameBinaryLimited(gameLeft4Dead2Dir, relPath, outData, outSize,
		8u * 1024u * 1024u);
}

bool DlcReadGameBinaryLimited(const char* gameLeft4Dead2Dir, const char* relPath,
	void** outData, int* outSize, unsigned int maxBytes) {
	*outData = nullptr;
	*outSize = 0;
	if (!relPath || !relPath[0] || maxBytes == 0 || maxBytes > 0x7fffffffu) return false;

	char norm[260]{};
	strncpy(norm, relPath, sizeof(norm) - 1);
	for (char* c = norm; *c; ++c)
		if (*c == '\\') *c = '/';
	while (norm[0] == '/')
		memmove(norm, norm + 1, strlen(norm));

	char* buf = nullptr;
	int len = 0;
	if (FsReadGAME(norm, &buf, &len, maxBytes) && buf && len > 0) {
		*outData = buf;
		*outSize = len;
		return true;
	}

	if (gameLeft4Dead2Dir && gameLeft4Dead2Dir[0]) {
		char disk[MAX_PATH]{};
		snprintf(disk, sizeof(disk), "%s\\%s", gameLeft4Dead2Dir, norm);
		for (char* c = disk; *c; ++c)
			if (*c == '/') *c = '\\';
		if (ReadWholeFileDisk(disk, &buf, &len, maxBytes) && buf && len > 0) {
			*outData = buf;
			*outSize = len;
			return true;
		}
	}
	return false;
}

bool DlcGameFileExists(const char* relPath) {
	if (!relPath || !relPath[0]) return false;
	IFileSystem* fs = FsGet();
	if (!fs) return false;
	FileHandle_t f = fs->Open(relPath, "rb", "GAME");
	if (!f || f == SKEETO_FS_INVALID_HANDLE) return false;
	fs->Close(f);
	return true;
}

int DlcForEachGameGlob(const char* glob, void (*fn)(const char* filename, void* ctx), void* ctx) {
	if (!glob || !glob[0] || !fn) return 0;
	IFileSystem* fs = FsGet();
	if (!fs) return 0;
	// FindFirstEx GAME matches the style JSON scan. Caller must not use this
	// during map load / per-frame — xhair list refresh is menu-key only.
	FileFindHandle_t handle{};
	const char* name = fs->FindFirstEx(glob, "GAME", &handle);
	if (!name) return 0;
	int n = 0;
	while (name) {
		if (!fs->FindIsDirectory(handle) && name[0] && name[0] != '.') {
			fn(name, ctx);
			++n;
		}
		name = fs->FindNext(handle);
	}
	fs->FindClose(handle);
	return n;
}

int DlcForEachGameGlobLimited(const char* glob, int maxFiles,
	void (*fn)(const char* filename, void* ctx), void* ctx) {
	if (!glob || !glob[0] || !fn || maxFiles <= 0) return 0;
	IFileSystem* fs = FsGet();
	if (!fs) return 0;
	FileFindHandle_t handle{};
	const char* name = fs->FindFirstEx(glob, "GAME", &handle);
	if (!name) return 0;
	int n = 0;
	while (name && n < maxFiles) {
		if (!fs->FindIsDirectory(handle) && name[0] && name[0] != '.') {
			fn(name, ctx);
			++n;
		}
		if (n >= maxFiles) break;
		name = fs->FindNext(handle);
	}
	fs->FindClose(handle);
	return n;
}

struct DlcGameGlobScan {
	IFileSystem* fs = nullptr;
	FileFindHandle_t handle{};
	char current[260]{};
	int visited = 0;
	bool open = false;
};

void DlcGameGlobScanCancel(DlcGameGlobScan* scan) {
	if (!scan) return;
	if (scan->open && scan->fs) scan->fs->FindClose(scan->handle);
	delete scan;
}

void DlcGameGlobScanAbandon(DlcGameGlobScan* scan) {
	if (!scan) return;
	scan->open = false;
	DlcGameGlobScanCancel(scan);
}

DlcGameGlobScan* DlcGameGlobScanBegin(const char* glob) {
	if (!glob || !glob[0]) return nullptr;
	IFileSystem* fs = FsGet();
	if (!fs) return nullptr;
	DlcGameGlobScan* scan = new(std::nothrow) DlcGameGlobScan();
	if (!scan) return nullptr;
	scan->fs = fs;
	const char* name = fs->FindFirstEx(glob, "GAME", &scan->handle);
	if (name) {
		scan->open = true;
		strncpy_s(scan->current, name, _TRUNCATE);
	}
	return scan;
}

int DlcGameGlobScanPump(DlcGameGlobScan* scan, int entryBudget,
	void (*fn)(const char* filename, void* ctx), void* ctx) {
	if (!scan || !fn || entryBudget < 1) return -1;
	if (entryBudget > 64) entryBudget = 64;
	for (int entry = 0; entry < entryBudget && scan->current[0]; ++entry) {
		if (scan->visited >= 4096) return 2;
		++scan->visited;
		if (!scan->fs->FindIsDirectory(scan->handle)) fn(scan->current, ctx);
		const char* next = scan->fs->FindNext(scan->handle);
		scan->current[0] = 0;
		if (next) strncpy_s(scan->current, next, _TRUNCATE);
	}
	return scan->current[0] ? 0 : 1;
}

struct DlcCacheExtract {
	IFileSystem* fs = nullptr;
	FileHandle_t source = nullptr;
	HANDLE dest = INVALID_HANDLE_VALUE;
	unsigned char* buffer = nullptr;
	unsigned int size = 0;
	unsigned int copied = 0;
	wchar_t finalPath[520]{};
	wchar_t tempPath[520]{};
	bool tempActive = false;
	bool ready = false;
	bool failed = false;
};

void DlcCacheExtractCancel(DlcCacheExtract* extract) {
	if (!extract) return;
	if (extract->source && extract->fs) extract->fs->Close(extract->source);
	if (extract->dest != INVALID_HANDLE_VALUE) CloseHandle(extract->dest);
	free(extract->buffer);
	if (extract->tempActive && extract->tempPath[0]) DeleteFileW(extract->tempPath);
	delete extract;
}

void DlcCacheExtractAbandon(DlcCacheExtract* extract) {
	if (!extract) return;
	// Never cross threads into VFileSystem018 during shutdown. The source handle
	// is intentionally left to engine/process teardown; all Skeeto-owned state is
	// still released and an incomplete private temp file is removed.
	extract->source = nullptr;
	extract->fs = nullptr;
	DlcCacheExtractCancel(extract);
}

DlcCacheExtract* DlcCacheExtractBegin(const char* relPath, const wchar_t* extension,
	unsigned int maxBytes) {
	if (!relPath || !relPath[0] || !extension || extension[0] != L'.' || !maxBytes)
		return nullptr;
	char norm[260]{};
	strncpy(norm, relPath, sizeof(norm) - 1);
	for (char* c = norm; *c; ++c) if (*c == '\\') *c = '/';
	while (norm[0] == '/') memmove(norm, norm + 1, strlen(norm));
	IFileSystem* fs = FsGet();
	if (!fs) return nullptr;
	FileHandle_t source = fs->Open(norm, "rb", "GAME");
	if (!source || source == SKEETO_FS_INVALID_HANDLE) return nullptr;
	const unsigned int size = fs->Size(source);
	const long fileTime = fs->GetFileTime(norm, "GAME");
	if (!size || size > maxBytes) {
		fs->Close(source);
		return nullptr;
	}
	DlcCacheExtract* extract = new(std::nothrow) DlcCacheExtract();
	if (!extract) { fs->Close(source); return nullptr; }
	extract->fs = fs;
	extract->source = source;
	extract->size = size;
	unsigned long long hash = 1469598103934665603ull;
	for (const unsigned char* p = (const unsigned char*)norm; *p; ++p) {
		hash ^= *p;
		hash *= 1099511628211ull;
	}
	for (int shift = 0; shift < 32; shift += 8) {
		hash ^= (unsigned char)(size >> shift);
		hash *= 1099511628211ull;
		hash ^= (unsigned char)((unsigned long)fileTime >> shift);
		hash *= 1099511628211ull;
	}
	wchar_t local[MAX_PATH]{};
	if (SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, SHGFP_TYPE_CURRENT, local) != S_OK) {
		DlcCacheExtractCancel(extract);
		return nullptr;
	}
	wchar_t dir[MAX_PATH]{};
	_snwprintf(dir, MAX_PATH - 1, L"%s\\Skeeto", local);
	dir[MAX_PATH - 1] = 0;
	CreateDirectoryW(dir, nullptr);
	_snwprintf(dir, MAX_PATH - 1, L"%s\\Skeeto\\background_cache", local);
	dir[MAX_PATH - 1] = 0;
	CreateDirectoryW(dir, nullptr);
	_snwprintf(extract->finalPath, sizeof(extract->finalPath) / sizeof(extract->finalPath[0]) - 1,
		L"%s\\%016llx%s", dir, hash, extension);
	extract->finalPath[sizeof(extract->finalPath) / sizeof(extract->finalPath[0]) - 1] = 0;
	WIN32_FILE_ATTRIBUTE_DATA ad{};
	if (GetFileAttributesExW(extract->finalPath, GetFileExInfoStandard, &ad)
		&& ad.nFileSizeHigh == 0 && ad.nFileSizeLow == size) {
		fs->Close(source);
		extract->source = nullptr;
		extract->ready = true;
		return extract;
	}
	_snwprintf(extract->tempPath, sizeof(extract->tempPath) / sizeof(extract->tempPath[0]) - 1,
		L"%s.tmp", extract->finalPath);
	extract->tempPath[sizeof(extract->tempPath) / sizeof(extract->tempPath[0]) - 1] = 0;
	extract->dest = CreateFileW(extract->tempPath, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
		FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
	if (extract->dest == INVALID_HANDLE_VALUE) {
		DlcCacheExtractCancel(extract);
		return nullptr;
	}
	extract->tempActive = true;
	extract->buffer = (unsigned char*)malloc(1024u * 1024u);
	if (!extract->buffer) {
		DlcCacheExtractCancel(extract);
		return nullptr;
	}
	return extract;
}

int DlcCacheExtractPump(DlcCacheExtract* extract, unsigned int byteBudget,
	wchar_t* outPath, size_t outCount) {
	if (!extract || !outPath || outCount < 2) return -1;
	outPath[0] = 0;
	if (extract->failed) return -1;
	if (extract->ready) {
		wcsncpy(outPath, extract->finalPath, outCount - 1);
		outPath[outCount - 1] = 0;
		return 1;
	}
	if (byteBudget < 64u * 1024u) byteBudget = 64u * 1024u;
	if (byteBudget > 1024u * 1024u) byteBudget = 1024u * 1024u;
	unsigned int spent = 0;
	while (extract->copied < extract->size && spent < byteBudget) {
		unsigned int want = extract->size - extract->copied;
		if (want > byteBudget - spent) want = byteBudget - spent;
		if (want > 1024u * 1024u) want = 1024u * 1024u;
		const int got = extract->fs->Read(extract->buffer, (int)want, extract->source);
		DWORD wrote = 0;
		const bool ok = got == (int)want
			&& WriteFile(extract->dest, extract->buffer, want, &wrote, nullptr) && wrote == want;
		if (!ok) { extract->failed = true; return -1; }
		extract->copied += want;
		spent += want;
	}
	if (extract->copied < extract->size) return 0;
	extract->fs->Close(extract->source);
	extract->source = nullptr;
	bool ok = FlushFileBuffers(extract->dest) != FALSE;
	CloseHandle(extract->dest);
	extract->dest = INVALID_HANDLE_VALUE;
	if (ok) ok = MoveFileExW(extract->tempPath, extract->finalPath,
		MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != FALSE;
	if (!ok) {
		extract->failed = true;
		return -1;
	}
	extract->tempActive = false;
	extract->ready = true;
	wcsncpy(outPath, extract->finalPath, outCount - 1);
	outPath[outCount - 1] = 0;
	return 1;
}
