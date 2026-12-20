#include "view/skeeto_viewmodel_profile_codec.h"
#include "view/skeeto_skviewmodel.h"

#include <cstdio>
#include <cstdlib>

namespace skviewmodel {
static bool Space(char c) { return c == ' ' || c == '\t'; }
static bool ParseVector(const char* source, float limit, Vec* out) {
    float values[3];
    for (int i = 0; i < 3; ++i) {
        while (Space(*source)) ++source;
        char* end = nullptr; values[i] = std::strtof(source, &end);
        if (end == source || !std::isfinite(values[i]) || values[i] < -limit || values[i] > limit) return false;
        if (i != 2 && !Space(*end)) return false;
        source = end;
    }
    while (Space(*source)) ++source;
    if (*source) return false;
    *out = { values[0], values[1], values[2] }; return true;
}
// Transactional bounded parser: failures leave the caller's store intact.
bool Parse(const char* text, size_t length, Store* out) {
    if (length > kProfileFileLimit) return false;
    Store candidate{}; int current = -1, fields = 0; bool header = false;
    size_t offset = 0;
    while (offset < length) {
        char line[512]; size_t n = 0;
        while (offset < length && text[offset] != '\n') {
            const char c = text[offset++];
            if (!c || n == sizeof(line) - 1) return false;
            line[n++] = c;
        }
        if (offset < length) ++offset;
        if (n && line[n - 1] == '\r') --n;
        while (n && Space(line[n - 1])) --n;
        line[n] = 0; char* start = line; while (Space(*start)) ++start;
        if (!*start) continue;
        if (*start == '#') {
            if (!std::strcmp(start, "# Skeeto viewmodel profiles v2")) {
                if (header || current >= 0) return false;
                header = true;
            }
            continue;
        }
        if (!header) return false;
        if (*start == '[') {
            // position|rotation|pivot|mirror required (15); scale optional (16).
            if (current >= 0 && (fields & 15) != 15) return false;
            if (current >= 0 && !(fields & 16)) candidate.records[current].pose.scale = 1.f;
            const size_t size = std::strlen(start);
            if (size < 12 || start[size - 1] != ']') return false;
            start[size - 1] = 0; char* separator = std::strchr(start + 1, '|');
            if (!separator || std::strlen(separator + 1) != 8) return false;
            uint32_t checksum = 0;
            for (int i = 1; i <= 8; ++i) {
                const char c = separator[i]; unsigned value;
                if (c >= '0' && c <= '9') value = c - '0';
                else if (c >= 'a' && c <= 'f') value = c - 'a' + 10;
                else if (c >= 'A' && c <= 'F') value = c - 'A' + 10;
                else return false;
                checksum = (checksum << 4) | value;
            }
            *separator = 0; char normalized[260], model[260];
            if (!NormalizeModel(start + 1, normalized)) return false;
            ProfileModelPath(normalized, model);
            // 2.2.4 keyed records by Necola's generated _nclN name. Same-MDL entries from
            // different numbers now share one key; one old record must not reject the file
            // (that also leaves it read-only). File order is write order, so the later wins.
            current = candidate.FindExact(model, checksum);
            if (current >= 0) { candidate.records[current].pose = {}; candidate.records[current].pose.scale = 1.f; }
            else if ((current = candidate.Append(model, checksum)) < 0) return false;
            fields = 0;
        } else {
            if (current < 0) return false;
            char* separator = std::strchr(start, '='); if (!separator) return false;
            char* end = separator; while (end > start && Space(end[-1])) --end; *end = 0;
            Vec* vector; float limit; int bit;
            Pose& pose = candidate.records[current].pose;
            if (!std::strcmp(start, "position")) { vector = &pose.position; limit = 100; bit = 1; }
            else if (!std::strcmp(start, "rotation")) { vector = &pose.rotation; limit = 180; bit = 2; }
            else if (!std::strcmp(start, "pivot")) { vector = &pose.pivot; limit = 100; bit = 4; }
            else if (!std::strcmp(start, "mirror")) {
                if (fields & 8) return false;
                char* value = separator + 1;
                while (Space(*value)) ++value;
                if ((*value != '0' && *value != '1') || (value[1] && !Space(value[1]))) return false;
                char* tail = value + 1; while (Space(*tail)) ++tail;
                if (*tail) return false;
                pose.mirror = *value == '1'; fields |= 8; continue;
            } else if (!std::strcmp(start, "scale")) {
                if (fields & 16) return false;
                char* value = separator + 1;
                while (Space(*value)) ++value;
                char* parsed = nullptr; const float raw = std::strtof(value, &parsed);
                if (parsed == value || !std::isfinite(raw)) return false;
                char* tail = parsed; while (Space(*tail)) ++tail;
                if (*tail) return false;
                pose.scale = ClampScale(raw); fields |= 16; continue;
            } else return false;
            if ((fields & bit) || !ParseVector(separator + 1, limit, vector)) return false;
            fields |= bit;
        }
    }
    if (!header || (current >= 0 && (fields & 15) != 15)) return false;
    if (current >= 0 && !(fields & 16)) candidate.records[current].pose.scale = 1.f;
    for (int i = 0; i < candidate.count; ++i) candidate.records[i].pose.Rebuild();
    *out = candidate; return true;
}
// Returns bytes excluding terminator. 0 indicates invalid input or insufficient
// output capacity, and out[0] is cleared so a caller cannot save partial output.
size_t Format(const Store& store, char* out, size_t cap) {
    if (!cap) return 0;
    out[0] = 0;
    if (store.count < 0 || store.count > 256) return 0;
    const char* header = "# Skeeto viewmodel profiles v2\n";
    size_t used = std::strlen(header); if (cap <= used) return 0;
    std::memcpy(out, header, used + 1);
    for (int i = 0; i < store.count; ++i) {
        const Record& r = store.records[i]; const Pose& p = r.pose;
        char normalized[260];
        if (!NormalizeModel(r.model, normalized) || std::strcmp(r.model, normalized)) { out[0] = 0; return 0; }
        const float values[9] = { p.position.x,p.position.y,p.position.z,p.rotation.x,p.rotation.y,p.rotation.z,p.pivot.x,p.pivot.y,p.pivot.z };
        for (int j = 0; j < 9; ++j) {
            const float limit = j >= 3 && j < 6 ? 180.0f : 100.0f;
            if (!std::isfinite(values[j]) || values[j] < -limit || values[j] > limit) { out[0] = 0; return 0; }
        }
        const float scale = ClampScale(p.scale);
        if (!std::isfinite(scale)) { out[0] = 0; return 0; }
        const int written = std::snprintf(out + used, cap - used,
            "[%s|%08x]\nposition=%.9g %.9g %.9g\nrotation=%.9g %.9g %.9g\npivot=%.9g %.9g %.9g\nmirror=%d\nscale=%.9g\n",
            r.model, static_cast<unsigned>(r.checksum), p.position.x,p.position.y,p.position.z,
            p.rotation.x,p.rotation.y,p.rotation.z,p.pivot.x,p.pivot.y,p.pivot.z,p.mirror ? 1 : 0, scale);
        if (written < 0 || static_cast<size_t>(written) >= cap - used) { out[0] = 0; return 0; }
        used += static_cast<size_t>(written);
    }
    return used;
}
}
