#pragma once
#include <cstdlib>
#include <cstring>

inline int SkCmdArgC(const int* cmd);
inline const char* SkCmdArg(const int* cmd, int i);

inline bool SkCmdParseBoundedAt(const int* cmd, int index, int lo, int hi, int* out) {
    if (!out || SkCmdArgC(cmd) <= index) return false;
    const char* s = SkCmdArg(cmd, index);
    if (!s || !s[0]) return false;
    char* end = nullptr;
    const long v = strtol(s, &end, 10);
    if (!end || *end != 0 || v < lo || v > hi) return false;
    *out = (int)v;
    return true;
}

inline bool SkCmdToggleOrSet(int* cmd, bool current, bool* value) {
    if (!value) return false;
    if (SkCmdArgC(cmd) < 2) {
        *value = !current;
        return true;
    }
    const char* arg = SkCmdArg(cmd, 1);
    if (!strcmp(arg, "1") || !_stricmp(arg, "on")) {
        *value = true;
        return true;
    }
    if (!strcmp(arg, "0") || !_stricmp(arg, "off")) {
        *value = false;
        return true;
    }
    return false;
}
