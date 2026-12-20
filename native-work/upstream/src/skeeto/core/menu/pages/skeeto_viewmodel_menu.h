#pragma once
#include "view/skeeto_viewmodel_runtime.h"
#include "settings/skeeto_viewmodel_settings.h"
#include "menu/shell/skeeto_menu_page.h"
#if !defined(SKEETO_CLIENT_RUNTIME_MENU_IDS)
#include "menu/shell/skeeto_menu_pages.h"
#endif
#include "bus/skeeto_proxy_bridge.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "shared/skeeto_ui_text.h"
#include "skeeto_version.generated.h"
#include <Windows.h>

template <class Line, class Rule, class Footer, class Pager>
void ViewModelMenuPaint(Line line, Rule rule, Footer footer, Pager pageNav, COLORREF cTitle, COLORREF cText,
	COLORREF cHint, COLORREF cMuted, COLORREF cAdjust) {
	if (g_menuPage != kMenuPageViewModel) return;
	wchar_t buf[192]{};
	swprintf_s(buf, 192, UiText(UiId::ViewModelTitle, L"更强大的持枪视角调节 (%d/%d)"),
		g_menuSub + 1, ViewModelMenuPageCount());
	line(10, cTitle, buf);
	rule();
	int y = SurfWrapDesign(48, RGB(255, 220, 80), UiText(UiId::ViewModelCompatibility,
		L"与L4N的位置调节不冲突，二者同时使用时，会叠加效果，配置会自动保存在 left4dead2/skeeto/viewmodel/profiles.ini。"), MenuHintGap());
	const int lh = MenuDesignLineH();
	line(y, cMuted, UiText(UiId::ViewModelCurrentModel, L"当前编辑模型："));
	y += lh;
	y = SurfWrapDesign(y, cMuted, ViewModelMenuModelName(), MenuHintGap());
	swprintf_s(buf, 192, UiText(UiId::ViewModelMirrorModeFormat, L"镜像控制方式：%s"),
		UiText(g_viewModelSettings.mirrorPerModel ? UiId::ViewModelMirrorModePerModel : UiId::ViewModelMirrorModeGlobal,
			g_viewModelSettings.mirrorPerModel ? L"逐模型" : L"全局"));
	y = SurfWrapDesign(y, cMuted, buf, MenuHintGap());
	const skviewmodel::Pose* pose = ViewModelMenuPose();
	const skviewmodel::Pose zeroPose{};
	const skviewmodel::Pose& visiblePose = pose ? *pose : zeroPose;
	for (int digit = 1; digit <= 9; ++digit) {
		const ViewModelMenuItem* item = ViewModelMenuItemAt(g_menuSub, digit);
		if (!item) break;
		const wchar_t* label = UiText(item->label, item->fallback);
		const bool selected = ViewModelMenuSelected() == item->action;
		COLORREF rowColor = cText;
		bool numeric = true;
		float value = 0;
		switch (item->action) {
		case ViewModelMenuAction::Enabled:
			swprintf_s(buf, 192, UiText(UiId::ViewModelToggleFormat, L"[%d] %s %s"), digit, label, MenuOnOff(g_viewModelSettings.enabled));
			rowColor = MenuToggleRgb(g_viewModelSettings.enabled);
			numeric = false;
			break;
		case ViewModelMenuAction::PosX: value = visiblePose.position.x; break;
		case ViewModelMenuAction::PosY: value = visiblePose.position.y; break;
		case ViewModelMenuAction::PosZ: value = visiblePose.position.z; break;
		case ViewModelMenuAction::Pitch: value = visiblePose.rotation.x; break;
		case ViewModelMenuAction::Yaw: value = visiblePose.rotation.y; break;
		case ViewModelMenuAction::Roll: value = visiblePose.rotation.z; break;
		case ViewModelMenuAction::PivotX: value = visiblePose.pivot.x; break;
		case ViewModelMenuAction::PivotY: value = visiblePose.pivot.y; break;
		case ViewModelMenuAction::PivotZ: value = visiblePose.pivot.z; break;
		case ViewModelMenuAction::Scale: value = visiblePose.scale; break;
		case ViewModelMenuAction::MoveStep: value = g_viewModelSettings.moveStep; break;
		case ViewModelMenuAction::AngleStep: value = g_viewModelSettings.angleStep; break;
		case ViewModelMenuAction::Mirror: {
			const bool enabled = ViewModelGlobalMirrorActive();
			swprintf_s(buf, 192, UiText(UiId::ViewModelToggleFormat, L"[%d] %s %s"), digit, label, MenuOnOff(enabled));
			rowColor = MenuToggleRgb(enabled);
			numeric = false;
			break;
		}
		case ViewModelMenuAction::MirrorModel:
			swprintf_s(buf, 192, UiText(UiId::ViewModelToggleFormat, L"[%d] %s %s"), digit, label,
				pose ? (visiblePose.mirror ? MenuOnOff(true) : MenuOnOff(false)) : L"--");
			rowColor = pose ? MenuToggleRgb(visiblePose.mirror) : cMuted;
			numeric = false;
			break;
		case ViewModelMenuAction::Slot:
			swprintf_s(buf, 192, UiText(UiId::ViewModelSlotFormat, L"[%d] %s %s"), digit, label,
				ViewModelEditSlot() == 0 ? UiText(UiId::ViewModelMainHand, L"手持模型") : UiText(UiId::ViewModelHelpingHand, L"辅助模型"));
			numeric = false;
			break;
		default:
			swprintf_s(buf, 192, UiText(UiId::ViewModelActionFormat, L"[%d] %s"), digit, label);
			numeric = false;
			break;
		}
		if (numeric) {
			swprintf_s(buf, 192, UiText(UiId::ViewModelAxisFormat, L"[%d] %s%s %.4f  -/+ 调节"),
				digit, selected ? L"> " : L"", label, value);
			const bool step = item->action == ViewModelMenuAction::MoveStep || item->action == ViewModelMenuAction::AngleStep;
			rowColor = !pose && !step ? cMuted : cAdjust;
		}
		line(y, rowColor, buf);
		y += lh;
	}
	y = SurfWrapDesign(y, cHint, UiText(UiId::ViewModelEditHint,
		L"按数字选择调整项，-/+ 调整，按住连续调整；Shift 精细调整。X 左右，Y 前后，Z 上下。模型缩放为整个第一人称手和枪，1.0 为原大小。"), MenuHintGap());
	y = SurfWrapDesign(y, cHint, UiText(UiId::ViewModelSaveHint,
		L"调整实时预览并自动保存，无需手动保存。各模型分别设置，关闭恢复原版或 L4N 的持枪位置。步长选中后再按数字轮换。缩放不改变第三人称或别人看到的样子。"), MenuHintGap());
	const wchar_t* status = ViewModelStatusText();
	if (status && status[0]) y = SurfWrapDesign(y, cMuted, status, MenuHintGap());
	footer();
	pageNav(ViewModelMenuPageCount());
}