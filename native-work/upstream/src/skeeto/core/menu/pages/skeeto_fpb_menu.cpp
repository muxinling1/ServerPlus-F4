#include "menu/pages/skeeto_fpb_menu.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "menu/shell/skeeto_menu_pages.h"

int g_fpbAdjustSel = 0;
int g_fpbDynAdjustSel = 0;
wchar_t g_fpbMenuNote[160]{};

const FpbMenuItem* FpbMenuItemAt(int page, int digit) {
	const FpbMenuItem* table = nullptr;
	int n = 0;
	if (page == kMenuPageFpb) { table = kFpbMenuItems; n = (int)_countof(kFpbMenuItems); }
	else if (page == kMenuPageFpbDynamic) { table = kFpbDynamicMenuItems; n = (int)_countof(kFpbDynamicMenuItems); }
	else if (page == kMenuPageFpbPos) { table = kFpbPosMenuItems; n = (int)_countof(kFpbPosMenuItems); }
	else return nullptr;
	return digit >= 1 && digit <= n ? &table[digit - 1] : nullptr;
}

int FpbMenuPageCount(int page) {
	if (page == kMenuPageFpb) return MenuPageCountForItems((int)_countof(kFpbMenuItems));
	if (page == kMenuPageFpbDynamic) return MenuPageCountForItems((int)_countof(kFpbDynamicMenuItems));
	if (page == kMenuPageFpbPos) return MenuPageCountForItems((int)_countof(kFpbPosMenuItems));
	return 1;
}

bool FpbMenuKey(int digit) {
	if (g_menuPage != kMenuPageFpb && g_menuPage != kMenuPageFpbDynamic
		&& g_menuPage != kMenuPageFpbPos && g_menuPage != kMenuPageFpbDiag)
		return false;
	if (digit == 0) {
		if (g_menuPage == kMenuPageFpb) {
			g_menuPage = kMenuPageSkeetoScript;
			g_menuSub = 2;
			g_menuPagePrev = kMenuPageSkeetoScript;
		} else {
			g_menuPage = kMenuPageFpb;
			g_menuSub = 0;
			g_menuPagePrev = kMenuPageFpb;
		}
		g_fpbMenuNote[0] = 0;
		EngClientCmd("play buttons/button11");
		return true;
	}
	if (g_menuPage == kMenuPageFpbDiag) return false;
	const FpbMenuItem* item = FpbMenuItemAt(g_menuPage, digit);
	if (!item) return false;
	switch (item->action) {
	case FpbMenuAction::Toggle:
		g_fpb.enabled = !g_fpb.enabled;
		if (!g_fpb.enabled) FpbEndSession();
		break;
	case FpbMenuAction::HideHead:
		g_fpb.hideHead = !g_fpb.hideHead;
		break;
	case FpbMenuAction::HideArms:
		g_fpb.hideArms = !g_fpb.hideArms;
		break;
	case FpbMenuAction::TpCompat:
		g_fpb.thirdPersonCompat = !g_fpb.thirdPersonCompat;
		g_fpbViewLatch.Reset();
		break;
	case FpbMenuAction::HideLadder:
		g_fpb.hideOnLadder = !g_fpb.hideOnLadder;
		break;
	case FpbMenuAction::OpenDynamic:
		g_menuPage = kMenuPageFpbDynamic;
		g_menuSub = 0;
		g_menuPagePrev = kMenuPageFpbDynamic;
		g_fpbMenuNote[0] = 0;
		EngClientCmd("play buttons/button14");
		MenuMarkDirty();
		return true;
	case FpbMenuAction::OpenPos:
		g_menuPage = kMenuPageFpbPos;
		g_menuSub = 0;
		g_menuPagePrev = kMenuPageFpbPos;
		EngClientCmd("play buttons/button14");
		MenuMarkDirty();
		return true;
	case FpbMenuAction::OpenDiag:
		g_menuPage = kMenuPageFpbDiag;
		g_menuSub = 0;
		g_menuPagePrev = kMenuPageFpbDiag;
		EngClientCmd("play buttons/button14");
		MenuMarkDirty();
		return true;
	case FpbMenuAction::DynamicToggle:
		g_fpb.dynamicAnchor = !g_fpb.dynamicAnchor;
		FpbResetTrack();
		break;
	case FpbMenuAction::FollowYaw:
		g_fpb.followCameraYaw = !g_fpb.followCameraYaw;
		FpbResetTrack();
		break;
	case FpbMenuAction::FallbackEye:
		g_fpbDynAdjustSel = 0;
		break;
	case FpbMenuAction::YawTrim:
		g_fpbDynAdjustSel = 1;
		break;
	case FpbMenuAction::BindModel:
		if (g_fpbStudio.modelName[0]
			&& skeeto_fpb::StoreForModel(g_fpbProfiles, g_fpb, g_fpbStudio.modelName, g_fpbStudio.checksum)) {
			FpbSaveProfiles();
			wcsncpy_s(g_fpbMenuNote, _countof(g_fpbMenuNote),
				UiText(UiId::FpbBindOk, L"已绑定到本 MOD，并写入 skeeto/fpb/profiles.ini"), _TRUNCATE);
			FpbResetTrack();
		} else {
			wcsncpy_s(g_fpbMenuNote, _countof(g_fpbMenuNote),
				UiText(UiId::FpbBindFail, L"未识别到本机 MOD，或校准槽已满"), _TRUNCATE);
		}
		break;
	case FpbMenuAction::EraseModel:
		if (g_fpbStudio.modelName[0]
			&& skeeto_fpb::EraseForModel(g_fpbProfiles, g_fpbStudio.modelName, g_fpbStudio.checksum)) {
			FpbSaveProfiles();
			wcsncpy_s(g_fpbMenuNote, _countof(g_fpbMenuNote),
				UiText(UiId::FpbEraseOk, L"已从 skeeto/fpb/profiles.ini 清除本 MOD 校准"), _TRUNCATE);
			FpbResetTrack();
		} else {
			wcsncpy_s(g_fpbMenuNote, _countof(g_fpbMenuNote),
				UiText(UiId::FpbEraseFail, L"本 MOD 没有独立校准"), _TRUNCATE);
		}
		break;
	case FpbMenuAction::Forward:
		g_fpbAdjustSel = 0;
		break;
	case FpbMenuAction::Right:
		g_fpbAdjustSel = 1;
		break;
	case FpbMenuAction::Up:
		g_fpbAdjustSel = 2;
		break;
	case FpbMenuAction::Step:
		g_fpb.step = (g_fpb.step == 0.5f) ? 1.f : (g_fpb.step == 1.f ? 5.f : 0.5f);
		skeeto_fpb::Normalize(g_fpb);
		break;
	case FpbMenuAction::ResetPos:
		g_fpb.forward = g_fpb.right = g_fpb.up = 0.f;
		skeeto_fpb::Normalize(g_fpb);
		FpbResetTrack();
		break;
	default:
		return false;
	}
	SaveSettings();
	MenuMarkDirty();
	EngClientCmd("play buttons/button14");
	return true;
}

bool FpbMenuAdjust(int dir) {
	if (g_menuPage == kMenuPageFpbPos) {
		float* slot = g_fpbAdjustSel == 1 ? &g_fpb.right : (g_fpbAdjustSel == 2 ? &g_fpb.up : &g_fpb.forward);
		*slot = skeeto_fpb::ClampAxis(*slot + dir * g_fpb.step);
		skeeto_fpb::Normalize(g_fpb);
		FpbResetTrack();
		SaveSettings();
		return true;
	}
	if (g_menuPage == kMenuPageFpbDynamic) {
		if (g_fpbDynAdjustSel == 1)
			g_fpb.yawTrim = skeeto_fpb::ClampRange(g_fpb.yawTrim + dir * 5.f, -40.f, 40.f, 0.f);
		else
			g_fpb.fallbackEyeHeight = skeeto_fpb::ClampRange(g_fpb.fallbackEyeHeight + dir * 1.f, -8.f, 24.f, 5.f);
		skeeto_fpb::Normalize(g_fpb);
		FpbResetTrack();
		SaveSettings();
		return true;
	}
	return false;
}