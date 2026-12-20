#pragma once

class IFileSystem;

// Low-level filesystem operations for owners that need GAME search-path
// controls or must keep the GAME and Win32 reads distinct.
IFileSystem* FsGet();
bool FsReadGAME(const char* relPath, char** outBuf, int* outLen,
    unsigned int maxBytes = 8u * 1024u * 1024u);
bool ReadWholeFileDisk(const char* path, char** outBuf, int* outLen,
    unsigned int maxBytes = 8u * 1024u * 1024u);
