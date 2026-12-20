#pragma once
#include "menu/pages/skeeto_local_listen_menu.h"
#include "clientux/system/skeeto_dsp_lock.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"
#include "bus/skeeto_hub_menu_externs.h"
#include "clientux/system/skeeto_screenfade_externs.h"

bool AudioClientMenuKey(int digit);
bool AudioClientMenuAdjust(int direction);

template <class Line, class Rule, class Footer, class OnOff, class Col>
void GunFeelMenuPaint(Line line, Rule rule, Footer footerNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, COLORREF cMuted, COLORREF cAdjust, OnOff onoff, Col col) {
	if (g_menuPage != kMenuPageGunFeel) return;
	wchar_t buf[192]{};
	swprintf_s(buf, 192, UiText(UiId::ScriptGunFeelTitle, L"枪声听感增强  v%s"), SKEETO_VERSION_W);
	line(10, cTitle, buf);
	rule();
	int y = 48;
	const int lh = MenuDesignLineH();
	static const UiTextEntry kPresets[] = {
		{UiId::ScriptGunFeelPunch, L"冲击"}, {UiId::ScriptGunFeelLow, L"低频"},
		{UiId::ScriptGunFeelTail, L"短尾"}, {UiId::ScriptGunFeelBright, L"亮瞬态"},
	};
	const int preset = g_gunFeelPreset >= 0 && g_gunFeelPreset <= 3 ? g_gunFeelPreset : 0;
	y = SurfWrapDesign(y, cHint, UiText(UiId::ScriptGunFeelHint,
		L"    保留原版开火声，再叠一层明显变调的额外枪声。冲击更高，低频更沉，短尾会再跟一声，亮瞬态更尖。四种处理对所有枪相同。与「优化听声辨位」互斥，可与枪声房间混响同时开。默认关闭。"), MenuHintGap());
	for (int i = 0; i < SinglePageMenuItemCount(kGunFeelMenuItems); ++i) {
		const int digit = i + 1;
		COLORREF rowColor = cText;
		switch (kGunFeelMenuItems[i].action) {
		case GunFeelMenuAction::ToggleEnabled:
			swprintf_s(buf, 192, UiText(UiId::ScriptGunFeelMaster, L"[1] 枪声听感增强 %s"), onoff(g_optGunFeel));
			rowColor = col(g_optGunFeel);
			break;
		case GunFeelMenuAction::CyclePreset:
			swprintf_s(buf, 192, UiText(UiId::ScriptGunFeelPreset, L"[2] 处理方法 【%s】"),
				UiText(kPresets[preset].id, kPresets[preset].chinese));
			rowColor = MenuChoiceLabel(buf, _countof(buf), digit, cAdjust);
			break;
		case GunFeelMenuAction::AdjustGain:
			swprintf_s(buf, 192, UiText(UiId::ScriptGunFeelGain, L"[3] 叠层强度 【%d%%】"), g_gunFeelGain);
			rowColor = MenuChoiceLabel(buf, _countof(buf), digit, cAdjust);
			break;
		default:
			buf[0] = L'\0';
			rowColor = cMuted;
			break;
		}
		MenuRenumberItem(buf, _countof(buf), digit);
		line(y, rowColor, buf);
		y += lh;
	}
	footerNav();
}

template <class Line, class Rule, class Footer, class OnOff, class Col>
void DspLockMenuPaint(Line line, Rule rule, Footer footerNav,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, COLORREF cMuted, OnOff onoff, Col col) {
	if (g_menuPage != kMenuPageDspLock) return;
	wchar_t buf[192]{};
	swprintf_s(buf, 192, UiText(UiId::Text_f4ca14f3, L"优化听声辨位  v%s"), SKEETO_VERSION_W);
	line(10, cTitle, buf);
	rule();
	int y = 48;
	const int lh = MenuDesignLineH();
	y = SurfWrapDesign(y, cHint, UiText(UiId::Text_30e4c247, L"关闭空间混响与回声等环境音效果；关闭选项后恢复启用前的值。"), MenuHintGap());
	y += 4;
	for (int i = 0; i < SinglePageMenuItemCount(kDspLockMenuItems); ++i) {
		const int digit = i + 1;
		COLORREF rowColor = cText;
		switch (kDspLockMenuItems[i].action) {
		case DspLockMenuAction::ToggleLock:
			swprintf_s(buf, 192, UiText(UiId::Text_3c038245, L"[1] 关闭空间混响与回声环境音 %s"), onoff(g_optClientDspLock));
			rowColor = col(g_optClientDspLock);
			break;
		case DspLockMenuAction::ToggleOff:
			swprintf_s(buf, 192, UiText(UiId::Text_b93f7f8f, L"[2] 一并关闭整体音效处理 %s"), onoff(g_optClientDspOff));
			rowColor = g_optClientDspLock ? col(g_optClientDspOff) : cMuted;
			break;
		default:
			buf[0] = L'\0';
			rowColor = cMuted;
			break;
		}
		MenuRenumberItem(buf, _countof(buf), digit);
		line(y, rowColor, buf);
		y += lh;
		if (kDspLockMenuItems[i].action == DspLockMenuAction::ToggleLock) {
			y = SurfWrapDesign(y, cHint,
				UiText(UiId::Text_807e1111, L"    对应原版 dsp_volume 0。原版在切换环境（例如从室内走到室外）时会把它改回去，本选项会立即改回并保持关闭。"), MenuHintGap());
			float dbgVal = 0.f;
			if (g_optClientDspLock && DspLockShowVolume(&dbgVal)) {
				swprintf_s(buf, 192, UiText(UiId::Text_fbf07a08, L"    当前 dsp_volume=%.3f%s"), (double)dbgVal,
					dbgVal < 0.0005f ? L"" : UiText(UiId::Text_b6f11fd9, L"（未生效）"));
				line(y, dbgVal < 0.0005f ? col(true) : RGB(255, 80, 80), buf);
				y += lh;
			}
		} else if (kDspLockMenuItems[i].action == DspLockMenuAction::ToggleOff) {
			y = SurfWrapDesign(y, cHint,
				UiText(UiId::Text_12a07633, L"    对应原版 dsp_off 1：在上一项的基础上把整体音效处理也一起关掉，效果更彻底；需先开启 [1]。"), MenuHintGap());
			float dbgVal = 0.f;
			if (g_optClientDspLock && g_optClientDspOff && DspLockShowOff(&dbgVal)) {
				swprintf_s(buf, 192, UiText(UiId::Text_7571b721, L"    当前 dsp_off=%.3f%s"), (double)dbgVal,
					dbgVal > 0.5f ? L"" : UiText(UiId::Text_b6f11fd9, L"（未生效）"));
				line(y, dbgVal > 0.5f ? col(true) : RGB(255, 80, 80), buf);
				y += lh;
			}
		}
	}
	footerNav();
}