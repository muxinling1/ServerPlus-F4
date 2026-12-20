#pragma once
#include "menu/shell/skeeto_menu_page.h"
#include "bus/skeeto_proxy_bridge.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "shared/skeeto_ui_text.h"
#include "skeeto_version.generated.h"
#if !defined(SKEETO_CLIENT_RUNTIME_MENU_IDS)
#include "menu/shell/skeeto_menu_pages.h"
#endif
#include <Windows.h>

#include "settings/skeeto_scan_outline_settings.h"
#include "clientux/scan/skeeto_acid_outline.h"
#include "clientux/scan/skeeto_clientux_scan.h"
#include "clientux/scan/skeeto_alarm_car_glow.h"
enum class CampaignOutlineMenuAction { Car, Witch, TankBody, CarColor, WitchColor, TankBodyColor, Range };
struct CampaignOutlineMenuItem { UiId id; const wchar_t* text; CampaignOutlineMenuAction action; };
inline constexpr CampaignOutlineMenuItem kCampaignOutlineMenuItems[] = {
	{UiId::CampaignOutlineCar, L"[1] Tank 可交互铁描边 %s", CampaignOutlineMenuAction::Car},
	{UiId::CampaignOutlineWitch, L"[2] Witch 常驻描边 %s", CampaignOutlineMenuAction::Witch},
	{UiId::CampaignOutlineTankBody, L"[3] Tank 本体常驻描边 %s", CampaignOutlineMenuAction::TankBody},
	{UiId::CampaignOutlineCarColor, L"[4] 可交互铁颜色 【%s】", CampaignOutlineMenuAction::CarColor},
	{UiId::CampaignOutlineWitchColor, L"[5] Witch 颜色 【%s】", CampaignOutlineMenuAction::WitchColor},
	{UiId::CampaignOutlineTankBodyColor, L"[6] Tank 本体颜色 【%s】", CampaignOutlineMenuAction::TankBodyColor},
	{UiId::CampaignOutlineRange, L"[7] 显示距离 【%d 游戏单位】", CampaignOutlineMenuAction::Range},
};
inline constexpr int CampaignOutlineMenuCount() { return (int)_countof(kCampaignOutlineMenuItems); }
static_assert(CampaignOutlineMenuCount() <= kMenuItemsPerPage, "campaign outline menu exceeds page");


#include "shared/skeeto_client_perf_types.h"
enum class InteractScanMenuAction : unsigned char { Toggle, AdjustRadius, AdjustHold, CycleColor };
struct InteractScanMenuItem { UiId id; const wchar_t* text; InteractScanMenuAction action; };
static constexpr InteractScanMenuItem kInteractScanMenuItems[] = {
	{UiId::InteractScanToggle, L"[1] 可交互物品扫描 %s", InteractScanMenuAction::Toggle},
	{UiId::InteractScanRadius, L"[2] 扫描半径 【%d】", InteractScanMenuAction::AdjustRadius},
	{UiId::InteractScanHold, L"[3] 描边持续 【%d 秒】", InteractScanMenuAction::AdjustHold},
	{UiId::InteractScanColor, L"[4] 描边颜色 【%s】", InteractScanMenuAction::CycleColor},
};
static constexpr int InteractScanMenuCount() { return (int)_countof(kInteractScanMenuItems); }
static_assert(InteractScanMenuCount() <= kMenuItemsPerPage, "interact scan menu exceeds page");
static constexpr bool InteractScanAdjustable(InteractScanMenuAction action) {
	return action == InteractScanMenuAction::AdjustRadius || action == InteractScanMenuAction::AdjustHold;
}
static const InteractScanMenuItem* InteractScanMenuItemAt(int digit) {
	return digit >= 1 && digit <= InteractScanMenuCount() ? &kInteractScanMenuItems[digit - 1] : nullptr;
}



enum class ViewRollMenuAction : unsigned char { Toggle, SelectAngle, SelectSpeed };
struct ViewRollMenuItem { UiId id; const wchar_t* text; ViewRollMenuAction action; };
static constexpr ViewRollMenuItem kViewRollMenuItems[] = {
	{UiId::ViewRollSetupToggle, L"[1] 视角倾斜 %s", ViewRollMenuAction::Toggle},
	{UiId::ViewRollSetupAngle, L"[2] %s倾斜角度 【%d 度】", ViewRollMenuAction::SelectAngle},
	{UiId::ViewRollSetupSpeed, L"[3] %s侧移阈值 【%d】", ViewRollMenuAction::SelectSpeed},
};
static constexpr int ViewRollMenuCount() { return (int)_countof(kViewRollMenuItems); }
static_assert(ViewRollMenuCount() == 3 && ViewRollMenuCount() <= kMenuItemsPerPage,
	"view roll setup must stay one page");
static const ViewRollMenuItem* ViewRollMenuItemAt(int digit) {
	return digit >= 1 && digit <= ViewRollMenuCount() ? &kViewRollMenuItems[digit - 1] : nullptr;
}

enum class ShotgunReloadMenuAction : unsigned char { TogglePump, ToggleAuto };
struct ShotgunReloadMenuItem { UiId id; const wchar_t* text; UiId hintId; const wchar_t* hint; ShotgunReloadMenuAction action; };
static constexpr ShotgunReloadMenuItem kShotgunReloadMenuItems[] = {
	{UiId::TextShotgunReloadPump, L"[1] 单喷自动换弹 %s", UiId::TextShotgunReloadPumpHint, L"    pumpshotgun / shotgun_chrome", ShotgunReloadMenuAction::TogglePump},
	{UiId::TextShotgunReloadAuto, L"[2] 连喷自动换弹 %s", UiId::TextShotgunReloadAutoHint, L"    autoshotgun / shotgun_spas", ShotgunReloadMenuAction::ToggleAuto},
};
static constexpr int ShotgunReloadMenuCount() { return (int)_countof(kShotgunReloadMenuItems); }
static_assert(ShotgunReloadMenuCount() == 2 && ShotgunReloadMenuCount() <= kMenuItemsPerPage,
	"shotgun reload setup must stay one page");
static const ShotgunReloadMenuItem* ShotgunReloadMenuItemAt(int digit) {
	return digit >= 1 && digit <= ShotgunReloadMenuCount() ? &kShotgunReloadMenuItems[digit - 1] : nullptr;
}

enum class DissolveMenuAction : unsigned char { ToggleSi, ToggleCi, CycleType, AdjustMs, ToggleRagClean };
struct DissolveMenuItem { UiId id; const wchar_t* text; DissolveMenuAction action; };
static constexpr DissolveMenuItem kDissolveMenuItems[] = {
	{UiId::DissolveSetupToggleSi, L"[1] 特感 / Tank 粒子消散 %s", DissolveMenuAction::ToggleSi},
	{UiId::DissolveSetupToggleCi, L"[2] 普感 / Witch 粒子消散 %s", DissolveMenuAction::ToggleCi},
	{UiId::DissolveSetupType, L"[3] 消散类型 【%s】", DissolveMenuAction::CycleType},
	{UiId::DissolveSetupMs, L"[4] 消散时长 【%d ms】", DissolveMenuAction::AdjustMs},
	{UiId::DissolveSetupRagClean, L"[5] 粒子消散兼容型清理布偶 %s", DissolveMenuAction::ToggleRagClean},
};
static constexpr int DissolveMenuCount() { return (int)_countof(kDissolveMenuItems); }
static_assert(DissolveMenuCount() == 5 && DissolveMenuCount() <= kMenuItemsPerPage,
	"dissolve setup must stay one page");
static const DissolveMenuItem* DissolveMenuItemAt(int digit) {
	return digit >= 1 && digit <= DissolveMenuCount() ? &kDissolveMenuItems[digit - 1] : nullptr;
}

enum class AcidOutlineMenuAction : unsigned char { Toggle, CycleRadius, CycleWidth, CycleColor };
struct AcidOutlineMenuItem { UiId id; const wchar_t* text; AcidOutlineMenuAction action; };
static constexpr AcidOutlineMenuItem kAcidOutlineMenuItems[] = {
	{UiId::AcidOutlineSetupToggle, L"[1] 口水酸液范围估算轮廓 %s", AcidOutlineMenuAction::Toggle},
	{UiId::AcidOutlineSetupRadius, L"[2] 轮廓半径 【%d】", AcidOutlineMenuAction::CycleRadius},
	{UiId::AcidOutlineSetupWidth, L"[3] 轮廓线宽 【%d px】", AcidOutlineMenuAction::CycleWidth},
	{UiId::AcidOutlineColorOption, L"[4] 轮廓颜色 【%s】", AcidOutlineMenuAction::CycleColor},
};
static constexpr int AcidOutlineMenuCount() { return (int)_countof(kAcidOutlineMenuItems); }
static_assert(AcidOutlineMenuCount() == 4 && AcidOutlineMenuCount() <= kMenuItemsPerPage,
	"acid outline setup must stay one page");
static const AcidOutlineMenuItem* AcidOutlineMenuItemAt(int digit) {
	return digit >= 1 && digit <= AcidOutlineMenuCount() ? &kAcidOutlineMenuItems[digit - 1] : nullptr;
}

enum class AlarmCarGlowMenuAction : unsigned char { Toggle, CycleRange, CycleColor };
struct AlarmCarGlowMenuItem { UiId id; const wchar_t* text; AlarmCarGlowMenuAction action; };
static constexpr AlarmCarGlowMenuItem kAlarmCarGlowMenuItems[] = {
	{UiId::AlarmCarGlowToggle, L"[1] 警报车武装描边 %s", AlarmCarGlowMenuAction::Toggle},
	{UiId::AlarmCarGlowRange, L"[2] 描边距离 【%d 游戏单位】", AlarmCarGlowMenuAction::CycleRange},
	{UiId::AlarmCarGlowColor, L"[3] 描边颜色 【%s】", AlarmCarGlowMenuAction::CycleColor},
};
static constexpr int AlarmCarGlowMenuCount() { return (int)_countof(kAlarmCarGlowMenuItems); }
static_assert(AlarmCarGlowMenuCount() == 3 && AlarmCarGlowMenuCount() <= kMenuItemsPerPage,
	"alarm car glow setup must stay one page");
static const AlarmCarGlowMenuItem* AlarmCarGlowMenuItemAt(int digit) {
	return digit >= 1 && digit <= AlarmCarGlowMenuCount() ? &kAlarmCarGlowMenuItems[digit - 1] : nullptr;
}
static int AlarmCarGlowNormRange(int range) {
	static constexpr int kRanges[] = { 1000, 1500, 2000, 2500, 3000 };
	int best = 2000, bestD = 1 << 30;
	for (int r : kRanges) {
		const int d = range - r;
		const int ad = d < 0 ? -d : d;
		if (ad < bestD) { bestD = ad; best = r; }
	}
	return best;
}
static void MenuCycleAlarmCarGlowRange(int dir) {
	static constexpr int kRanges[] = { 1000, 1500, 2000, 2500, 3000 };
	const int n = (int)_countof(kRanges);
	int idx = 0;
	const int cur = AlarmCarGlowNormRange(g_optAlarmCarGlowRange);
	for (int i = 0; i < n; ++i) if (kRanges[i] == cur) { idx = i; break; }
	idx = (idx + (dir >= 0 ? 1 : n - 1)) % n;
	g_optAlarmCarGlowRange = kRanges[idx];
}
static void MenuCycleAlarmCarGlowColor() {
	g_optAlarmCarGlowColor = (AcidOutlineNormColor(g_optAlarmCarGlowColor) + 1) % kAcidOutlineColorCount;
}

enum class ClientPerfMenuAction : unsigned char {
	ToggleParticles, ToggleBones, ToggleRender, ToggleSound, ToggleListenNet
};
struct ClientPerfMenuItem { UiId id; const wchar_t* text; ClientPerfMenuAction action; };
static constexpr ClientPerfMenuItem kClientPerfMenuItems[] = {
	{UiId::ClientPerfParticles, L"[1] 粒子 / 特效降负载 %s", ClientPerfMenuAction::ToggleParticles},
	{UiId::ClientPerfBones, L"[2] 骨骼 / 物理 / 动画降负载 %s", ClientPerfMenuAction::ToggleBones},
	{UiId::ClientPerfRender, L"[3] 渲染降负载 %s", ClientPerfMenuAction::ToggleRender},
	{UiId::ClientPerfSound, L"[4] 声音优化 %s", ClientPerfMenuAction::ToggleSound},
	{UiId::ClientPerfListenNet, L"[5] 本地服网络插值与服端优化 %s", ClientPerfMenuAction::ToggleListenNet},
};
static constexpr int ClientPerfMenuCount() { return (int)_countof(kClientPerfMenuItems); }
static_assert(ClientPerfMenuCount() == kClientPerfGroupCount && ClientPerfMenuCount() <= kMenuItemsPerPage,
	"client perf menu must match group count");
static const ClientPerfMenuItem* ClientPerfMenuItemAt(int digit) {
	return digit >= 1 && digit <= ClientPerfMenuCount() ? &kClientPerfMenuItems[digit - 1] : nullptr;
}
static int ClientPerfGroupFromAction(ClientPerfMenuAction action) {
	switch (action) {
	case ClientPerfMenuAction::ToggleParticles: return 0;
	case ClientPerfMenuAction::ToggleBones: return 1;
	case ClientPerfMenuAction::ToggleRender: return 2;
	case ClientPerfMenuAction::ToggleSound: return 3;
	case ClientPerfMenuAction::ToggleListenNet: return 4;
	}
	return 0;
}

enum class FreeCamMenuAction : unsigned char {
	Toggle, HideVm, Speed, Flip,
};
struct FreeCamMenuItem { UiId id; const wchar_t* text; FreeCamMenuAction action; };
static constexpr FreeCamMenuItem kFreeCamMenuItems[] = {
	{UiId::FreeCamToggle, L"[1] 自由镜头 %s", FreeCamMenuAction::Toggle},
	{UiId::FreeCamHideVm, L"[2] 隐藏第一人称武器 %s", FreeCamMenuAction::HideVm},
	{UiId::FreeCamSpeed, L"[3] 飞行速度 【%d】  - / + 调节", FreeCamMenuAction::Speed},
	{UiId::FreeCamFlip, L"[4] 立即切换自由镜头", FreeCamMenuAction::Flip},
};
static_assert(_countof(kFreeCamMenuItems) <= kMenuItemsPerPage, "free cam settings stay on one page");
static const FreeCamMenuItem* FreeCamMenuItemAt(int digit) {
	return digit >= 1 && digit <= (int)_countof(kFreeCamMenuItems) ? &kFreeCamMenuItems[digit - 1] : nullptr;
}


enum class SupplyScanHudMenuAction : unsigned char { Toggle, AdjustScale, ResetPosition };
struct SupplyScanHudMenuItem { SupplyScanHudMenuAction action; };
static constexpr SupplyScanHudMenuItem kSupplyScanHudMenuItems[] = {
	{SupplyScanHudMenuAction::Toggle}, {SupplyScanHudMenuAction::AdjustScale},
	{SupplyScanHudMenuAction::ResetPosition},
};
static_assert(_countof(kSupplyScanHudMenuItems) == 3 && _countof(kSupplyScanHudMenuItems) <= kMenuItemsPerPage,
	"supply scan result HUD settings must stay within one numbered page");


enum class RouteProgressHudMenuAction : unsigned char { Toggle, ResetPosition, Diagnostic, CycleMode, ToggleSound };
struct RouteProgressHudMenuItem { RouteProgressHudMenuAction action; };
static constexpr RouteProgressHudMenuItem kRouteProgressHudMenuItems[] = {
	{RouteProgressHudMenuAction::Toggle}, {RouteProgressHudMenuAction::ResetPosition},
	{RouteProgressHudMenuAction::Diagnostic}, {RouteProgressHudMenuAction::CycleMode},
	{RouteProgressHudMenuAction::ToggleSound},
};
static_assert(_countof(kRouteProgressHudMenuItems) == 5 && _countof(kRouteProgressHudMenuItems) <= kMenuItemsPerPage,
	"route progress HUD settings must stay within one numbered page");


enum class KillStreakHudMenuAction : unsigned char {
	Toggle, CycleWindow, ToggleSound, CycleSoundFile, AdjustScale, ResetPosition, CycleStyle
};
struct KillStreakHudMenuItem { KillStreakHudMenuAction action; };
static constexpr KillStreakHudMenuItem kKillStreakHudMenuItems[] = {
	{KillStreakHudMenuAction::Toggle}, {KillStreakHudMenuAction::CycleWindow},
	{KillStreakHudMenuAction::ToggleSound}, {KillStreakHudMenuAction::CycleSoundFile},
	{KillStreakHudMenuAction::ResetPosition}, {KillStreakHudMenuAction::AdjustScale},
	{KillStreakHudMenuAction::CycleStyle},
};
static_assert(_countof(kKillStreakHudMenuItems) == 7 && _countof(kKillStreakHudMenuItems) <= kMenuItemsPerPage,
	"kill streak HUD settings must stay within one numbered page");



enum class HideVanillaHudMenuAction : unsigned char {
	ToggleTeam, ToggleWep, TogglePickup, ToggleProgress, ToggleTips, ToggleAllCore,
};
struct HideVanillaHudMenuItem { HideVanillaHudMenuAction action; };
static constexpr HideVanillaHudMenuItem kHideVanillaHudMenuItems[] = {
	{HideVanillaHudMenuAction::ToggleTeam}, {HideVanillaHudMenuAction::ToggleWep},
	{HideVanillaHudMenuAction::TogglePickup}, {HideVanillaHudMenuAction::ToggleProgress},
	{HideVanillaHudMenuAction::ToggleTips}, {HideVanillaHudMenuAction::ToggleAllCore},
};
static_assert(_countof(kHideVanillaHudMenuItems) == 6 && _countof(kHideVanillaHudMenuItems) <= kMenuItemsPerPage,
	"hide vanilla HUD settings must stay within one numbered page");



enum class EmsHudMenuAction : unsigned char { ToggleHideScript };
struct EmsHudMenuItem { EmsHudMenuAction action; };
static constexpr EmsHudMenuItem kEmsHudMenuItems[] = { {EmsHudMenuAction::ToggleHideScript} };
static_assert(_countof(kEmsHudMenuItems) == 1 && _countof(kEmsHudMenuItems) <= kMenuItemsPerPage,
	"EMS HUD hide settings must stay within one numbered page");



bool InteractScanMenuKey(int digit);
bool InteractScanMenuAdjust(int direction);

template <class Line, class Rule, class Footer, class OnOff, class Col>
void InteractScanMenuPaint(Line line, Rule rule, Footer footerNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, COLORREF cMuted, COLORREF cAdjust, OnOff onoff, Col col) {
	if (g_menuPage != kMenuPageInteractScan) return;
	wchar_t buf[192]{};

line(10, cTitle, UiText(UiId::InteractScanTitle, L"可交互物品扫描"));
rule();
int y = 48;
const int lh = MenuDesignLineH();
for (int digit = 1; digit <= InteractScanMenuCount(); ++digit) {
	const InteractScanMenuItem* item = InteractScanMenuItemAt(digit);
	if (!item) break;
	COLORREF color = cText;
	buf[0] = 0;
	switch (item->action) {
	case InteractScanMenuAction::Toggle:
		swprintf_s(buf, 192, UiText(item->id, item->text), onoff(g_optInteractScan));
		color = col(g_optInteractScan);
		break;
	case InteractScanMenuAction::AdjustRadius:
		swprintf_s(buf, 192, UiText(item->id, item->text), g_interactScanRadius);
		color = g_interactScanSel == digit - 1 ? cAdjust : RGB(180, 220, 255);
		break;
	case InteractScanMenuAction::AdjustHold:
		swprintf_s(buf, 192, UiText(item->id, item->text), g_interactScanHoldSec);
		color = g_interactScanSel == digit - 1 ? cAdjust : RGB(180, 220, 255);
		break;
	case InteractScanMenuAction::CycleColor:
		swprintf_s(buf, 192, UiText(item->id, item->text), AcidOutlineColorName(g_interactScanColor));
		color = AcidOutlineColorRgb(g_interactScanColor);
		break;
	default:
		buf[0] = 0;
		color = cMuted;
		break;
	}
	MenuRenumberItem(buf, _countof(buf), digit);
	line(y, color, buf);
	y += lh;
	if (item->action == InteractScanMenuAction::Toggle)
		y = SurfWrapDesign(y, cHint, UiText(UiId::InteractScanToggleHint,
			L"    开启后按绑定键扫描。控制台：bind <按键> skeeto_interact_scan。描边按钮/门/动态模型/物理与可破坏道具，可误报。不含地上武器物资。音效与特效跟物资扫描开关一致。"), MenuHintGap());
	else if (item->action == InteractScanMenuAction::AdjustRadius)
		y = SurfWrapDesign(y, cHint, UiText(UiId::InteractScanRadiusHint,
			L"    扫描最远距离。默认 2000，可调 400-3200。"), MenuHintGap());
	else if (item->action == InteractScanMenuAction::AdjustHold)
		y = SurfWrapDesign(y, cHint, UiText(UiId::InteractScanHoldHint,
			L"    描边保留多久。默认 6 秒，可调 1-15 秒。隔墙也可见。"), MenuHintGap());
}
if (g_campaignOutlineRejected)
	SurfWrapDesign(y, RGB(255, 56, 56), UiText(UiId::CampaignOutlineUnavailable,
		L"    当前客户端描边接口核验失败，功能未生效。"), MenuHintGap());
footerNav();

}

template <class Line, class Rule, class Footer, class OnOff, class Col>
void AlarmCarGlowMenuPaint(Line line, Rule rule, Footer footerNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, COLORREF cMuted, COLORREF cAdjust, OnOff onoff, Col col) {
	if (!(g_menuPage == kMenuPageAlarmCarGlow)) return;
	wchar_t buf[192]{};

swprintf_s(buf, 192, UiText(UiId::AlarmCarGlowTitle, L"警报车武装描边  v%s"), SKEETO_VERSION_W);
line(10, cTitle, buf);
rule();
int y = 48;
const int lh = MenuDesignLineH();
y = SurfWrapDesign(y, cHint, UiText(UiId::AlarmCarGlowHint,
	L"    只提示仍可触发的警报车；不改触发距离。默认关。"), MenuHintGap());
for (int digit = 1; digit <= AlarmCarGlowMenuCount(); ++digit) {
	const AlarmCarGlowMenuItem* item = AlarmCarGlowMenuItemAt(digit);
	if (!item) break;
	COLORREF color = cText;
	buf[0] = 0;
	switch (item->action) {
	case AlarmCarGlowMenuAction::Toggle:
		swprintf_s(buf, 192, UiText(item->id, item->text), onoff(g_optAlarmCarGlow));
		color = col(g_optAlarmCarGlow);
		break;
	case AlarmCarGlowMenuAction::CycleRange:
		swprintf_s(buf, 192, UiText(item->id, item->text),
			AlarmCarGlowNormRange(g_optAlarmCarGlowRange));
		color = cText;
		break;
	case AlarmCarGlowMenuAction::CycleColor:
		swprintf_s(buf, 192, UiText(item->id, item->text),
			AcidOutlineColorName(g_optAlarmCarGlowColor));
		color = AcidOutlineColorRgb(g_optAlarmCarGlowColor);
		break;
	default:
		color = cMuted;
		break;
	}
	MenuRenumberItem(buf, _countof(buf), digit);
	line(y, color, buf); y += lh;
	if (item->action == AlarmCarGlowMenuAction::Toggle)
		y = SurfWrapDesign(y, cHint, UiText(UiId::AlarmCarGlowToggleHint,
			L"    开启后描边仍可报警的 prop_car_alarm；失效或关功能后清掉。"), MenuHintGap());
	else if (item->action == AlarmCarGlowMenuAction::CycleRange)
		y = SurfWrapDesign(y, cHint, UiText(UiId::AlarmCarGlowRangeHint,
			L"    按 2 或 -/+ 切换 Glow 距离（1000/1500/2000/2500/3000，默认 2000）。"), MenuHintGap());
	else if (item->action == AlarmCarGlowMenuAction::CycleColor)
		y = SurfWrapDesign(y, cHint, UiText(UiId::AlarmCarGlowColorHint,
			L"    按 3 循环调色板；默认橙色。"), MenuHintGap());
}
if (g_alarmCarGlowRejected)
	y = SurfWrapDesign(y, RGB(255, 56, 56), UiText(UiId::AlarmCarGlowUnavailable,
		L"    当前客户端描边接口核验失败，功能未生效。"), MenuHintGap());
else if (g_alarmCarGlowApproxArmed)
	y = SurfWrapDesign(y, RGB(255, 205, 55), UiText(UiId::AlarmCarGlowApproxHint,
		L"    客户端无 m_bDisabled；只认 glass_alarm 车窗，触发后原版会 Disable 它并 Enable 普通玻璃，描边随之清除。"), MenuHintGap());
footerNav();
}

template <class Line, class Rule, class Footer, class OnOff, class Col>
void ViewRollSetupMenuPaint(Line line, Rule rule, Footer footerNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, COLORREF cMuted, COLORREF cAdjust, OnOff onoff, Col col) {
	if (!(g_menuPage == kMenuPageViewRollSetup)) return;
	wchar_t buf[192]{};

swprintf_s(buf, 192, UiText(UiId::ViewRollSetupTitle, L"视角倾斜设置  v%s"), SKEETO_VERSION_W);
line(10, cTitle, buf);
rule();
int y = 52;
const int lh = MenuDesignLineH();
y = SurfWrapDesign(y, cHint,
	UiText(UiId::Text_9d21937e, L"    左右移动时视角轻微倾斜（sv_rollangle / sv_rollspeed；对应工坊 Black Mesa View Tilt）"), MenuHintGap());
for (int i = 0; i < ViewRollMenuCount(); ++i) {
	const ViewRollMenuItem& item = kViewRollMenuItems[i];
	COLORREF color = cMuted;
	buf[0] = 0;
	switch (item.action) {
	case ViewRollMenuAction::Toggle:
		swprintf_s(buf, 192, UiText(item.id, item.text), onoff(g_optLocalViewRoll));
		color = col(g_optLocalViewRoll);
		break;
	case ViewRollMenuAction::SelectAngle:
		swprintf_s(buf, 192, UiText(item.id, item.text),
			L"", g_optLocalViewRollAngle);
		color = MenuAdjustLabel(buf, _countof(buf), g_viewRollAdjSel == 0, cAdjust);
		break;
	case ViewRollMenuAction::SelectSpeed:
		swprintf_s(buf, 192, UiText(item.id, item.text),
			L"", g_optLocalViewRollSpeed);
		color = MenuAdjustLabel(buf, _countof(buf), g_viewRollAdjSel == 1, cAdjust);
		break;
	default:
		break;
	}
	line(y, color, buf); y += lh;
	if (item.action == ViewRollMenuAction::SelectAngle)
		y = SurfWrapDesign(y, cHint,
			UiText(UiId::ViewRollAngleHint, L"    侧移时视角最大倾斜角度。默认 4 度，可调 0–12。选中后按 - / + 调节。"), MenuHintGap());
	else if (item.action == ViewRollMenuAction::SelectSpeed)
		y = SurfWrapDesign(y, cHint,
			UiText(UiId::ViewRollSpeedHint, L"    引擎用侧向移动速度决定何时满倾斜：数值越小越容易歪满，越大普通走位越稳。不是动画快慢。默认 200。选中后按 - / + 调节。"), MenuHintGap());
}
y = SurfWrapDesign(y, cHint,
	UiText(UiId::ViewRollSetupFocusHint, L"    按 2 / 3 选中调节项，再用 - / +。"), MenuHintGap());
footerNav();
}

template <class Line, class Rule, class Footer, class OnOff, class Col>
void DissolveSetupMenuPaint(Line line, Rule rule, Footer footerNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, COLORREF cMuted, COLORREF cAdjust, OnOff onoff, Col col) {
	if (!(g_menuPage == kMenuPageDissolveSetup)) return;
	wchar_t buf[192]{};

swprintf_s(buf, 192, UiText(UiId::DissolveSetupTitle, L"尸体粒子消散设置  v%s"), SKEETO_VERSION_W);
line(10, cTitle, buf);
rule();
int y = 52;
const int lh = MenuDesignLineH();
for (int i = 0; i < DissolveMenuCount(); ++i) {
	const DissolveMenuItem& item = kDissolveMenuItems[i];
	COLORREF color = cMuted;
	buf[0] = 0;
	switch (item.action) {
	case DissolveMenuAction::ToggleSi:
		swprintf_s(buf, 192, UiText(item.id, item.text), onoff(g_optClientCorpseDissolve));
		color = col(g_optClientCorpseDissolve);
		break;
	case DissolveMenuAction::ToggleCi:
		swprintf_s(buf, 192, UiText(item.id, item.text), onoff(g_optClientCorpseDissolveCi));
		color = col(g_optClientCorpseDissolveCi);
		break;
	case DissolveMenuAction::CycleType: {
		const wchar_t* typeName = UiText(UiId::DissolveTypeElectricalLight, L"电气(轻)");
		switch (g_optClientDissolveType) {
		case 0: typeName = UiText(UiId::DissolveTypeNormal, L"普通"); break;
		case 1: typeName = UiText(UiId::DissolveTypeElectrical, L"电气"); break;
		case 3: typeName = UiText(UiId::DissolveTypeCore, L"核心"); break;
		default: break;
		}
		swprintf_s(buf, 192, UiText(item.id, item.text), typeName);
		color = cText;
		break;
	}
	case DissolveMenuAction::AdjustMs:
		swprintf_s(buf, 192, UiText(item.id, item.text), g_optClientDissolveMs);
		color = MenuAdjustLabel(buf, _countof(buf), false, cAdjust);
		break;
	case DissolveMenuAction::ToggleRagClean:
		swprintf_s(buf, 192, UiText(item.id, item.text), onoff(g_optClientDissolveRagClean));
		color = col(g_optClientDissolveRagClean);
		break;
	default:
		break;
	}
	line(y, color, buf); y += lh;
	if (item.action == DissolveMenuAction::CycleType) {
		y = SurfWrapDesign(y, cHint,
			UiText(UiId::DissolveSetupHintType, L"    引擎内置类型。电气 / 电气(轻) 会刷火花粒子；普通偏淡出；核心较少见。按 3 循环。"), MenuHintGap());
		y = SurfWrapDesign(y, cHint,
			UiText(UiId::DissolveSetupHintTracer, L"    消散火花与曳光弹共用 effects/spark：换曳光弹 Mod 就会换消散粒子样式。"), MenuHintGap());
		y = SurfWrapDesign(y, RGB(255, 205, 55),
			UiText(UiId::DissolveHintMats, L"    出现紫白/紫黑格子说明缺消散材质，请更新 Skeeto 预设素材包。"), MenuHintGap());
	} else if (item.action == DissolveMenuAction::AdjustMs) {
		y = SurfWrapDesign(y, cHint,
			UiText(UiId::DissolveSetupHintMs, L"    同时缩放淡出与火花寿命。默认 550 ms。按 - / + 调节。"), MenuHintGap());
	} else if (item.action == DissolveMenuAction::ToggleRagClean) {
		y = SurfWrapDesign(y, cHint,
			UiText(UiId::DissolveSetupHintRagClean, L"    定期执行 cl_destroy_ragdolls，去掉原版布偶渐隐。可单独开启，不要求先开粒子消散；与消散同时开也不冲突。"), MenuHintGap());
	}
}
y = SurfWrapDesign(y, cHint,
	UiText(UiId::DissolveSetupHintCi, L"    普感靠命中 Trace / 死亡坐标匹配（客户端血量/lifeState 不可靠）。Witch 与普感共用开关。"), MenuHintGap());
y = SurfWrapDesign(y, RGB(255, 205, 55),
	UiText(UiId::DissolveHintMutex, L"    尸体粒子消散功能与「战斗增强与视听优化」里的清除普感/特感布偶选项互斥。"), MenuHintGap());
if (ClientUxDissolveBackendFailed())
	y = SurfWrapDesign(y, cMuted,
		UiText(UiId::DissolveHintBackend, L"    当前游戏版本没能打开客户端溶解接口。开关会保留，但不会生成效果。"), MenuHintGap());
y = SurfWrapDesign(y, RGB(255, 205, 55),
	UiText(UiId::DissolveHintServerClear, L"    想使用此功能请勿开启服务器内常见的“死亡清除尸体”功能，二者互斥。"), MenuHintGap());
footerNav();
}

template <class Line, class Rule, class Footer, class OnOff, class Col>
void CampaignOutlineMenuPaint(Line line, Rule rule, Footer footerNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, COLORREF cMuted, COLORREF cAdjust, OnOff onoff, Col col) {
	if (!(g_menuPage == kMenuPageCampaignOutline)) return;
	wchar_t buf[192]{};

line(10, cTitle, UiText(UiId::CampaignOutlineTitle, L"战役危险描边")); rule();
int y = 52; const int lh = MenuDesignLineH();
for (const auto& item : kCampaignOutlineMenuItems) {
	const wchar_t* value = L""; COLORREF color = cText;
	switch (item.action) {
	case CampaignOutlineMenuAction::Car: value = onoff(g_optCampaignTankPropOutline); color = col(g_optCampaignTankPropOutline); break;
	case CampaignOutlineMenuAction::Witch: value = onoff(g_optCampaignWitchOutline); color = col(g_optCampaignWitchOutline); break;
	case CampaignOutlineMenuAction::TankBody: value = onoff(g_optCampaignTankBodyOutline); color = col(g_optCampaignTankBodyOutline); break;
	case CampaignOutlineMenuAction::TankBodyColor: value = AcidOutlineColorName(g_campaignTankBodyColor); break;
	case CampaignOutlineMenuAction::CarColor: value = AcidOutlineColorName(g_campaignTankPropColor); break;
	case CampaignOutlineMenuAction::WitchColor: value = AcidOutlineColorName(g_campaignWitchColor); break;
	case CampaignOutlineMenuAction::Range: break;
	}
	if (item.action == CampaignOutlineMenuAction::Range) swprintf_s(buf, 192, UiText(item.id, item.text), g_campaignOutlineRange);
	else swprintf_s(buf, 192, UiText(item.id, item.text), value);
	line(y, color, buf); y += lh;
}
y = SurfWrapDesign(y, cHint, UiText(UiId::CampaignOutlineHint,
	L"    合作战役与写实模式中存活的本地生还者可用。场上有存活 Tank 时，描边 Tank 可以打的铁，包括警报车、普通车和其他非车模型；没有 Tank 则不显示。Tank 与 Witch 存活时持续描边，惊扰不影响 Witch。Tank 与 Witch 描边不受距离限制；显示距离只作用于可交互铁。预警不受建筑遮挡影响。已有服务器描边保持原样。"), MenuHintGap());
y = SurfWrapDesign(y, cHint, UiText(UiId::CampaignOutlineBindHint,
	L"    可绑定切换：skeeto_tank_prop_outline / skeeto_witch_outline / skeeto_tank_outline；带 0 或 1 参数可直接关闭或开启。"), MenuHintGap());
if (g_campaignOutlineRejected) SurfWrapDesign(y, RGB(255,90,90), UiText(UiId::CampaignOutlineUnavailable, L"    当前客户端描边接口核验失败，功能未生效。"), MenuHintGap());
footerNav();
}

template <class Line, class Rule, class Footer, class OnOff, class Col>
void AcidOutlineSetupMenuPaint(Line line, Rule rule, Footer footerNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, COLORREF cMuted, COLORREF cAdjust, OnOff onoff, Col col) {
	if (!(g_menuPage == kMenuPageAcidOutlineSetup)) return;
	wchar_t buf[192]{};

swprintf_s(buf, 192, UiText(UiId::AcidOutlineSetupTitle, L"口水酸液范围估算轮廓设置  v%s"), SKEETO_VERSION_W);
line(10, cTitle, buf);
rule();
int y = 52;
const int lh = MenuDesignLineH();
for (int i = 0; i < AcidOutlineMenuCount(); ++i) {
	const AcidOutlineMenuItem& item = kAcidOutlineMenuItems[i];
	COLORREF color = cMuted;
	buf[0] = 0;
	switch (item.action) {
	case AcidOutlineMenuAction::Toggle:
		swprintf_s(buf, 192, UiText(item.id, item.text), onoff(g_optClientAcidOutline));
		color = col(g_optClientAcidOutline);
		break;
	case AcidOutlineMenuAction::CycleRadius:
		swprintf_s(buf, 192, UiText(item.id, item.text),
			AcidOutlineNormRadius(g_optClientAcidOutlineRadius));
		color = cText;
		break;
	case AcidOutlineMenuAction::CycleWidth:
		swprintf_s(buf, 192, UiText(item.id, item.text), g_optClientAcidOutlineWidth);
		color = cText;
		break;
	case AcidOutlineMenuAction::CycleColor:
		swprintf_s(buf, 192, UiText(item.id, item.text),
			AcidOutlineColorName(g_optClientAcidOutlineColor));
		color = AcidOutlineColorRgb(g_optClientAcidOutlineColor);
		break;
	default:
		break;
	}
	line(y, color, buf); y += lh;
	if (item.action == AcidOutlineMenuAction::Toggle) {
		y = SurfWrapDesign(y, cHint,
			UiText(UiId::AcidOutlineHint, L"    纯客户端：按 insect_swarm 火焰节点估算地面范围（不改伤害）。与「酸液残留」倒计时独立。"), MenuHintGap());
	} else if (item.action == AcidOutlineMenuAction::CycleRadius) {
		y = SurfWrapDesign(y, cHint,
			UiText(UiId::AcidOutlineRadiusHint, L"    按 2 或 -/+ 切换（60/75/90/105，默认 75；待校准）。"), MenuHintGap());
	} else if (item.action == AcidOutlineMenuAction::CycleWidth) {
		y = SurfWrapDesign(y, cHint,
			UiText(UiId::AcidOutlineWidthHint, L"    按 3 切换（1/2/3/4，默认 3）。"), MenuHintGap());
	} else if (item.action == AcidOutlineMenuAction::CycleColor) {
		y = SurfWrapDesign(y, cHint,
			UiText(UiId::AcidOutlineColorHint, L"    按 4 切换颜色。"), MenuHintGap());
	}
}
y = SurfWrapDesign(y, RGB(255, 205, 55),
	UiText(UiId::AcidOutlinePluginWarning,
		L"    注意：服务器若安装了“修复口水范围与伤害”的插件，Skeeto 显示范围通常会偏大。此类插件通常只缩小服务器的伤害判定，不修改同步的酸液节点；客户端无法获知缩小比例，因此不建议在这类服务器开启。"), MenuHintGap());
y = SurfWrapDesign(y, cHint,
	UiText(UiId::AcidOutlineBindHint,
		L"    可绑定切换：bind <按键> skeeto_acid_outline_toggle。命令支持 0|1 参数；不带参数时切换开关。"), MenuHintGap());
footerNav();
}

template <class Line, class Rule, class Footer, class OnOff, class Col>
void ShotgunReloadMenuPaint(Line line, Rule rule, Footer footerNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, COLORREF cMuted, COLORREF cAdjust, OnOff onoff, Col col) {
	if (!(g_menuPage == kMenuPageShotgunReload)) return;
	wchar_t buf[192]{};

swprintf_s(buf, 192, UiText(UiId::TextShotgunReloadPage, L"霰弹枪自动换弹  v%s"), SKEETO_VERSION_W);
line(10, cTitle, buf);
rule();
int y = 48;
y = SurfWrapDesign(y, cHint, UiText(UiId::TextShotgunReloadHint, L"    手持霰弹枪时按 200-300ms 随机间隔合成换弹键边沿；弹匣满时按键被忽略，无副作用"), MenuHintGap());
for (int i = 0; i < ShotgunReloadMenuCount(); ++i) {
	const ShotgunReloadMenuItem& item = kShotgunReloadMenuItems[i];
	const bool on = item.action == ShotgunReloadMenuAction::TogglePump
		? g_optShotgunReloadPump : g_optShotgunReloadAuto;
	swprintf_s(buf, 192, UiText(item.id, item.text), onoff(on));
	line(y, col(on), buf); y += MenuDesignLineH();
	line(y, cHint, UiText(item.hintId, item.hint)); y += MenuDesignLineH();
}
footerNav();
}


bool ClientUxScanMenuKey(int digit);
bool ClientUxScanMenuAdjust(int direction);

