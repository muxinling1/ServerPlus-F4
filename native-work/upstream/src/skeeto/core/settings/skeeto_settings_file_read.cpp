#include "settings/skeeto_settings_file_read.h"

#include <cstring>

SettingsFileRead::~SettingsFileRead() {
	Close();
}

bool SettingsFileRead::Open(const char* path) {
	Close();
	stream_ = fopen(path, "r");
	seenCount_ = 0;
	skippedDuplicates_ = false;
	return IsOpen();
}

void SettingsFileRead::Close() {
	if (stream_) {
		fclose(stream_);
		stream_ = nullptr;
	}
}

char* SettingsFileRead::Next() {
	while (fgets(line_, sizeof(line_), stream_)) {
		if (line_[0] == '#' || line_[0] == ';' || line_[0] == '\n' || line_[0] == '\r')
			continue;
		return line_;
	}
	return nullptr;
}

bool SettingsFileRead::IsDuplicate() {
	const char* equal = strchr(line_, '=');
	if (!equal || equal == line_) return false;

	// Retain the legacy first-occurrence filter for the first 160 keys.
	// Keys are compared case-insensitively on at most their first 39 bytes.
	const auto length = static_cast<std::size_t>(equal - line_);
	char key[sizeof(seenKeys_[0])]{};
	const auto capacity = sizeof(key) - 1;
	memcpy(key, line_, length < capacity ? length : capacity);
	for (int i = 0; i < seenCount_; ++i) {
		if (!_stricmp(seenKeys_[i], key)) {
			skippedDuplicates_ = true;
			return true;
		}
	}
	if (seenCount_ < static_cast<int>(sizeof(seenKeys_) / sizeof(seenKeys_[0])))
		memcpy(seenKeys_[seenCount_++], key, sizeof(key));
	return false;
}
