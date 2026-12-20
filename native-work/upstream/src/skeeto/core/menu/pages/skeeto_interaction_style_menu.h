#pragma once
#include "shared/skeeto_ui_text.h"

inline const wchar_t* InteractionStyleName(int style) {
    if (style == 3) return UiText(UiId::InteractionPrint, L"末日铅印");
    if (style == 1) return UiText(UiId::InteractionTexture1, L"贴图样式 1");
    if (style == 2) return UiText(UiId::InteractionTexture2, L"贴图样式 2");
    return UiText(UiId::WorldNoticeStyleClassic, L"原版绘制");
}
