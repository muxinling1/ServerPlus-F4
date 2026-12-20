#pragma once
#include <cstdint>
#include <string_view>

namespace listen_smoker {
inline constexpr std::uint32_t kStockEntry = 0x83EC8B55u;
inline constexpr std::uint32_t kBlockedEntry = 0x83C3C033u;
constexpr bool WantsMap(bool enabled, bool featuresOn, bool background, std::string_view mode) {
    return enabled && featuresOn && !background
        && (mode == "coop" || mode == "realism" || mode == "survival");
}
void BeforeLevelInit(bool background);
void EndLevel();
}
