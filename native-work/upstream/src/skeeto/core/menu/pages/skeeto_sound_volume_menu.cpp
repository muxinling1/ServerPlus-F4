#include "menu/pages/skeeto_sound_volume_menu.h"
#include "clientux/system/skeeto_sound_volume_runtime.h"
#include "bus/skeeto_hub_menu_externs.h"
#include "platform/skeeto_background.h"
#include "platform/skeeto_background_externs.h"
#include "settings/skeeto_clientux_settings.h"
#include "clientux/system/skeeto_screenfade_externs.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"

unsigned long MenuOutlineTipFont(unsigned long* slot, int* epoch);

bool SoundVolumeMenuAdjust(int direction) {
	if (g_menuPage != kMenuPageSoundVolume) return false;
	if (SoundVolumeSelectionVisible(g_menuSub, g_soundVolumeMenuSel))
		MenuAdjustSoundVolume(direction * g_optClientSoundVolStep);
	else if (SoundVolumeAuxSelectionVisible(g_menuSub, g_soundVolumeAuxSel))
		MenuAdjustAudioMixerAux(direction * SoundVolumeAuxSelectedStep(g_soundVolumeAuxSel));
	else return false;
	return true;
}


bool SoundVolumeMenuKey(int digit) {
	if (g_menuPage != kMenuPageSoundVolume) return false;

if (digit == 0) {
	g_menuPage = 0;
	g_menuSub = 1;
	EngClientCmd("play buttons/button11");
	return true;
}
if (g_menuSub == 0 && digit == 1) {
	g_optClientSoundVolume = !g_optClientSoundVolume;
	AudioMixerPushConVars();
	Log("menu: clientSoundVolume=%d", g_optClientSoundVolume ? 1 : 0);
	SaveSettings();
	EngClientCmd("play buttons/button14");
	return true;
}
if (g_menuSub == 0 && digit == 2) {
	CycleSoundVolStep(+1);
	SaveSettings();
	Log("menu: clientSoundVolStep=%d", g_optClientSoundVolStep);
	EngClientCmd("play buttons/button14");
	return true;
}
if (digit >= 1 && digit <= kMenuItemsPerPage) {
	const SoundVolumeMenuItem* slider = SoundVolumeMenuItemAt(g_menuSub, digit - 1);
	if (slider) {
		const int selected = slider->settingIndex;
		if (selected == g_soundVolumeMenuSel) {
			int* value = SoundVolumePercentPtr(selected);
			if (value) *value = 100;
			ClientUxSettingsClampVolumes();
			AudioMixerPushConVars();
			SaveSettings();
		} else {
			g_soundVolumeMenuSel = selected;
			g_soundVolumeAuxSel = -1;
		}
		EngClientCmd("play buttons/button14");
		return true;
	}
}
const SoundVolumeAuxMenuItem* item = SoundVolumeAuxMenuItemAt(g_menuSub, digit - 1);
if (!item) return true;
switch (item->action) {
case SoundVolumeAuxAction::OpenDspLock:
	g_menuPage = kMenuPageDspLock;
	g_menuSub = 0;
	EngClientCmd("play buttons/button14");
	return true;
case SoundVolumeAuxAction::AdjustHitFeedback:
	if (g_soundVolumeAuxSel == item->selectionIndex) {
		g_optSfxVol = 100;
		AudioMixerPushConVars();
		SaveSettings();
	} else { g_soundVolumeAuxSel = item->selectionIndex; g_soundVolumeMenuSel = -1; }
	EngClientCmd("play buttons/button14");
	return true;
case SoundVolumeAuxAction::AdjustBackground:
	if (g_soundVolumeAuxSel == item->selectionIndex) {
		g_backgroundVolume = 100;
		SkeetoBackgroundSetVolume(g_backgroundVolume);
		BackgroundPushVolumeConVar(g_backgroundVolume);
		SaveSettings();
	} else { g_soundVolumeAuxSel = item->selectionIndex; g_soundVolumeMenuSel = -1; }
	EngClientCmd("play buttons/button14");
	return true;
case SoundVolumeAuxAction::AdjustSafeMusic:
	if (g_soundVolumeAuxSel == item->selectionIndex) {
		*SafeMusicVolumePtr() = 100;
		AudioMixerPushConVars(); SaveSettings();
	} else { g_soundVolumeAuxSel = item->selectionIndex; g_soundVolumeMenuSel = -1; }
	EngClientCmd("play buttons/button14");
	return true;
case SoundVolumeAuxAction::AdjustLastMusic:
	if (g_soundVolumeAuxSel == item->selectionIndex) {
		LastMusicResetVolume();
	} else { g_soundVolumeAuxSel = item->selectionIndex; g_soundVolumeMenuSel = -1; }
	SaveSettings();
	MenuMarkDirty();
	return true;
}
return true;
}

void SoundVolumeMenuPaintPage(const SoundVolumePaintCallbacks& paint,
	COLORREF cTitle, COLORREF cText, COLORREF cHint, COLORREF cAdjust) {
	const auto line = [&](int y, COLORREF color, const wchar_t* text) { paint.line(paint.context, y, color, text); };
	const auto rule = [&] { paint.rule(paint.context); };
	const auto footerNav = [&] { paint.footer(paint.context); };
	const auto onoff = paint.onoff;
	const auto col = paint.color;
	if (g_menuPage != kMenuPageSoundVolume) return;
	wchar_t buf[192]{};
	const int subN = SoundVolumeMenuPageCount();
swprintf_s(buf, 192, UiText(UiId::SoundVolumeTitle, L"更强大的音量调节系统 (%d/%d)  v%s"),
	g_menuSub + 1, subN, SKEETO_VERSION_W);
line(10, cTitle, buf);
rule();
int y = 48;
const int lh = MenuDesignLineH();
y = SurfWrapDesign(y, RGB(255, 220, 80),
	UiText(UiId::SoundVolumeEngineCapNote, L"由于引擎限制暂无法做到100%以上的调节。但是可以通过拉高游戏音量并降低其他不想要的音量来达到提高某一项音量凸出感的效果。"), MenuHintGap());
if (g_menuSub == 0) {
	swprintf_s(buf, 192, UiText(UiId::SoundVolumeMaster, L"[1] 分类音量调节（总开关） %s"), onoff(g_optClientSoundVolume));
	line(y, col(g_optClientSoundVolume), buf);
	y += lh;
	y = SurfWrapDesign(y, cHint,
		UiText(UiId::SoundVolumeMasterHint, L"    只控制各页的分类音量。关闭后这些声音保持原样。不影响听声辨位、命中反馈、背景和音乐。"), MenuHintGap());
	swprintf_s(buf, 192, UiText(UiId::SoundVolumeStep, L"[2] 音量调节步进 【%d%%】"), g_optClientSoundVolStep);
	line(y, cText, buf);
	y += lh;
	y = SurfWrapDesign(y, cHint,
		UiText(UiId::SoundVolumeStepHint, L"    按数字切换：1% / 5% / 10% / 20%，默认 1%。分类音量、主菜单 UI 音量与本模块内命中反馈音量共用。"), MenuHintGap());
}
bool sawSlider = false;
for (int row = g_menuSub == 0 ? kSoundVolumeMainControlRows : 0; row < kMenuItemsPerPage; ++row) {
	const SoundVolumeMenuItem* item = SoundVolumeMenuItemAt(g_menuSub, row);
	const SoundVolumeAuxMenuItem* aux = SoundVolumeAuxMenuItemAt(g_menuSub, row);
	if (!item && !aux) break;
	if (item) {
		sawSlider = true;
		int* value = SoundVolumePercentPtr(item->settingIndex);
		swprintf_s(buf, 192, UiText(item->labelId, item->label), value ? *value : 100);
		MenuRenumberItem(buf, _countof(buf), row + 1);
		line(y, MenuAdjustLabel(buf, _countof(buf), item->settingIndex == g_soundVolumeMenuSel, cAdjust), buf);
	} else {
		switch (aux->action) {
		case SoundVolumeAuxAction::OpenDspLock:
			swprintf_s(buf, 192, UiText(aux->labelId, aux->label), onoff(g_optClientDspLock));
			break;
		case SoundVolumeAuxAction::AdjustHitFeedback:
			swprintf_s(buf, 192, UiText(aux->labelId, aux->label), g_optSfxVol);
			break;
		case SoundVolumeAuxAction::AdjustBackground:
			swprintf_s(buf, 192, UiText(aux->labelId, aux->label), g_backgroundVolume);
			break;
		case SoundVolumeAuxAction::AdjustSafeMusic:
			swprintf_s(buf, 192, UiText(aux->labelId, aux->label), SafeMusicOptions().volume);
			break;
		case SoundVolumeAuxAction::AdjustLastMusic:
			swprintf_s(buf, 192, UiText(aux->labelId, aux->label), LastMusicMenuOptions().volume);
			break;
		default:
			buf[0] = L'\0';
			break;
		}
		MenuRenumberItem(buf, _countof(buf), row + 1);
		const COLORREF color = aux->selectionIndex >= 0
			? MenuAdjustLabel(buf, _countof(buf), aux->selectionIndex == g_soundVolumeAuxSel, cAdjust)
			: cText;
		line(y, color, buf);
	}
	y += lh;
	y = SurfWrapDesign(y, cHint, UiText(item ? item->hintId : aux->hintId, item ? item->hint : aux->hint), MenuHintGap());
}
if (sawSlider) {
	y = SurfWrapDesign(y, cAdjust,
		UiText(UiId::SoundVolumeHint, L"音量范围 0% 到 100%。再按已选数字回到 100%。需先打开分类音量总开关。"), MenuHintGap());
}
if (g_menuSub == 0) {
	y = SurfWrapDesign(y, cHint,
		UiText(UiId::SoundVolumeHubHint, L"→ 继续后面的音量项。听声辨位、命中反馈、背景和音乐跟在分类音量后面。"), MenuHintGap());
	y = SurfWrapDesign(y, cHint,
		UiText(UiId::SoundVolumeModHint, L"同一路径替换过的工坊音效会一起变；改到别的目录则不会。"), MenuHintGap());
}
MenuNoteBottom(g_menuContentBottom + MenuDesignLineH() + 10);
if (!g_menuLayoutDry) {
	const wchar_t* tip = (g_menuSub <= 0)
		? UiText(UiId::Text_b825dd88, L"→ 下一页（→键）")
		: (g_menuSub >= subN - 1
			? UiText(UiId::Text_465c2dbc, L"← 上一页（←键）")
			: UiText(UiId::Text_240b755c, L"←/→ 翻页（方向键）"));
	static unsigned long s_soundVolTipFont = 0;
	static int s_soundVolTipFontEpoch = 0;
	const unsigned long useFont = MenuOutlineTipFont(&s_soundVolTipFont, &s_soundVolTipFontEpoch);
	const int tipY = MenuSy(g_menuFrameDesignH - MenuFooterReserve() - MenuDesignLineH());
	const int tipX = MenuSx(14);
	const int tipMaxR = MenuSx(MenuFrameDesignW() - 14);
	int drawX = tipX;
	const int tipW = SurfTextWFont(useFont, tip);
	if (drawX + tipW > tipMaxR) drawX = tipMaxR - tipW;
	if (drawX < tipX) drawX = tipX;
	SurfTextAt(useFont, drawX, tipY, RGB(255, 56, 56), tip);
}
footerNav();

}
