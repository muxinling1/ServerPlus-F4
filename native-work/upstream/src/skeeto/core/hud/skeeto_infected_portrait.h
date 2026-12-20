#pragma once
#include "bus/helpers/skeeto_surf_helpers.h"

// Stock Versus team portraits, indexed by the game's zombie class IDs.
// No matching Witch material exists in this set.
inline int HudBindInfectedPortrait(int zombieClass) {
	switch (zombieClass) {
	case 1: return SurfHudMat("vgui/hud/zombieteamimage_smoker");
	case 2: return SurfHudMat("vgui/hud/zombieteamimage_boomer");
	case 3: return SurfHudMat("vgui/hud/zombieteamimage_hunter");
	case 4: return SurfHudMat("vgui/hud/zombieteamimage_spitter");
	case 5: return SurfHudMat("vgui/hud/zombieteamimage_jockey");
	case 6: return SurfHudMat("vgui/hud/zombieteamimage_charger");
	case 8: return SurfHudMat("vgui/hud/zombieteamimage_tank");
	default: return -1;
	}
}
