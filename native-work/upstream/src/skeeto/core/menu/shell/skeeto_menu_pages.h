#pragma once
#include "menu/shell/skeeto_menu_page_ids.h"
constexpr int kMenuItemsPerPage = 9;
inline constexpr int MenuPageCountForItems(int itemCount) {
	return itemCount > 0 ? (itemCount + kMenuItemsPerPage - 1) / kMenuItemsPerPage : 1;
}
