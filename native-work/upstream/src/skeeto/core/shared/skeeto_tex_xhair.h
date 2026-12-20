#pragma once

// Engine HUD VTF crosshair per-material tune.
enum { kTexXhairMax = 64, kTexXhairSizeMin = 20, kTexXhairSizeMax = 800, kTexXhairSizeStep = 10 };
struct TexXhairTune {
	char mat[80];
	int size;
	int full;
};

// List / refresh API: defs in skeeto_surf_helpers.cpp — skeeto_tex_xhair_externs.h
