#include "menu/pages/skeeto_career_archive_menu.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"

bool CareerArchiveMenuKey(int digit) {
	if (g_menuPage != kMenuPageCareerArchive) return false;
	if (digit == 0) { g_menuPage = 0; g_menuSub = 1; EngClientCmd("play buttons/button11"); return true; }
	if (digit == 1) { CareerArchiveRefresh(); MenuMarkDirty(); EngClientCmd("play buttons/button14"); return true; }
	return false;
}
