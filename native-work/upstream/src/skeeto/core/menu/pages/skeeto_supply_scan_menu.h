#pragma once
#include "menu/pages/skeeto_interact_scan_menu.h"
#include "clientux/scan/skeeto_acid_outline.h"
#include "clientux/scan/skeeto_clientux_scan_kinds.h"
#include "settings/skeeto_scan_outline_settings.h"
#include "clientux/scan/skeeto_clientux_scan.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "clientux/system/skeeto_no_corpse.h"
#include "clientux/system/skeeto_no_corpse_externs.h"
#include "menu/pages/skeeto_local_listen_menu_externs.h"
#include "bus/skeeto_host.h"

enum class SupplyScanMenuAction : unsigned char {
	Toggle, AdjustRadius, AdjustHold, ColorHealth, ColorAmmo, ColorThrow, ColorWeapon, ToggleSound, ToggleFx,
	AdjustLimit, OpenFilter, OpenHud,
};
struct SupplyScanMenuItem { UiId id; const wchar_t* text; SupplyScanMenuAction action; };
inline constexpr SupplyScanMenuItem kSupplyScanMenuItems[] = {
	{UiId::SupplyScanToggle, L"[1] 物资扫描 %s", SupplyScanMenuAction::Toggle},
	{UiId::SupplyScanRadius, L"[2] 扫描半径 【%d】", SupplyScanMenuAction::AdjustRadius},
	{UiId::SupplyScanHold, L"[3] 描边持续 【%d 秒】", SupplyScanMenuAction::AdjustHold},
	{UiId::SupplyScanColorHealth, L"[4] 治疗物资 【%s】  - / + 调节", SupplyScanMenuAction::ColorHealth},
	{UiId::SupplyScanColorAmmo, L"[5] 弹药与升级 【%s】  - / + 调节", SupplyScanMenuAction::ColorAmmo},
	{UiId::SupplyScanColorThrow, L"[6] 投掷物 【%s】  - / + 调节", SupplyScanMenuAction::ColorThrow},
	{UiId::SupplyScanColorWeapon, L"[7] 武器 【%s】  - / + 调节", SupplyScanMenuAction::ColorWeapon},
	{UiId::SupplyScanSound, L"[8] 扫描音效 %s", SupplyScanMenuAction::ToggleSound},
	{UiId::SupplyScanFx, L"[9] 扫描特效 %s", SupplyScanMenuAction::ToggleFx},
	{UiId::SupplyScanLimit, L"[1] 最多保留 【%d】", SupplyScanMenuAction::AdjustLimit},
	{UiId::SupplyScanFilterEntry, L"[2] 物资过滤 【进入设置】", SupplyScanMenuAction::OpenFilter},
	{UiId::SupplyScanHudEntry, L"[3] 扫描结果 HUD 【进入设置】", SupplyScanMenuAction::OpenHud},
};
inline constexpr int SupplyScanMenuCount() { return (int)_countof(kSupplyScanMenuItems); }
inline constexpr int SupplyScanMenuPageCount() {
	return (SupplyScanMenuCount() + kMenuItemsPerPage - 1) / kMenuItemsPerPage;
}
static_assert(SupplyScanMenuCount() == 12 && SupplyScanMenuPageCount() == 2,
	"supply scan settings fill page 1 before page 2");
inline constexpr bool SupplyScanAdjustable(SupplyScanMenuAction action) {
	return action == SupplyScanMenuAction::AdjustRadius || action == SupplyScanMenuAction::AdjustHold
		|| action == SupplyScanMenuAction::AdjustLimit
		|| action == SupplyScanMenuAction::ColorHealth || action == SupplyScanMenuAction::ColorAmmo
		|| action == SupplyScanMenuAction::ColorThrow || action == SupplyScanMenuAction::ColorWeapon;
}
inline const SupplyScanMenuItem* SupplyScanMenuItemAt(int subpage, int digit) {
	if (subpage < 0 || digit < 1 || digit > kMenuItemsPerPage) return nullptr;
	const int index = subpage * kMenuItemsPerPage + digit - 1;
	return index >= 0 && index < SupplyScanMenuCount() ? &kSupplyScanMenuItems[index] : nullptr;
}

struct SupplyScanFilterCatItem { UiId id; const wchar_t* text; int cat; };
inline const SupplyScanFilterCatItem kSupplyScanFilterCatItems[] = {
	{UiId::SupplyScanFilterMedical, L"[1] 医疗道具 【进入设置】", 0},
	{UiId::SupplyScanFilterThrow, L"[2] 投掷物 【进入设置】", 1},
	{UiId::SupplyScanFilterGun, L"[3] 枪械 【进入设置】", 2},
	{UiId::SupplyScanFilterMelee, L"[4] 近战 【进入设置】", 3},
	{UiId::SupplyScanFilterAmmo, L"[5] 弹药与升级 【进入设置】", 4},
};

int SupplyScanCatKindCount(int cat);
const SupplyScanKindDef* SupplyScanFilterKindAt(int cat, int itemIndex);
int SupplyScanFilterPageCount();

extern int g_supplyScanFilterCat;
extern int g_supplyScanSel;

void SupplyScanHudResetPos();
void ClampSupplyScanHud();

bool SupplyScanMenuKey(int digit);
bool SupplyScanMenuAdjust(int direction);

template <class Line, class Rule, class Footer, class OnOff, class Col>
void ClientPerfMenuPaint(Line line, Rule rule, Footer footerNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, COLORREF cMuted, OnOff onoff, Col col) {
	if (g_menuPage != kMenuPageClientPerf) return;
	wchar_t buf[192]{};
	swprintf_s(buf, 192, UiText(UiId::ClientPerfTitle, L"客户端性能预设  v%s"), SKEETO_VERSION_W);
	line(10, cTitle, buf);
	rule();
	int y = 48;
	const int lh = MenuDesignLineH();
	y = SurfWrapDesign(y, cHint, UiText(UiId::ClientPerfHint,
		L"    按组写入 ConVar；关闭还原本组。不含加载提速已管的 mod_load_*。收益因机而异，默认关。"), MenuHintGap());
	const bool host = ListenDetectHost();
	for (int digit = 1; digit <= ClientPerfMenuCount(); ++digit) {
		const ClientPerfMenuItem* item = ClientPerfMenuItemAt(digit);
		if (!item) break;
		const int group = ClientPerfGroupFromAction(item->action);
		const bool locked = item->action == ClientPerfMenuAction::ToggleListenNet && !host;
		const bool on = g_optClientPerf[group];
		swprintf_s(buf, 192, UiText(item->id, item->text), onoff(on));
		MenuRenumberItem(buf, _countof(buf), digit);
		line(y, locked ? cMuted : col(on), buf); y += lh;
		if (item->action == ClientPerfMenuAction::ToggleParticles)
			y = SurfWrapDesign(y, cHint, UiText(UiId::ClientPerfParticlesHint,
				L"    粒子回退倍率与 mat_reduceparticles。"), MenuHintGap());
		else if (item->action == ClientPerfMenuAction::ToggleBones)
			y = SurfWrapDesign(y, cHint, UiText(UiId::ClientPerfBonesHint,
				L"    物理 tick、骨骼混合与 SIMD 相关项。"), MenuHintGap());
		else if (item->action == ClientPerfMenuAction::ToggleRender)
			y = SurfWrapDesign(y, cHint, UiText(UiId::ClientPerfRenderHint,
				L"    阴影 / 雾 / 帧缓冲复制等渲染项。"), MenuHintGap());
		else if (item->action == ClientPerfMenuAction::ToggleSound)
			y = SurfWrapDesign(y, cHint, UiText(UiId::ClientPerfSoundHint,
				L"    声音异步与 dsp_slow_cpu（可能损听感）。"), MenuHintGap());
		else if (item->action == ClientPerfMenuAction::ToggleListenNet)
			y = SurfWrapDesign(y, locked ? cMuted : cHint, locked
				? UiText(UiId::ClientPerfListenNetLocked, L"    仅听服主机可用；当前非主机已锁定。")
				: UiText(UiId::ClientPerfListenNetHint,
					L"    听服 pure/consistency 与 cl_interp_npcs；不改 tick/nb/lerp 主路径。「允许 0 lerp」优先占用 min_interp_ratio。"),
				MenuHintGap());
	}
	footerNav();
}

template <class Line, class Rule, class Footer, class PageNav, class OnOff, class Col>
void SupplyScanMenuPaintBundle(Line line, Rule rule, Footer footerNav, PageNav pageNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, COLORREF cMuted, COLORREF cAdjust, OnOff onoff, Col col) {
	wchar_t buf[192]{};
	if (g_menuPage == kMenuPageSupplyScan) {
		const int pages = SupplyScanMenuPageCount();
		swprintf_s(buf, 192, UiText(UiId::SupplyScanTitle, L"物资扫描，即Survivor Sense (%d/%d)"),
			g_menuSub + 1, pages);
		line(10, cTitle, buf);
		rule();
		int y = 48;
		const int lh = MenuDesignLineH();
		for (int digit = 1; digit <= kMenuItemsPerPage; ++digit) {
			const SupplyScanMenuItem* item = SupplyScanMenuItemAt(g_menuSub, digit);
			if (!item) break;
			const int index = g_menuSub * kMenuItemsPerPage + digit - 1;
			COLORREF color = cText;
			COLORREF swatch = CLR_INVALID;
			buf[0] = 0;
			switch (item->action) {
			case SupplyScanMenuAction::Toggle:
				swprintf_s(buf, 192, UiText(item->id, item->text), onoff(g_optSupplyScan));
				color = col(g_optSupplyScan);
				break;
			case SupplyScanMenuAction::AdjustRadius:
				swprintf_s(buf, 192, UiText(item->id, item->text), g_supplyScanRadius);
				color = MenuAdjustLabel(buf, _countof(buf), g_supplyScanSel == index, cAdjust);
				break;
			case SupplyScanMenuAction::AdjustHold:
				swprintf_s(buf, 192, UiText(item->id, item->text), g_supplyScanHoldSec);
				color = MenuAdjustLabel(buf, _countof(buf), g_supplyScanSel == index, cAdjust);
				break;
			case SupplyScanMenuAction::AdjustLimit:
				swprintf_s(buf, 192, UiText(item->id, item->text), g_supplyScanSlotLimit);
				color = MenuAdjustLabel(buf, _countof(buf), g_supplyScanSel == index, cAdjust);
				break;
			case SupplyScanMenuAction::ColorHealth:
			case SupplyScanMenuAction::ColorAmmo:
			case SupplyScanMenuAction::ColorThrow:
			case SupplyScanMenuAction::ColorWeapon: {
				const int which = (int)item->action - (int)SupplyScanMenuAction::ColorHealth;
				swprintf_s(buf, 192, UiText(item->id, item->text), AcidOutlineColorName(g_supplyScanColor[which]));
				swatch = AcidOutlineColorRgb(g_supplyScanColor[which]);
				color = MenuAdjustLabel(buf, _countof(buf), g_supplyScanSel == index, cAdjust);
				break;
			}
			case SupplyScanMenuAction::ToggleSound:
				swprintf_s(buf, 192, UiText(item->id, item->text), onoff(g_optSupplyScanSound));
				color = col(g_optSupplyScanSound);
				break;
			case SupplyScanMenuAction::ToggleFx:
				swprintf_s(buf, 192, UiText(item->id, item->text), onoff(g_optSupplyScanFx));
				color = col(g_optSupplyScanFx);
				break;
			case SupplyScanMenuAction::OpenFilter:
			case SupplyScanMenuAction::OpenHud:
				wcsncpy_s(buf, _countof(buf), UiText(item->id, item->text), _TRUNCATE);
				color = cText;
				break;
			default:
				buf[0] = 0;
				color = cMuted;
				break;
			}
			MenuRenumberItem(buf, _countof(buf), digit);
			line(y, color, buf);
			if (swatch != CLR_INVALID && !g_menuLayoutDry) {
				const int swatchX = MenuSx(14) + SurfTextW(buf) + MenuSx(8) - MenuSx(0);
				const int size = MenuSy(y + lh - 5) - MenuSy(y);
				SurfColorSwatch(swatchX, MenuSy(y) + 2, size, size, swatch);
			}
			y += lh;
			if (item->action == SupplyScanMenuAction::Toggle)
				y = SurfWrapDesign(y, cHint, UiText(UiId::SupplyScanToggleHint,
					L"    开启后，按下绑定按键才会扫描。控制台绑定：bind <按键> skeeto_supply_scan。"), MenuHintGap());
			else if (item->action == SupplyScanMenuAction::AdjustRadius)
				y = SurfWrapDesign(y, cHint, UiText(UiId::SupplyScanRadiusHint,
					L"    扫描波最远到达的距离。默认 1600，可调 400-3200。"), MenuHintGap());
			else if (item->action == SupplyScanMenuAction::AdjustHold)
				y = SurfWrapDesign(y, cHint, UiText(UiId::SupplyScanHoldHint,
					L"    物资描边保留多久。默认 5 秒，可调 1-15 秒。墙后的物资一样会亮。"), MenuHintGap());
			else if (item->action == SupplyScanMenuAction::AdjustLimit)
				y = SurfWrapDesign(y, cHint, UiText(UiId::SupplyScanLimitHint,
					L"    一次扫描最多同时描边多少件物资。默认 192，可调 32-512。更近的会优先留下。"), MenuHintGap());
			else if (item->action == SupplyScanMenuAction::OpenFilter)
				y = SurfWrapDesign(y, cHint, UiText(UiId::SupplyScanFilterEntryHint,
					L"    默认扫描全部物资。本类全部是这一类自己的总开关，和下面每一项分开。关掉其中一项不会动总开关。"), MenuHintGap());
			else if (item->action == SupplyScanMenuAction::OpenHud)
				y = SurfWrapDesign(y, cHint, UiText(UiId::SupplyScanHudEntryHint,
					L"    这一次扫描到的物资和数量。图标和物资雷达是同一套。默认开启。"), MenuHintGap());
			else if (item->action == SupplyScanMenuAction::ToggleSound)
				y = SurfWrapDesign(y, cHint, UiText(UiId::SupplyScanSoundHint,
					L"    扫描时播放 sound\\skeeto\\scan\\scan.wav。支持松散文件和已挂载 VPK。"), MenuHintGap());
		}
		footerNav();
		pageNav(pages);
	}
	if (g_menuPage == kMenuPageSupplyScanFilter) {
		line(10, cTitle, UiText(UiId::SupplyScanFilterTitle, L"物资过滤"));
		rule();
		int y = 48;
		const int lh = MenuDesignLineH();
		if (g_supplyScanFilterCat < 0) {
			y = SurfWrapDesign(y, cHint, UiText(UiId::SupplyScanFilterHint,
				L"    默认全部扫描。进入某一类后，可以关掉这一类，或只关掉其中几种。"), MenuHintGap());
			for (int i = 0; i < (int)_countof(kSupplyScanFilterCatItems); ++i) {
				const SupplyScanFilterCatItem& item = kSupplyScanFilterCatItems[i];
				wcsncpy_s(buf, _countof(buf), UiText(item.id, item.text), _TRUNCATE);
				MenuRenumberItem(buf, _countof(buf), i + 1);
				line(y, cText, buf);
				y += lh;
			}
		} else {
			const int cat = g_supplyScanFilterCat;
			const int rows = 1 + SupplyScanCatKindCount(cat);
			for (int digit = 1; digit <= kMenuItemsPerPage; ++digit) {
				const int row = g_menuSub * kMenuItemsPerPage + digit - 1;
				if (row >= rows) break;
				if (row == 0) {
					const bool gate = (g_supplyScanCatGate & (1u << cat)) != 0;
					swprintf_s(buf, 192, UiText(UiId::SupplyScanFilterAll, L"[1] 本类全部 %s"), onoff(gate));
					MenuRenumberItem(buf, _countof(buf), digit);
					line(y, col(gate), buf);
				} else {
					const SupplyScanKindDef* def = SupplyScanFilterKindAt(cat, row - 1);
					if (!def) break;
					const bool on = (g_supplyScanFilter & (1ull << (int)(def - kSupplyScanKinds))) != 0;
					swprintf_s(buf, 192, UiText(UiId::SupplyScanFilterRow, L"[1] %s %s"),
						UiText(def->nameId, def->name), onoff(on));
					MenuRenumberItem(buf, _countof(buf), digit);
					line(y, col(on), buf);
				}
				y += lh;
			}
		}
		footerNav();
		pageNav(SupplyScanFilterPageCount());
	}
	if (g_menuPage == kMenuPageSupplyScanHud) {
		swprintf_s(buf, 192, UiText(UiId::SupplyScanHudTitle, L"扫描结果  v%s"), SKEETO_VERSION_W);
		line(10, cTitle, buf); rule();
		int y = 48;
		const int lh = MenuDesignLineH();
		y = SurfWrapDesign(y, cHint, UiText(UiId::SupplyScanHudToggleHint,
			L"    显示这一次扫描到的物资和数量。方向键挪位置，Shift 大步。"), MenuHintGap());
		for (int i = 0; i < SinglePageMenuItemCount(kSupplyScanHudMenuItems); ++i) {
			const int digit = i + 1;
			COLORREF rowColor = cText;
			switch (kSupplyScanHudMenuItems[i].action) {
			case SupplyScanHudMenuAction::Toggle:
				swprintf_s(buf, 192, UiText(UiId::SupplyScanHudToggle, L"[1] 扫描结果 %s"), onoff(g_optSupplyScanHud));
				rowColor = col(g_optSupplyScanHud);
				break;
			case SupplyScanHudMenuAction::AdjustScale:
				swprintf_s(buf, 192, UiText(UiId::SupplyScanHudSize, L"[2] 整体 【%d%%】  `-`/`=`；Shift 调字号 【%d】"),
					g_supplyScanHudScale, g_supplyScanHudFont);
				rowColor = cAdjust;
				break;
			case SupplyScanHudMenuAction::ResetPosition:
				wcsncpy_s(buf, _countof(buf), UiText(UiId::SupplyScanHudReset, L"[3] 复位位置（右侧）"), _TRUNCATE);
				break;
			default:
				buf[0] = L'\0';
				rowColor = cMuted;
				break;
			}
			MenuRenumberItem(buf, _countof(buf), digit);
			line(y, rowColor, buf);
			y += lh + 4;
		}
		footerNav();
	}
}
