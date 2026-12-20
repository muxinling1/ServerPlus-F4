#pragma once
#include <cstddef>

// Read a game-relative file via IFileSystem GAME (loose or addon VPK).
// Caller must free(*outData). Returns false on miss.
bool DlcReadGameBinary(const char* gameLeft4Dead2Dir, const char* relPath, void** outData, int* outSize);

// Same as DlcReadGameBinary with an explicit upper bound. Background media uses
// a larger one-shot limit than small feedback JSON/assets. Call only from the
// game/Paint thread because the Source filesystem interface is not worker-safe.
bool DlcReadGameBinaryLimited(const char* gameLeft4Dead2Dir, const char* relPath,
	void** outData, int* outSize, unsigned int maxBytes);

// True if Open(relPath, "rb", "GAME") succeeds (loose or VPK). No glob.
bool DlcGameFileExists(const char* relPath);

// Enumerate filenames matching glob via IFileSystem FindFirst (loose + VPK).
// Filename only (e.g. "foo.vmt"). Do not call during map load / per-frame.
int DlcForEachGameGlob(const char* glob, void (*fn)(const char* filename, void* ctx), void* ctx);

// Same as DlcForEachGameGlob, with an explicit upper bound. Use this for
// engine-startup registration paths so an unexpected asset pack cannot turn a
// precise prefix glob into unbounded work.
int DlcForEachGameGlobLimited(const char* glob, int maxFiles,
	void (*fn)(const char* filename, void* ctx), void* ctx);

// Paint-owned incremental GAME enumeration, including mounted addon VPKs.
// Pump visits at most entryBudget entries; 0=more, 1=end, 2=4096-entry limit.
struct DlcGameGlobScan;
DlcGameGlobScan* DlcGameGlobScanBegin(const char* glob);
int DlcGameGlobScanPump(DlcGameGlobScan* scan, int entryBudget,
	void (*fn)(const char* filename, void* ctx), void* ctx);
void DlcGameGlobScanCancel(DlcGameGlobScan* scan);
void DlcGameGlobScanAbandon(DlcGameGlobScan* scan);

// Incrementally stream one GAME/VPK file into Skeeto's private LocalAppData
// cache without a whole-file allocation or a long single-Paint copy. The cache
// key uses normalized path, size and Source file time. Game thread only.
struct DlcCacheExtract;
DlcCacheExtract* DlcCacheExtractBegin(const char* relPath, const wchar_t* extension,
	unsigned int maxBytes);
// 1=ready and outPath filled, 0=more bounded work remains, -1=failed.
int DlcCacheExtractPump(DlcCacheExtract* extract, unsigned int byteBudget,
	wchar_t* outPath, size_t outCount);
void DlcCacheExtractCancel(DlcCacheExtract* extract);
// Process/worker teardown fallback: releases Win32/heap state without calling
// Source IFileSystem from the wrong thread. The engine owns the abandoned file
// handle and will reclaim it during process teardown.
void DlcCacheExtractAbandon(DlcCacheExtract* extract);
