#include "menu/pages/skeeto_fastload_menu.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"

bool FastLoadMenuAttachFailed() {
	if (!g_fastLoadSettings.enabled) return false;
	switch (FastLoadAttachStatus()) {
	case skload::Status::Unsupported:
	case skload::Status::Conflict:
	case skload::Status::PatchFailed:
		return true;
	default:
		return false;
	}
}

const wchar_t* FastLoadMenuStatusText() {
	switch (FastLoadDisplayStatus()) {
	case skload::Status::Ready: return UiText(UiId::FastLoadReady, L"已接入，详细统计见控制台");
	case skload::Status::Unsupported: return UiText(UiId::FastLoadUnsupported, L"游戏调用点不匹配，未接入");
	case skload::Status::Conflict: return UiText(UiId::FastLoadConflict, L"调用点被其他模块改动，已停用");
	case skload::Status::PatchFailed: return UiText(UiId::FastLoadFailed, L"调用点修改失败，已停用");
	default: return UiText(UiId::FastLoadOff, L"未启用");
	}
}

bool FastLoadMenuKey(int digit) {
	if (g_menuPage != kMenuPageFastLoad && g_menuPage != kMenuPageFastLoadExperiments) return false;
	if (digit == 0) {
		if (g_menuPage == kMenuPageFastLoadExperiments) {
			g_menuPage = kMenuPageFastLoad;
			g_menuSub = 0;
		} else {
			g_menuPage = 0;
			g_menuSub = 2;
		}
		return true;
	}
	const auto* item = FastLoadMenuItemAt(g_menuSub, digit, g_menuPage);
	if (!item) return false;
	switch (item->action) {
	case FastLoadMenuAction::Toggle:
		*item->value = !*item->value;
		SaveSettings();
		break;
	case FastLoadMenuAction::Report:
		FastLoadRequestProbe(FastLoadProbeRequest::Report, false);
		break;
	case FastLoadMenuAction::Reset:
		FastLoadRequestProbe(FastLoadProbeRequest::Reset, false);
		break;
	case FastLoadMenuAction::OpenExperiments:
		g_menuPage = kMenuPageFastLoadExperiments;
		g_menuSub = 0;
		break;
	default:
		return false;
	}
	EngClientCmd("play buttons/button14");
	return true;
}