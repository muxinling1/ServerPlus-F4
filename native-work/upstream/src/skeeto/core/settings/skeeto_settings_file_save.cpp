#include "settings/skeeto_settings_file_save.h"
#include "settings/skeeto_settings_save_schedule.h"

#include "shared/skeeto_runtime.h"

#include <cstring>
#include <memory>

static bool g_deferredSavePending = false;
static DWORD g_deferredSaveAt = 0;

void RequestDeferredSettingsSave(std::uint32_t deadline) {
	g_deferredSavePending = true;
	g_deferredSaveAt = deadline;
}

bool ConsumeDeferredSettingsSaveIfDue() {
	if (!g_deferredSavePending) return false;
	if ((LONG)(GetTickCount() - g_deferredSaveAt) < 0) return false;
	g_deferredSavePending = false;
	return true;
}

SettingsFileSave::SettingsFileSave(const char* path) {
	char staleBackup[MAX_PATH]{};
	if (snprintf(pending_, sizeof(pending_), "%s.tmp", path) >= (int)sizeof(pending_)) {
		Log("settings: path too long for safe save");
		return;
	}
	strcpy_s(path_, path);
	if (snprintf(staleBackup, sizeof(staleBackup), "%s.before-key-cleanup.bak", path) < (int)sizeof(staleBackup))
		DeleteFileA(staleBackup);
	const DWORD originalAttrs = GetFileAttributesA(path);
	const bool hadFile = originalAttrs != INVALID_FILE_ATTRIBUTES;
	const DWORD originalError = hadFile ? ERROR_SUCCESS : GetLastError();
	if ((!hadFile && originalError != ERROR_FILE_NOT_FOUND
		&& originalError != ERROR_PATH_NOT_FOUND)
		|| (hadFile && (originalAttrs & FILE_ATTRIBUTE_DIRECTORY))) {
		Log("settings: cannot inspect original; save cancelled (%s)", path);
		return;
	}
	{
		const std::unique_ptr<FILE, decltype(&fclose)> old(fopen(path, "r"), fclose);
		if (hadFile && !old) {
			Log("settings: cannot read original; save cancelled (%s)", path);
			return;
		}
		if (old) {
			char line[192]{};
			size_t used = 0;
			while (fgets(line, sizeof(line), old.get())) {
				// Retain user notes; unknown assignments have no effect in this build
				// and must not be copied into the canonical settings file.
				const char* p = line;
				while (*p == ' ' || *p == '\t') ++p;
				if (*p != '#' && *p != ';' && !(p[0] == '/' && p[1] == '/')) continue;
				size_t n = strlen(line);
				if (used + n + 1 >= sizeof(notes_)) break;
				memcpy(notes_ + used, line, n);
				used += n;
				notes_[used] = 0;
			}
			const bool readFailed = ferror(old.get()) != 0;
			if (readFailed) {
				Log("settings: original read failed; save cancelled (%s)", path);
				return;
			}
		}
	}
	stream_ = fopen(pending_, "w");
	if (!stream_) {
		Log("settings: save failed (%s)", path);
		return;
	}
}

SettingsFileSave::~SettingsFileSave() {
	if (!stream_) return;
	fclose(stream_);
	DeleteFileA(pending_);
}

void SettingsFileSave::WritePreservedNotes() const {
	if (notes_[0])
		fputs(notes_, stream_);
}

bool SettingsFileSave::Commit() {
	const bool writeFailed = ferror(stream_) != 0;
	const int closeResult = fclose(stream_);
	stream_ = nullptr;
	if (closeResult == 0 && !writeFailed
		&& MoveFileExA(pending_, path_, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
		return true;
	}

	DeleteFileA(pending_);
	Log("settings: atomic save failed; original kept (%s)", path_);
	return false;
}
