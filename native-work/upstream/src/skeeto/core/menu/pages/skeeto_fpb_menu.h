#pragma once
#include "view/skeeto_freecam_fpb.h"
#include "view/skeeto_fpb.h"
#include "menu/shell/skeeto_menu_page.h"
#if !defined(SKEETO_CLIENT_RUNTIME_MENU_IDS)
#include "menu/shell/skeeto_menu_pages.h"
#endif
#include "bus/skeeto_proxy_bridge.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "shared/skeeto_ui_text.h"
#include "skeeto_version.generated.h"
#include <Windows.h>

enum class FpbMenuAction : unsigned char {
	Toggle, HideHead, HideArms, TpCompat, HideLadder, OpenDynamic, OpenPos, OpenDiag,
	DynamicToggle, FollowYaw, FallbackEye, YawTrim, BindModel, EraseModel,
	Forward, Right, Up, Step, ResetPos
};
struct FpbMenuItem { UiId id; const wchar_t* text; FpbMenuAction action; };

extern int g_fpbAdjustSel;
extern int g_fpbDynAdjustSel;
extern wchar_t g_fpbMenuNote[160];

inline constexpr FpbMenuItem kFpbMenuItems[] = {
	{UiId::FpbToggle, L"[1] 更好的第一人称身体 %s", FpbMenuAction::Toggle},
	{UiId::FpbHideHead, L"[2] 隐藏头部骨骼 %s", FpbMenuAction::HideHead},
	{UiId::FpbHideArms, L"[3] 隐藏手臂骨骼 %s", FpbMenuAction::HideArms},
	{UiId::FpbTpCompat, L"[4] 第三人称视角兼容 %s", FpbMenuAction::TpCompat},
	{UiId::FpbHideLadder, L"[5] 爬梯时隐藏第一人称身体 %s", FpbMenuAction::HideLadder},
	{UiId::FpbOpenDynamic, L"[6] 动态身体定位 / 校准 【进入设置】", FpbMenuAction::OpenDynamic},
	{UiId::FpbOpenPos, L"[7] 模型位置 / 前后/左右/高度 【进入设置】", FpbMenuAction::OpenPos},
	{UiId::FpbOpenDiag, L"[8] 运行状态与诊断 【进入设置】", FpbMenuAction::OpenDiag},
};
inline constexpr FpbMenuItem kFpbDynamicMenuItems[] = {
	{UiId::FpbDynamic, L"[1] 动态身体定位 %s", FpbMenuAction::DynamicToggle},
	{UiId::FpbFollowYaw, L"[2] 胸肩朝向跟随视角 %s", FpbMenuAction::FollowYaw},
	{UiId::FpbFallbackEye, L"[3] 眼位失效回退高度 【%.1f】", FpbMenuAction::FallbackEye},
	{UiId::FpbYawTrim, L"[4] 手动朝向补偿 【%.1f】度", FpbMenuAction::YawTrim},
	{UiId::FpbBindModel, L"[5] 绑定当前 XYZ/朝向到本 MOD", FpbMenuAction::BindModel},
	{UiId::FpbEraseModel, L"[6] 重置当前 MOD 独立校准", FpbMenuAction::EraseModel},
};
inline constexpr FpbMenuItem kFpbPosMenuItems[] = {
	{UiId::FpbForward, L"[1] 前后偏移 【%.1f】", FpbMenuAction::Forward},
	{UiId::FpbRight, L"[2] 左右偏移 【%.1f】", FpbMenuAction::Right},
	{UiId::FpbUp, L"[3] 高度偏移 【%.1f】", FpbMenuAction::Up},
	{UiId::FpbStep, L"[4] 调节步长 【%.1f】", FpbMenuAction::Step},
	{UiId::FpbResetPos, L"[5] 重置模型位置", FpbMenuAction::ResetPos},
};

const FpbMenuItem* FpbMenuItemAt(int page, int digit);

template <class Line, class Rule, class Footer>
void FpbMenuPaint(Line line, Rule rule, Footer footer, COLORREF cTitle, COLORREF cText, COLORREF cHint,
	COLORREF cMuted, COLORREF cAdjust) {
	if (g_menuPage != kMenuPageFpb && g_menuPage != kMenuPageFpbDynamic
		&& g_menuPage != kMenuPageFpbPos && g_menuPage != kMenuPageFpbDiag)
		return;
	wchar_t buf[192]{};
	const wchar_t* title = UiText(UiId::FpbTitle, L"更好的第一人称身体  v%s");
	if (g_menuPage == kMenuPageFpbDynamic)
		title = UiText(UiId::FpbDynTitle, L"第一人称身体 / 动态锚点  v%s");
	else if (g_menuPage == kMenuPageFpbPos)
		title = UiText(UiId::FpbPosTitle, L"第一人称身体 / 模型位置  v%s");
	else if (g_menuPage == kMenuPageFpbDiag)
		title = UiText(UiId::FpbDiagTitle, L"第一人称身体 / 运行诊断  v%s");
	swprintf_s(buf, 192, title, SKEETO_VERSION_W);
	line(10, cTitle, buf);
	rule();
	int y = 48;
	const int lh = MenuDesignLineH();
	y = SurfWrapDesign(y, RGB(255, 220, 80), UiText(UiId::FpbSourceCredit,
		L"    原功能与源码来自 L4D2-Visual-Effects Lux's Survivor Legs Advanced；Skeeto仅负责整合。"), MenuHintGap());
	if (g_menuPage == kMenuPageFpb)
		y = SurfWrapDesign(y, cHint, UiText(UiId::FpbEntryHint,
			L"    本机第一人称身体：藏头/手臂，同帧相机动态锚点与 MOD 校准。默认关。"), MenuHintGap());
	if (g_menuPage == kMenuPageFpbDynamic)
		y = SurfWrapDesign(y, cHint, UiText(UiId::FpbProfilePathHint,
			L"    按 MOD 的校准保存在 left4dead2/skeeto/fpb/profiles.ini，不写入 skeeto_setting.ini。"), MenuHintGap());
	if (g_menuPage == kMenuPageFpbDiag) {
		wchar_t wstatus[160]{};
		MultiByteToWideChar(CP_UTF8, 0, g_fpbStatus, -1, wstatus, 160);
		swprintf_s(buf, 192, L"    %s", wstatus[0] ? wstatus : L"-");
		y = SurfWrapDesign(y, cHint, buf, MenuHintGap());
		swprintf_s(buf, 192, UiText(UiId::FpbDiagView,
			L"    视角：%hs  shoulder=%d  xy=%.0f  eyeZ=%.0f"),
			skeeto_fpb::viewcompat::Label(g_fpbViewMode), g_fpbShoulderCached,
			g_fpbViewHoriz, g_fpbViewEyeZ);
		y = SurfWrapDesign(y, cHint, buf, MenuHintGap());
		swprintf_s(buf, 192, UiText(UiId::FpbDiagBody,
			L"    门控=%s  世界锚定=%s  动态=%s  跟随偏航=%s"),
			MenuOnOff(g_fpbGateOpen), MenuOnOff(g_fpbWorldBody),
			MenuOnOff(g_fpb.dynamicAnchor), MenuOnOff(g_fpb.followCameraYaw));
		y = SurfWrapDesign(y, cHint, buf, MenuHintGap());
		wchar_t wmodel[96]{};
		if (g_fpbStudio.modelName[0]) {
			const size_t n = std::strlen(g_fpbStudio.modelName);
			const char* src = g_fpbStudio.modelName;
			if (n > 54) src += n - 54;
			MultiByteToWideChar(CP_UTF8, 0, src, -1, wmodel, 96);
		} else {
			wcsncpy_s(wmodel, _countof(wmodel),
				UiText(UiId::FpbDiagNoModel, L"尚未识别本机MOD"), _TRUNCATE);
		}
		const bool hasProf = g_fpbStudio.modelName[0]
			&& skeeto_fpb::FindProfile(g_fpbProfiles, g_fpbStudio.modelName, g_fpbStudio.checksum);
		swprintf_s(buf, 192, UiText(UiId::FpbDiagModel, L"    本机 MOD：%s"), wmodel);
		y = SurfWrapDesign(y, cHint, buf, MenuHintGap());
		y = SurfWrapDesign(y, cHint, hasProf
			? UiText(UiId::FpbDiagProfYes, L"    本 MOD 校准已保存")
			: UiText(UiId::FpbDiagProfNo, L"    本 MOD 没有单独校准"), MenuHintGap());
		y = SurfWrapDesign(y, cHint, UiText(UiId::FpbDiagCompat,
			L"    模型 MOD 与游戏版本的兼容性取决于实际环境"), MenuHintGap());
		footer();
		return;
	}
	const int itemCount = (g_menuPage == kMenuPageFpb) ? (int)_countof(kFpbMenuItems)
		: (g_menuPage == kMenuPageFpbDynamic) ? (int)_countof(kFpbDynamicMenuItems)
		: (int)_countof(kFpbPosMenuItems);
	for (int digit = 1; digit <= itemCount; ++digit) {
		const FpbMenuItem* item = FpbMenuItemAt(g_menuPage, digit);
		if (!item) break;
		COLORREF color = cText;
		buf[0] = 0;
		switch (item->action) {
		case FpbMenuAction::Toggle:
			swprintf_s(buf, 192, UiText(item->id, item->text), MenuOnOff(g_fpb.enabled));
			color = MenuToggleRgb(g_fpb.enabled);
			break;
		case FpbMenuAction::HideHead:
			swprintf_s(buf, 192, UiText(item->id, item->text), MenuOnOff(g_fpb.hideHead));
			color = MenuToggleRgb(g_fpb.hideHead);
			break;
		case FpbMenuAction::HideArms:
			swprintf_s(buf, 192, UiText(item->id, item->text), MenuOnOff(g_fpb.hideArms));
			color = MenuToggleRgb(g_fpb.hideArms);
			break;
		case FpbMenuAction::TpCompat:
			swprintf_s(buf, 192, UiText(item->id, item->text), MenuOnOff(g_fpb.thirdPersonCompat));
			color = MenuToggleRgb(g_fpb.thirdPersonCompat);
			break;
		case FpbMenuAction::HideLadder:
			swprintf_s(buf, 192, UiText(item->id, item->text), MenuOnOff(g_fpb.hideOnLadder));
			color = MenuToggleRgb(g_fpb.hideOnLadder);
			break;
		case FpbMenuAction::OpenDynamic:
		case FpbMenuAction::OpenPos:
		case FpbMenuAction::OpenDiag:
			wcsncpy_s(buf, _countof(buf), UiText(item->id, item->text), _TRUNCATE);
			break;
		case FpbMenuAction::DynamicToggle:
			swprintf_s(buf, 192, UiText(item->id, item->text), MenuOnOff(g_fpb.dynamicAnchor));
			color = MenuToggleRgb(g_fpb.dynamicAnchor);
			break;
		case FpbMenuAction::FollowYaw:
			swprintf_s(buf, 192, UiText(item->id, item->text), MenuOnOff(g_fpb.followCameraYaw));
			color = MenuToggleRgb(g_fpb.followCameraYaw);
			break;
		case FpbMenuAction::FallbackEye:
			swprintf_s(buf, 192, UiText(item->id, item->text), g_fpb.fallbackEyeHeight);
			color = MenuAdjustLabel(buf, _countof(buf), g_fpbDynAdjustSel == 0, cAdjust);
			break;
		case FpbMenuAction::YawTrim:
			swprintf_s(buf, 192, UiText(item->id, item->text), g_fpb.yawTrim);
			color = MenuAdjustLabel(buf, _countof(buf), g_fpbDynAdjustSel == 1, cAdjust);
			break;
		case FpbMenuAction::BindModel:
		case FpbMenuAction::EraseModel:
			wcsncpy_s(buf, _countof(buf), UiText(item->id, item->text), _TRUNCATE);
			break;
		case FpbMenuAction::Forward:
			swprintf_s(buf, 192, UiText(item->id, item->text), g_fpb.forward);
			color = MenuAdjustLabel(buf, _countof(buf), g_fpbAdjustSel == 0, cAdjust);
			break;
		case FpbMenuAction::Right:
			swprintf_s(buf, 192, UiText(item->id, item->text), g_fpb.right);
			color = MenuAdjustLabel(buf, _countof(buf), g_fpbAdjustSel == 1, cAdjust);
			break;
		case FpbMenuAction::Up:
			swprintf_s(buf, 192, UiText(item->id, item->text), g_fpb.up);
			color = MenuAdjustLabel(buf, _countof(buf), g_fpbAdjustSel == 2, cAdjust);
			break;
		case FpbMenuAction::Step:
			swprintf_s(buf, 192, UiText(item->id, item->text), g_fpb.step);
			break;
		case FpbMenuAction::ResetPos:
			wcsncpy_s(buf, _countof(buf), UiText(item->id, item->text), _TRUNCATE);
			break;
		default:
			color = cMuted;
			break;
		}
		MenuRenumberItem(buf, _countof(buf), digit);
		line(y, color, buf);
		y += lh;
	}
	if (g_menuPage == kMenuPageFpbDynamic && g_fpbMenuNote[0])
		y = SurfWrapDesign(y + 4, RGB(255, 220, 80), g_fpbMenuNote, MenuHintGap());
	footer();
}