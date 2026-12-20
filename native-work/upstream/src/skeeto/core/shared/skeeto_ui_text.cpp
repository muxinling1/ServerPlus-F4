#include "shared/skeeto_ui_text.h"

const wchar_t* const g_uiEnglishText[] = {
#define SKEETO_UI(id, text) text,
#include "shared/skeeto_ui_en.inc"
#undef SKEETO_UI
};

static_assert(sizeof(g_uiEnglishText) / sizeof(*g_uiEnglishText) == static_cast<std::size_t>(UiId::Count));
