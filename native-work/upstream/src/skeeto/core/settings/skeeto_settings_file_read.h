#pragma once

#include <cstdio>

// One settings load. Early module parsers may consume a line before duplicate filtering.
class SettingsFileRead {
public:
	SettingsFileRead() = default;
	~SettingsFileRead();
	SettingsFileRead(const SettingsFileRead&) = delete;
	SettingsFileRead& operator=(const SettingsFileRead&) = delete;

	bool Open(const char* path);
	bool IsOpen() const { return stream_ != nullptr; }
	void Close();
	char* Next();
	bool IsDuplicate();
	bool SkippedDuplicates() const { return skippedDuplicates_; }

private:
	FILE* stream_ = nullptr;
	char line_[192]{};
	char seenKeys_[160][40]{};
	int seenCount_ = 0;
	bool skippedDuplicates_ = false;
};
