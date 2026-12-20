#pragma once
#include "clientux/combat/skeeto_damage_kill_hud.h"
#include "menu/shell/skeeto_menu_page.h"
#include "menu/shell/skeeto_menu_pages.h"
#include "bus/skeeto_proxy_bridge.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "shared/skeeto_ui_text.h"

enum class DamageKillHudAction { Toggle, Mode, DamageStyle, SpecialOnly, Counter, CounterMode, Rings, ResetPosition };
struct DamageKillHudMenuItem {
    UiId id;
    const wchar_t* text;
    DamageKillHudAction action;
};

inline constexpr DamageKillHudMenuItem kDamageKillHudMenuItems[] = {
    {UiId::ScriptDamageKillToggle, L"3D 伤害与击杀", DamageKillHudAction::Toggle},
    {UiId::ScriptDamageKillMode, L"飘字内容", DamageKillHudAction::Mode},
    {UiId::ScriptDamageKillStyle, L"伤害显示方式", DamageKillHudAction::DamageStyle},
    {UiId::ScriptDamageKillSpecialOnly, L"仅显示特感伤害", DamageKillHudAction::SpecialOnly},
    {UiId::ScriptDamageKillCounter, L"击杀统计栏", DamageKillHudAction::Counter},
    {UiId::ScriptDamageKillCounterMode, L"击杀统计模式", DamageKillHudAction::CounterMode},
    {UiId::ScriptDamageKillRings, L"特感与 Boss 血量环", DamageKillHudAction::Rings},
    {UiId::ScriptDamageKillResetPosition, L"重置击杀栏位置", DamageKillHudAction::ResetPosition},
};
static_assert(_countof(kDamageKillHudMenuItems) <= kMenuItemsPerPage);

bool DamageKillHudMenuKey(int digit);
bool DamageKillHudMenuAdjust(int dir);

template<class Line, class Rule, class Footer>
void DamageKillHudMenuPaint(Line line, Rule rule, Footer footer, COLORREF title, COLORREF text, COLORREF hint, COLORREF adjust) {
    if (g_menuPage != kMenuPageDamageKillHud) return;
    line(10, title, UiText(UiId::ScriptDamageKillTitle, L"3D 伤害与击杀"));
    rule();
    int y = SurfWrapDesign(48, hint, UiText(UiId::ScriptDamageKillHint,
        L"需要预设素材包中的 3D 伤害与击杀素材。远程服务器上的伤害数字为估算。"), MenuHintGap());
    for (int i = 0; i < SinglePageMenuItemCount(kDamageKillHudMenuItems); ++i) {
        const auto& item = kDamageKillHudMenuItems[i];
        wchar_t row[192]{};
        if (item.action == DamageKillHudAction::Mode) {
            const wchar_t* modes[] = {
                UiText(UiId::ScriptDamageKillModeAll, L"伤害与连杀"),
                UiText(UiId::ScriptDamageKillModeKills, L"仅连杀"),
                UiText(UiId::ScriptDamageKillModeSkulls, L"仅骷髅"),
                UiText(UiId::ScriptDamageKillDamageOnly, L"仅显示伤害"),
            };
            static_assert(_countof(modes) == static_cast<int>(DamageKillPopupMode::Count));
            swprintf_s(row, L"[%d] %s %s", i + 1, UiText(item.id, item.text),
                modes[static_cast<int>(g_damageKillHud.mode)]);
            line(y, MenuChoiceLabel(row, _countof(row), i + 1, adjust), row);
        } else if (item.action == DamageKillHudAction::DamageStyle) {
            const wchar_t* style = g_damageKillHud.cumulative
                ? UiText(UiId::ScriptDamageKillCumulative, L"累计显示")
                : UiText(UiId::ScriptDamageKillSeparate, L"单独显示");
            swprintf_s(row, L"[%d] %s %s", i + 1, UiText(item.id, item.text), style);
            line(y, text, row);
            if (g_damageKillHud.cumulative) {
                y = SurfWrapDesign(y + MenuDesignLineH(), hint, UiText(UiId::ScriptDamageKillCumulativeHint,
                    L"    同一目标每次命中后 1 秒内再命中，伤害继续累计。不同目标分开计算。"), MenuHintGap());
                continue;
            }
        } else if (item.action == DamageKillHudAction::CounterMode) {
            const wchar_t* modes[] = {
                UiText(UiId::ScriptDamageKillCampaign, L"战役累计"),
                UiText(UiId::Text_18dd6f3d, L"章节重置、团灭不清零"),
                UiText(UiId::Text_d9ac0ea8, L"章节重置、团灭清零"),
                UiText(UiId::Text_1e490c45, L"章节不重置"),
                UiText(UiId::Text_84853399, L"持久化存储"),
            };
            static_assert(_countof(modes) == static_cast<int>(DamageKillCounterMode::Count));
            swprintf_s(row, L"[%d] %s %s", i + 1, UiText(item.id, item.text),
                modes[static_cast<int>(g_damageKillHud.counterMode)]);
            line(y, MenuChoiceLabel(row, _countof(row), i + 1, adjust), row);
        } else if (item.action == DamageKillHudAction::ResetPosition) {
            swprintf_s(row, L"[%d] %s", i + 1, UiText(item.id, item.text));
            line(y, text, row);
            y = SurfWrapDesign(y + MenuDesignLineH(), hint,
                UiText(UiId::Text_5e126387, L"    方向键全屏挪位置（按住连移，Shift 大步）"), MenuHintGap());
            continue;
        } else {
            const bool on = item.action == DamageKillHudAction::Toggle ? g_damageKillHud.enabled
                : item.action == DamageKillHudAction::SpecialOnly ? g_damageKillHud.specialOnly
                : item.action == DamageKillHudAction::Counter ? g_damageKillHud.counter : g_damageKillHud.rings;
            swprintf_s(row, L"[%d] %s %s", i + 1, UiText(item.id, item.text), MenuOnOff(on));
            line(y, MenuToggleRgb(on), row);
        }
        y += MenuDesignLineH();
    }
    footer();
}
