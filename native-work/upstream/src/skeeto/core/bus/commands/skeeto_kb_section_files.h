#pragma once

// Edit-keys list section (scripts/kb_act.lst) through a Skeeto-owned head GAME
// search path. Fs*: game thread only, called on state edges (engine filesystem).
// ReadOriginal: 1 ok (caller free()), 0 retry later, -1 permanent (UTF-16 source or
// a Skeeto section already present). KbActFile*: Win32 only, for the worker thread.
int FsKbActReadOriginal(const char* ownDir, char** outBuf, int* outLen);
bool FsKbActSectionPresent(const char* ownDir);
bool FsKbActSectionAtHead(const char* ownDir);
bool FsKbActVerify(const char* expected, int len);
void FsKbActAddPath(const char* ownDir);
void FsKbActRemovePath(const char* ownDir);
bool KbActFileExists(const char* ownDir);
int KbActFileSync(const char* ownDir, const char* data, int len); // 2 unchanged, 1 written, 0 fail
void KbActFileDelete(const char* ownDir);
