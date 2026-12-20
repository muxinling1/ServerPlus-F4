#pragma once

#include <cstddef>

namespace skviewmodel {
struct Store;
inline constexpr std::size_t kProfileFileLimit = 256u * 1024u;

// Parse changes the store only after accepting the entire profile document.
bool Parse(const char* text, std::size_t length, Store* out);
std::size_t Format(const Store& store, char* out, std::size_t capacity);
}
