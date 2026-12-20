#pragma once

namespace listen_slots {
inline constexpr int kStockCapacity = 18;
inline constexpr int kDefaultExpandedCapacity = 31;
inline constexpr int kExperimentalExpandedCapacity = 32;

constexpr int NormalizeExpandedCapacity(int slots) {
    return slots == kExperimentalExpandedCapacity ? slots : kDefaultExpandedCapacity;
}

inline constexpr unsigned kGameUiWarningStart = 0xEBBD6;
inline constexpr unsigned kGameUiCleanupStart = 0xEBC09;
inline constexpr unsigned char kGameUiWarningSkip[] = {
    0xEB, kGameUiCleanupStart - (kGameUiWarningStart + 2)
};
static_assert(kGameUiWarningSkip[1] <= 127);

constexpr bool DirectSession(int lobbySlots, unsigned cookieLow, unsigned cookieHigh) {
    return !lobbySlots && !cookieLow && !cookieHigh;
}

constexpr int PlanCapacity(bool wanted, bool background, int current, int owned, int selected) {
    const int baseline = owned && current == owned ? kStockCapacity : current;
    return wanted && !background && baseline == kStockCapacity
        ? NormalizeExpandedCapacity(selected) : baseline;
}

constexpr bool ExpandHumanLimit(bool active, bool direct, int capacity, int owned) {
    return active && direct && owned && capacity == owned;
}
}
