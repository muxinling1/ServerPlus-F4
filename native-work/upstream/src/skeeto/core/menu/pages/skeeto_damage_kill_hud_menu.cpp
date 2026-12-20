#include "menu/pages/skeeto_damage_kill_hud_menu.h"

#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"

bool DamageKillHudMenuKey(int digit) {
    if (g_menuPage != kMenuPageDamageKillHud) return false;
    if (digit == 0) {
        g_menuPage = kMenuPageHitFeedback;
        g_menuSub = 0;
        EngClientCmd("play buttons/button11");
        return true;
    }
    const auto* item = SinglePageMenuItemAt(kDamageKillHudMenuItems, g_menuSub, digit);
    if (!item) return false;
    switch (item->action) {
    case DamageKillHudAction::Toggle:
        g_damageKillHud.enabled = !g_damageKillHud.enabled;
        DamageKillHudReset();
        break;
    case DamageKillHudAction::Mode:
    case DamageKillHudAction::CounterMode:
        return MenuSelectChoice(digit);
    case DamageKillHudAction::DamageStyle:
        g_damageKillHud.cumulative = !g_damageKillHud.cumulative;
        break;
    case DamageKillHudAction::SpecialOnly:
        g_damageKillHud.specialOnly = !g_damageKillHud.specialOnly;
        break;
    case DamageKillHudAction::Counter:
        g_damageKillHud.counter = !g_damageKillHud.counter;
        break;
    case DamageKillHudAction::ResetPosition:
        DamageKillHudResetCounterPosition();
        break;
    case DamageKillHudAction::Rings:
        g_damageKillHud.rings = !g_damageKillHud.rings;
        break;
    }
    DamageKillHudSyncCounterSettings();
    SaveSettings();
    EngClientCmd("play buttons/button14");
    return true;
}

bool DamageKillHudMenuAdjust(int dir) {
    if (g_menuPage != kMenuPageDamageKillHud) return false;
    const auto* item = SinglePageMenuItemAt(kDamageKillHudMenuItems, g_menuSub, MenuChoiceDigit());
    if (!item) return true;
    if (item->action == DamageKillHudAction::Mode) {
        g_damageKillHud.mode = static_cast<DamageKillPopupMode>(MenuCycleWrap(static_cast<int>(g_damageKillHud.mode),
            0, static_cast<int>(DamageKillPopupMode::Count) - 1, dir));
        DamageKillHudReset();
    } else if (item->action == DamageKillHudAction::CounterMode) {
        g_damageKillHud.counterMode = static_cast<DamageKillCounterMode>(MenuCycleWrap(
            static_cast<int>(g_damageKillHud.counterMode), 0,
            static_cast<int>(DamageKillCounterMode::Count) - 1, dir));
        DamageKillHudSyncCounterSettings();
    } else {
        return true;
    }
    SaveSettings();
    EngClientCmd("play buttons/button14");
    return true;
}
