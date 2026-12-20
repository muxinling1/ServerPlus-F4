#pragma once

#include <Windows.h>
#include <cstdio>

// Owns the pending stream for one settings save. Call WritePreservedNotes and
// Commit only after Stream succeeds. Until Commit, the original is untouched.
class SettingsFileSave {
public:
	explicit SettingsFileSave(const char* path);
	~SettingsFileSave();

	SettingsFileSave(const SettingsFileSave&) = delete;
	SettingsFileSave& operator=(const SettingsFileSave&) = delete;

	FILE* Stream() const { return stream_; }
	void WritePreservedNotes() const;
	bool Commit();

private:
	char path_[MAX_PATH]{};
	char pending_[MAX_PATH]{};
	char notes_[4096]{};
	FILE* stream_ = nullptr;
};
