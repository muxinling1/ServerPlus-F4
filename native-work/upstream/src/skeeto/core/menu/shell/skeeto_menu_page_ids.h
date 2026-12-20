#pragma once

#define SKEETO_MENU_PAGE(name, id) constexpr int name = id;
#include "menu/shell/skeeto_menu_page_ids.inl"
#undef SKEETO_MENU_PAGE

namespace skeeto_menu_ids {
constexpr int kIds[] = {
#define SKEETO_MENU_PAGE(name, id) id,
#include "menu/shell/skeeto_menu_page_ids.inl"
#undef SKEETO_MENU_PAGE
};

constexpr bool Unique() {
    constexpr auto count = sizeof(kIds) / sizeof(kIds[0]);
    for (unsigned i = 0; i < count; ++i)
        for (unsigned j = i + 1; j < count; ++j)
            if (kIds[i] == kIds[j]) return false;
    return true;
}

constexpr int Next() {
    int next = 0;
    for (int id : kIds)
        if (id >= next) next = id + 1;
    return next;
}
} // namespace skeeto_menu_ids

static_assert(skeeto_menu_ids::Unique(), "duplicate numbered menu page ID");
constexpr int kMenuPageIdNext = skeeto_menu_ids::Next();
