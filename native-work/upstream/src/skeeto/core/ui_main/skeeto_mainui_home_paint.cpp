#include "ui_main/skeeto_mainui_home_paint.h"

#include "ui_main/skeeto_mainui_shell_state.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "bus/skeeto_host.h"
#include "ui_main/skeeto_mainui_paint_state.h"
#include "platform/skeeto_background.h"
#include "platform/skeeto_career.h"
#include "settings/skeeto_clientux_settings.h"
#include "shared/skeeto_ui_text.h"
#include "ui_main/skeeto_mainui_editor.h"
#include "ui_main/skeeto_mainui_editor_host.h"
#include "ui_main/skeeto_mainui_home_view.h"
#include "ui_main/skeeto_mainui_hub.h"
#include "ui_main/skeeto_mainui_layout.h"
#include "ui_main/skeeto_mainui_shortcuts.h"
#include "ui_main/skeeto_mainui_slot_paint.h"

#include <cstring>

struct MainUiCampaign {
	const char* map;
	UiTextEntry name;
};

static const MainUiCampaign kMainUiCampaigns[] = {
	{"c1m1_hotel", {UiId::MainUiMap0, L"死亡中心"}},
	{"c2m1_highway", {UiId::MainUiMap1, L"黑色狂欢节"}},
	{"c3m1_plankcountry", {UiId::MainUiMap2, L"沼泽激战"}},
	{"c4m1_milltown_a", {UiId::MainUiMap3, L"暴风骤雨"}},
	{"c5m1_waterfront", {UiId::MainUiMap4, L"教区"}},
	{"c6m1_riverbank", {UiId::MainUiMap5, L"短暂时刻"}},
	{"c7m1_docks", {UiId::MainUiMap6, L"牺牲"}},
	{"c8m1_apartment", {UiId::MainUiMap7, L"毫不留情"}},
	{"c9m1_alleys", {UiId::MainUiMap8, L"坠机险途"}},
	{"c10m1_caves", {UiId::MainUiMap9, L"死亡丧钟"}},
	{"c11m1_greenhouse", {UiId::MainUiMap10, L"静寂时分"}},
	{"c12m1_hilltop", {UiId::MainUiMap11, L"血腥收获"}},
	{"c13m1_alpinecreek", {UiId::MainUiMap12, L"刺骨寒溪"}},
	{"c14m1_junkyard", {UiId::MainUiMap13, L"临死一搏"}},
};
static_assert(sizeof(kMainUiCampaigns) / sizeof(kMainUiCampaigns[0]) == 14, "mainmenu campaign tiers");
COLORREF MainUiAccentColor() {
	static const COLORREF colors[] = {RGB(255,199,86),RGB(105,222,235),RGB(137,224,175),RGB(223,164,245),RGB(255,153,125),RGB(238,240,245)};
	return colors[g_mainUiAccent >= 0 && g_mainUiAccent < 6 ? g_mainUiAccent : 0];
}
COLORREF MainUiBackdropColor(COLORREF accent){return g_mainUiBackdropFollow?RGB(GetRValue(accent)/4,GetGValue(accent)/4,GetBValue(accent)/4):(COLORREF)g_mainUiBackdropRgb;}
struct MainUiMode { const char* id; UiTextEntry title; bool solo; const char* team; };
static const MainUiMode kMainUiModes[] = {
	{"coop",{UiId::MainUiModeCoop,L"战役"},true,nullptr},
	{"realism",{UiId::MainUiModeRealism,L"写实"},true,nullptr},
	{"versus",{UiId::MainUiModeVersus,L"对抗"},false,"teamversus"},
	{"mutation12",{UiId::MainUiModeRealismVersus,L"写实对抗"},false,"teammutation12"},
	{"survival",{UiId::MainUiModeSurvival,L"生存"},true,nullptr},
	{"mutation15",{UiId::MainUiModeSurvivalVersus,L"生存对抗"},false,"teammutation15"},
	{"scavenge",{UiId::MainUiModeScavenge,L"清道夫"},false,"teamscavenge"},
	{nullptr,{UiId::MainUiModeMutation,L"突变"},false,nullptr},
};
int MainUiFlyoutItems(MainUiFlyItem* items) {

	if (!items) return 0;
    if(g_mainUiFlyout==14){
        for(int i=0;i<14;++i)items[i]={kMainUiCampaigns[i].name,kMainUiCampaigns[i].map,nullptr,true};
        return 14;
    }
	if (g_mainUiFlyout >= 0 && g_mainUiFlyout < 7) {
		const auto& mode = kMainUiModes[g_mainUiFlyout];
		items[0]={{UiId::MainUiQuickMatch,L"快速匹配"},"QuickMatch_",mode.id};
		items[1]={{UiId::MainUiCustomMatch,L"联机游戏"},"CustomMatch_",mode.id};
		items[2]={{UiId::MainUiFriendsMatch,L"与好友游戏"},"FriendsMatch_",mode.id};
		items[3]={{UiId::MainUiGroupServer,L"Steam 组服务器"},"GroupServer_",mode.id};
		int n=4;
		if (mode.solo) items[n++]={{UiId::MainUiSoloMode,L"单人游戏"},"SoloPlay_",mode.id};
		if (mode.team) items[n++]={{UiId::MainUiTeamMatch,L"团队游戏"},"FriendsMatch_",mode.team};
		if (g_mainUiFlyout == 4) items[n++]={{UiId::MainUiLeaderboards,L"生还者榜单"},"Leaderboards_survival",nullptr};
		return n;
	}
	static const MainUiFlyItem mutation[] = {
		{{UiId::MainUiChooseMutation,L"选择突变模式"},"ChooseChallengeMode",nullptr},
		{{UiId::MainUiCurrentMutation,L"游玩当前突变"},nullptr,nullptr},
		{{UiId::MainUiMutationSpecialDelivery,L"特感速递"},"SoloPlay_community1",nullptr},
		{{UiId::MainUiMutationHardEight,L"绝境求生"},"SoloPlay_mutation4",nullptr},
		{{UiId::MainUiMutationLoneGunman,L"孤胆枪手"},"SoloPlay_mutation17",nullptr},
	};
	static const MainUiFlyItem options[] = {
		{{UiId::MainUiVideo,L"视频设置"},"Video",nullptr},
		{{UiId::MainUiAudio,L"音频设置"},"Audio",nullptr},
		{{UiId::MainUiKeyboardMouse,L"键盘 / 鼠标"},"KeyboardMouse",nullptr},
		{{UiId::MainUiMultiplayer,L"多人游戏设置"},"MultiplayerSettings",nullptr},
		{{UiId::MainUiSteamController,L"Steam 控制器"},"SteamController",nullptr},
		{{UiId::MainUiCloud,L"Steam 云同步"},"CloudSettings",nullptr},
	};
	static const MainUiFlyItem extras[] = {
		{{UiId::MainUiCommentary,L"开发者解说"},"DeveloperCommentary",nullptr},
		{{UiId::MainUiCredits,L"制作人员"},"Credits",nullptr},
	};
	static const MainUiFlyItem tests[] = {
		{{UiId::MainUiTumtara,L"TUMTARA"},"z_difficulty Impossible; map tumtara",nullptr,true,1},
		{{UiId::MainUiTumtaraL4d1,L"TUMTARA (L4D1)"},"z_difficulty Impossible; map tumtara_l4d1",nullptr,true,2},
		{{UiId::MainUiRange,L"Gun Range"},"z_difficulty Impossible; map range_whitaker",nullptr,true,3},
		{{UiId::MainUiRangeL4d1,L"Gun Range (L4D1)"},"z_difficulty Impossible; map range_whitaker_l4d1",nullptr,true,4},
		{{UiId::MainUiShootingArea,L"Shooting Area"},"z_difficulty Impossible; map df_shootingarea",nullptr,true,15},
		{{UiId::MainUiShootingAreaL4d1,L"Shooting Area (L4D1)"},"z_difficulty Impossible; map df_shootingarea_l4d1",nullptr,true,16},
		{{UiId::MainUiCodmRange,L"CODM Range"},"z_difficulty Impossible; map range",nullptr,true,5},
		{{UiId::MainUiTrainingDay,L"终极特感训练（白天）"},"z_difficulty Impossible; map tgxl",nullptr,true,6},
		{{UiId::MainUiTrainingNight,L"终极特感训练（夜晚）"},"z_difficulty Impossible; map tgxl_night",nullptr,true,7},
		{{UiId::MainUiHstm,L"HSTM"},"z_difficulty Impossible; map tankskeeting",nullptr,true,8},
		{{UiId::MainUiMaldives,L"马尔代夫 >"},nullptr,nullptr,true},
	};
	static const MainUiFlyItem maldives[] = {
		{{UiId::MainUiSeaSunset,L"海  黄昏"},"z_difficulty Impossible; map 0resort_sea_sunset",nullptr,true,9},
		{{UiId::MainUiSeaNight,L"海  夜晚"},"z_difficulty Impossible; map 0resort_sea_night",nullptr,true,10},
		{{UiId::MainUiSeaDay,L"海  白天"},"z_difficulty Impossible; map 0resort_sea_day",nullptr,true,11},
		{{UiId::MainUiBeachDay,L"沙滩  白天"},"z_difficulty Impossible; map 0resort_beach_day",nullptr,true,12},
		{{UiId::MainUiBeachNight,L"沙滩  夜晚"},"z_difficulty Impossible; map 0resort_beach_night",nullptr,true,13},
		{{UiId::MainUiBeachSunset,L"沙滩  黄昏"},"z_difficulty Impossible; map 0resort_beach_sunset",nullptr,true,14},
		{{UiId::MainUiBackTests,L"< 返回测试图"},nullptr,nullptr,true},
	};
	if (g_mainUiFlyout==10 || g_mainUiFlyout==11) {
		const auto* source=g_mainUiFlyout==10 ? tests : maldives;
		const int n=g_mainUiFlyout==10 ? 11 : 7;
		for (int i=0;i<n;++i) items[i]=source[i];
		return n;
	}
	const MainUiFlyItem* source = g_mainUiFlyout==7 ? mutation : g_mainUiFlyout==8 ? options : g_mainUiFlyout==9 ? extras : nullptr;
	const int n = g_mainUiFlyout==7 ? 5 : g_mainUiFlyout==8 ? 6 : g_mainUiFlyout==9 ? 2 : 0;
	for (int i=0;i<n;++i) items[i]=source[i];
	return n;
}
void MainUiDrawHome(bool registerButtons) {
	if(MainUiEditorActive()){MainUiDrawEditor(registerButtons);return;}
	const float a=(g_mainUiSw-48.f)/1040.f,b=(g_mainUiSh-48.f)/600.f;
	const float s=a<b ? a : b;
	auto U=[=](int v){return (int)(v*s+.5f);};
	const int ox=(g_mainUiSw-U(1040))/2,oy=(g_mainUiSh-U(600))/2;
	const bool hubWide=(g_mainUiPanel>=5&&g_mainUiPanel<=7);
	const int rx=ox+U(hubWide?16:312),rw=U(hubWide?1008:728);
	const COLORREF accent=MainUiAccentColor(),white=RGB(244,245,246),muted=RGB(180,188,197);
	auto fill=[](int x,int y,int w,int h,COLORREF color,int alpha) {
		if (alpha<=0 || w<=0 || h<=0) return;
		SurfColor(GetRValue(color),GetGValue(color),GetBValue(color),alpha); SurfFill(x,y,x+w,y+h);
	};
	auto text=[&](int font,int x,int y,COLORREF color,const wchar_t* value,int width) {
		if (!registerButtons) MainUiText(g_mainUiFonts[font],x,y,color,value,width);
	};
	auto label=[](const UiTextEntry& value){return UiText(value.id,value.chinese);};
	int mx=0,my=0; const bool mouse=MainUiMouse(&mx,&my);
	const int hover=mouse && g_mainUiMouseMode && !g_mainUiInputSeed && !g_mainUiUnderlay.load(std::memory_order_relaxed) ? MainUiHit(mx,my) : -1;
	if (registerButtons) g_mainUiButtonCount=0;
	else if (g_mainUiPanel==1) {
		// Invalidate fitted text before any labels are drawn, not mid-frame.
		const DWORD now=GetTickCount();
		if (!g_mainUiBgReadAt || (LONG)(now-g_mainUiBgReadAt)>=500) {
			wchar_t name[112]{}; MainUiBackgroundCurrentNameW(name,112);
			if (wcscmp(name,g_mainUiBgName)) { wcscpy_s(g_mainUiBgName,name); ++g_mainUiTextRevision; }
			g_mainUiBgReadAt=now;
		}
	}
	auto region=[&](int x,int y,int w,int h,int id) {
		if (registerButtons && g_mainUiButtonCount<kMainUiHitMax) g_mainUiButtons[g_mainUiButtonCount++]={x,y,x+w,y+h,id};
	};
	auto button=[&](int x,int y,int w,int h,int id,const wchar_t* title,bool arrow=false) {
		region(x,y,w,h,id);
		if (registerButtons) return;
		const bool available=MainUiActionAllowed(id,false);
		const bool hot=available && ((g_mainUiPanel==4 && id>=540 && id<=542 && g_mainUiSettingsPage==id-540) || (hover>=0 ? hover==id : g_mainUiFocus==id));
		COLORREF titleColor=available ? (hot ? accent : white) : muted;
		if (id==14 || id==17 || id==19) {
			const bool on=id==14 ? g_optBackgroundEngine : id==17 ? g_optBackgroundRandomStart : g_optClientSoundVolume;
			titleColor=on ? RGB(137,224,175) : RGB(255,130,120);
		}
		fill(x,y,w,h,MainUiBackdropColor(titleColor),MulDiv(hot ? 244 : 216,g_mainUiBackdrop,100));
		if(hot)fill(x,y,U(3),h,accent,255);
		text(1,x+U(15),y+(h-g_mainUiFontPx[1])/2,titleColor,title,w-U(arrow ? 40 : 28));
		if (arrow) {
			const int px=x+w-U(16),py=y+h/2;
			SurfColor(GetRValue(accent),GetGValue(accent),GetBValue(accent),hot ? 255 : 130);
			SurfLine(px-U(4),py-U(4),px,py); SurfLine(px,py,px-U(4),py+U(4));
		}
	};
	auto slider=[&](int y,int action,const wchar_t* title) {
		const int x=rx+U(250),width=U(358);
		region(x,y-U(4),width,U(30),action);
		if (registerButtons) return;
		int* value=MainUiSliderValue(action);
		const int percent=value ? *value : 0;
		text(2,rx+U(28),y,white,title,U(208));
		fill(x,y+U(9),width,U(4),RGB(67,77,89),255);
		fill(x,y+U(9),MulDiv(width,percent,100),U(4),accent,255);
		fill(x+MulDiv(width,percent,100)-U(3),y+U(4),U(6),U(14),white,255);
		wchar_t number[16]{}; if(value)swprintf_s(number,L"%d%%",percent);else wcscpy_s(number,L"--");
		SurfTextAt(g_mainUiFonts[2],rx+U(632),y,hover==action || g_mainUiFocus==action ? accent : white,number);
	};
	// Accent line is a layout element (action 938), edited like version / logo.
	if(g_mainUiPanel==0) MainUiDrawLayout(registerButtons);
	else {
		if (!registerButtons) fill(rx,oy+U(hubWide?kMainUiHubPanelY:122),rw,U(hubWide?kMainUiHubPanelH:438),MainUiBackdropColor(accent),MulDiv(232,g_mainUiBackdrop,100));
		static const UiTextEntry titles[]={{UiId::MainUiBackground,L"主菜单背景"},{UiId::MainUiVolumes,L"分类音量"},{UiId::MainUiCareer,L"生涯档案"},{UiId::MainUiPersonalize,L"主菜单设置"},{UiId::MainUiServerCenter,L"服务器中心"},{UiId::MainUiBattleHistory,L"近期战报"},{UiId::MainUiHudProfiles,L"主菜单方案"},{UiId::MainUiHomeServices,L"主菜单服务"}};
		text(3,rx+U(28),oy+U(hubWide?kMainUiHubTitleY:143),white,label(titles[g_mainUiPanel-1]),U(485));
		button(rx+rw-U(164),oy+U(hubWide?kMainUiHubBackY:141),U(136),U(38),13,UiText(UiId::MainUiBackHome,L"返回主菜单"));
		if(g_mainUiPanel>=5) {MainUiHubDraw(registerButtons);}
		else if (g_mainUiPanel==1) {
			text(2,rx+U(28),oy+U(207),muted,UiText(UiId::MainUiBackgroundEngine,L"背景引擎"),U(300));
			button(rx+U(458),oy+U(196),U(242),U(38),14,UiText(g_optBackgroundEngine ? UiId::MainUiOn : UiId::MainUiOff,g_optBackgroundEngine ? L"已开启" : L"已关闭"));
			text(1,rx+U(28),oy+U(244),white,g_mainUiBgName,rw-U(56));
			button(rx+U(28),oy+U(278),U(326),U(36),15,UiText(UiId::MainUiNextBackground,L"下一个背景"));
			button(rx+U(374),oy+U(278),U(326),U(36),24,UiText(UiId::MainUiReloadBackground,L"重新扫描"));
			// Playback is a permanent row of the background page, independent of
			// serialized homepage layouts. Reuse the editor widget and input path.
			MainUiLayoutSlot playback=MainUiLayoutBlank();playback.id=playback.action=928;playback.font=0;playback.color=7;
			MainUiDrawSlot(playback,rx+U(28),oy+U(324),U(136),U(44),registerButtons,hover);
			playback.id=playback.action=929;
			const int progressY = U(320);
			const int progressHeight = MainUiSlotHeight(playback.action, U(48), g_mainUiFontPx[2]);
			MainUiDrawSlot(playback, rx+U(184), oy+progressY, U(516), progressHeight, registerButtons, hover);
			// Reserve the actual slider height, including its pixel-based font minimum.
			const int fitBaseline = U(374);
			const int fitNeeded = progressY + progressHeight + U(6);
			const int fitY = fitBaseline > fitNeeded ? fitBaseline : fitNeeded;
			const int rowShift = fitY - U(374);
			text(2,rx+U(28),oy+U(386)+rowShift,muted,UiText(UiId::MainUiFit,L"显示方式"),U(300));
			button(rx+U(458),oy+fitY,U(242),U(36),16,MainUiBackgroundFitNameW(g_backgroundFit));
			text(2,rx+U(28),oy+U(428)+rowShift,muted,UiText(UiId::MainUiRandomBackground,L"每次启动随机选择"),U(400));
			button(rx+U(458),oy+U(416)+rowShift,U(242),U(36),17,UiText(g_optBackgroundRandomStart ? UiId::MainUiOn : UiId::MainUiOff,g_optBackgroundRandomStart ? L"已开启" : L"已关闭"));
			{
				const wchar_t* adv = UiText(UiId::BackgroundMp4AdvanceLoop, L"循环本片");
				if (g_optBackgroundMp4Advance == SKEETO_BG_MP4_SEQUENTIAL)
					adv = UiText(UiId::BackgroundMp4AdvanceSeq, L"顺序下一支");
				else if (g_optBackgroundMp4Advance == SKEETO_BG_MP4_RANDOM)
					adv = UiText(UiId::BackgroundMp4AdvanceRandom, L"随机下一支");
				text(2,rx+U(28),oy+U(470)+rowShift,muted,UiText(UiId::MainUiMp4Advance,L"MP4 播完后"),U(300));
				button(rx+U(458),oy+U(458)+rowShift,U(242),U(36),18,adv);
			}
			slider(oy+U(500)+rowShift,500,UiText(UiId::MainUiBackgroundVolume,L"背景音量"));
			button(rx+U(28),oy+U(528)+rowShift,U(326),U(32),27,UiText(UiId::MainUiBackgroundView,L"欣赏背景（Esc 返回）"));
			text(2,rx+U(370),oy+U(534)+rowShift,muted,UiText(UiId::MainUiBackgroundVolumeHint,L"MP4 独立音量；静态图片无声音。"),rw-U(398));
		} else if (g_mainUiPanel==2) {
			text(2,rx+U(28),oy+U(204),muted,UiText(UiId::MainUiVolumeMaster,L"分类音量总开关"),U(300));
			button(rx+U(458),oy+U(193),U(242),U(36),19,UiText(g_optClientSoundVolume ? UiId::MainUiOn : UiId::MainUiOff,g_optClientSoundVolume ? L"已开启" : L"已关闭"));
			static const UiTextEntry names[]={
				{UiId::MainUiVolumeGunfire,L"开火"},{UiId::MainUiVolumeHandling,L"武器操作"},
				{UiId::MainUiVolumeMelee,L"近战"},{UiId::MainUiVolumeChainsaw,L"电锯"},
				{UiId::MainUiVolumeFootstep,L"脚步"},{UiId::MainUiVolumeVoice,L"生还者语音"},
				{UiId::MainUiVolumeSpecial,L"特殊感染者"},{UiId::MainUiVolumeCommon,L"普通感染者"},
				{UiId::MainUiVolumeTank,L"Tank"},{UiId::MainUiVolumeWitch,L"Witch"},
				{UiId::MainUiVolumeExplosion,L"爆炸"},{UiId::MainUiVolumeThrowable,L"投掷物"},
				{UiId::MainUiVolumeAmbient,L"环境与场景"},{UiId::MainUiVolumeUi,L"界面 / 菜单"},
				{UiId::MainUiVolumeVehicle,L"载具 / 救援"},{UiId::MainUiVolumeItem,L"物品"},
				{UiId::MainUiVolumeHit,L"命中反馈"},{UiId::MainUiVolumeSafe,L"安全屋音乐"},
				{UiId::MainUiBackgroundVolume,L"背景音量"}};
			const int first=g_mainUiVolumePage*8,n=first==16 ? 5 : g_mainUiVolumePage==0?6:8;
            if(g_mainUiVolumePage==0){slider(oy+U(241),584,UiText(UiId::MainUiGameVolume,L"游戏音量"));slider(oy+U(275),585,UiText(UiId::MainUiMusicVolume,L"音乐音量"));}
			for(int i=0;i<n;++i){int entry=first+i-(g_mainUiVolumePage>0?2:0);if(entry<0||entry>18)continue;slider(oy+U((g_mainUiVolumePage==0?309:241)+i*34),entry==18?500:501+entry,label(names[entry]));}
			if (g_mainUiVolumePage==2) text(2,rx+U(28),oy+U(440),muted,UiText(UiId::MainUiAuxVolumeHint,L"最后三项为独立音量，不受分类音量总开关控制。"),rw-U(56));
			button(rx+U(28),oy+U(523),U(64),U(30),20,L"<");
			button(rx+rw-U(92),oy+U(523),U(64),U(30),21,L">");
			button(rx+U(108),oy+U(523),rw-U(216),U(30),26,UiText(UiId::MainUiSliderStep,L"切换调节步进"));
		} else if (g_mainUiPanel==3) {
			text(2,rx+U(28),oy+U(198),muted,UiText(UiId::MainUiCareerHint,L"读取 Steam 已有统计，缺失项目显示 --。"),rw-U(56));
            static const UiTextEntry tabs[]={{UiId::MainUiCareerOverview,L"概览"},{UiId::MainUiCareerTeam,L"协作"},{UiId::MainUiCareerWeapons,L"武器"},{UiId::MainUiCareerSurvivors,L"角色"},{UiId::MainUiCareerModes,L"模式"}};
            button(rx+U(28),oy+U(224),U(48),U(30),537,L"<");button(rx+rw-U(76),oy+U(224),U(48),U(30),538,L">");
            text(1,rx+U(96),oy+U(225),accent,label(tabs[g_mainUiCareerPage]),rw-U(192));
            if(!registerButtons){
                static wchar_t values[7][96]{},names[7][96]{};static DWORD snapshot=0;static int page=-1;static unsigned revision=0,cacheVersion=0;static int count=0;static bool english=false;const bool language=g_uiEnglish.load(std::memory_order_relaxed);
                if(english!=language||page!=g_mainUiCareerPage||snapshot!=g_careerArchive.refreshedAt||revision!=g_mainUiTextRevision){
                    page=g_mainUiCareerPage;snapshot=g_careerArchive.refreshedAt;revision=g_mainUiTextRevision;english=language;++cacheVersion;count=0;
                    auto add=[&](const UiTextEntry& entry,const CareerStatValue& stat){wcscpy_s(names[count],UiText(entry.id,entry.chinese));CareerFormatNumber(stat,values[count],96);++count;};
                    if(page==0){
                        add({UiId::MainUiCareerTime,L"游玩时间"},g_careerArchive.playTimeSec);CareerFormatDuration(g_careerArchive.playTimeSec,values[0],96);
                        add({UiId::MainUiCareerKills,L"感染者击杀"},g_careerArchive.infectedKills);add({UiId::MainUiCareerGames,L"参与战役"},g_careerArchive.gamesPlayed);add({UiId::MainUiCareerFinales,L"完成终局"},g_careerArchive.finalesFinished);
                        wcscpy_s(names[count],UiText(UiId::Text_a8994e5a,L"战役生还率"));CareerFormatRatio(g_careerArchive.finalesFinished,g_careerArchive.gamesPlayed,values[count++],96);
                        wcscpy_s(names[count],UiText(UiId::Text_d0b9efbe,L"平均每小时击杀"));CareerFormatKillsPerHour(g_careerArchive.infectedKills,g_careerArchive.playTimeSec,values[count++],96);
                    }else if(page==1){
                        add({UiId::MainUiCareerRevives,L"扶起队友"},g_careerArchive.teamRevived);add({UiId::MainUiCareerProtected,L"保护队友"},g_careerArchive.teamProtected);
                        add({UiId::Text_53c28fef,L"急救包  使用 / 分享"},g_careerArchive.kitsUsed);CareerFormatPair(g_careerArchive.kitsUsed,g_careerArchive.kitsShared,values[count-1],96);
                        add({UiId::Text_e7605f38,L"止痛药  使用 / 分享"},g_careerArchive.pillsUsed);CareerFormatPair(g_careerArchive.pillsUsed,g_careerArchive.pillsShared,values[count-1],96);
                        add({UiId::Text_2d71d977,L"肾上腺素  使用 / 分享"},g_careerArchive.adrenalineUsed);CareerFormatPair(g_careerArchive.adrenalineUsed,g_careerArchive.adrenalineShared,values[count-1],96);
                        add({UiId::Text_3459630b,L"使用电击器"},g_careerArchive.defibrillatorsUsed);add({UiId::Text_fedfea10,L"被电击器救活"},g_careerArchive.defibrillated);
                    }else if(page==2){
                        for(int i=0;i<g_careerArchive.topWeaponCount&&i<6;++i){const auto& rank=g_careerArchive.topWeapons[i];swprintf_s(names[count],L"TOP %d  %s",i+1,CareerWeaponName(rank.source));CareerFormatNumber(CareerStatValue{true,rank.value},values[count++],96);}
                        if(!count){wcscpy_s(names[0],UiText(UiId::Text_1e183ad5,L"暂无可用的武器击杀记录"));wcscpy_s(values[0],L"--");count=1;}
                    }else if(page==3){
                        const UiTextEntry titles[]={{UiId::Text_1843e21d,L"Nick 使用场次"},{UiId::Text_5a93760f,L"Coach 使用场次"},{UiId::Text_515280f1,L"Ellis 使用场次"},{UiId::Text_c5fefc7f,L"Rochelle 使用场次"}};
                        for(int i=0;i<4;++i)add(titles[i],g_careerArchive.survivorGames[i]);
                    }else{
                        const UiTextEntry titles[]={{UiId::Text_92c3fc1d,L"写实战役"},{UiId::Text_6adcbc5d,L"对抗对局"},{UiId::Text_6778b36e,L"对抗胜场"},{UiId::Text_2a71013b,L"生还者回合"},{UiId::Text_254062f7,L"清道夫对局"}};
                        for(int i=0;i<5;++i)add(titles[i],g_careerArchive.modeGames[i]);
                    }
                }
                for(int i=0;i<count;++i){int x=rx+U(28+i%2*346),y=oy+U(270+i/2*54);fill(x,y,U(326),U(48),MainUiBackdropColor(accent),MulDiv(255,g_mainUiBackdrop,100));MainUiText(g_mainUiFonts[2],x+U(12),y+U(3),muted,names[i],U(302),cacheVersion);MainUiText(g_mainUiFonts[1],x+U(12),y+U(21),white,values[i],U(302),cacheVersion);}
            }
            text(2,rx+U(28),oy+U(493),muted,UiText(UiId::MainUiCareerSourceHint,L"与游戏内生涯页使用同一份 Steam 数据；不推测缺失项。"),rw-U(56));
            button(rx+U(28),oy+U(517),U(326),U(36),539,UiText(UiId::MainUiCareerRefresh,L"刷新生涯数据"));button(rx+U(374),oy+U(517),U(326),U(36),202,UiText(UiId::MainUiAchievements,L"成就"));
		} else {
            button(rx+U(28),oy+U(191),U(218),U(30),540,UiText(UiId::MainUiSettingsAppearance,L"外观与布局"));button(rx+U(270),oy+U(191),U(206),U(30),541,UiText(UiId::MainUiSettingsDisplay,L"显示信息"));button(rx+U(500),oy+U(191),U(200),U(30),542,UiText(UiId::MainUiSettingsKeys,L"快捷键"));
            if(g_mainUiSettingsPage==1){
                button(rx+U(28),oy+U(240),rw-U(56),U(36),530,UiText(g_mainUiShowHints?UiId::MainUiHintsOn:UiId::MainUiHintsOff,g_mainUiShowHints?L"底部操作提示：显示":L"底部操作提示：隐藏"));
                button(rx+U(28),oy+U(284),rw-U(56),U(36),531,UiText(g_mainUiShowVersion?UiId::MainUiVersionOn:UiId::MainUiVersionOff,g_mainUiShowVersion?L"Skeeto 版本号：显示":L"Skeeto 版本号：隐藏"));
                button(rx+U(28),oy+U(328),rw-U(56),U(36),532,UiText(g_mainUiShowGameName?UiId::MainUiGameNameOn:UiId::MainUiGameNameOff,g_mainUiShowGameName?L"署名标识：显示":L"署名标识：隐藏"));
                            button(rx+U(28),oy+U(372),rw-U(56),U(36),581,UiText(g_mainUiShowLogo?UiId::MainUiLogoOn:UiId::MainUiLogoOff,g_mainUiShowLogo?L"左上角 Skeeto 标识：显示":L"左上角 Skeeto 标识：隐藏"));
                button(rx+U(28),oy+U(416),rw-U(56),U(36),582,UiText(g_mainUiShowAccentLine?UiId::MainUiAccentLineOn:UiId::MainUiAccentLineOff,g_mainUiShowAccentLine?L"标识下方色条：显示":L"标识下方色条：隐藏"));
                button(rx+U(28),oy+U(460),rw-U(56),U(36),583,UiText(!g_mainUiAppliedLayout.hideDecor?UiId::MainUiEditorDecorOn:UiId::MainUiEditorDecorOff,!g_mainUiAppliedLayout.hideDecor?L"主菜单欢迎文字：开":L"主菜单欢迎文字：关"));
            }else if(g_mainUiSettingsPage==2){
                const UiTextEntry labels[]={{UiId::MainUiBindNative,L"原版主菜单：%s"},{UiId::MainUiBindHome,L"Skeeto 主菜单：%s"},{UiId::MainUiBindEditor,L"编辑模式：%s"}};
                const int keys[]={g_mainUiShortcuts.nativeKey,g_mainUiShortcuts.homeKey,g_mainUiShortcuts.editorKey};static wchar_t keyText[3][96]{};
                button(rx+U(28),oy+U(228),rw-U(56),U(36),588,UiText(g_mainUiShortcuts.fixed?UiId::MainUiFixedOn:UiId::MainUiFixedOff,g_mainUiShortcuts.fixed?L"固定 F3/F4/F5 快捷键：开":L"固定 F3/F4/F5 快捷键：关"));
                for(int i=0;i<3;++i){if(!registerButtons)swprintf_s(keyText[i],UiText(labels[i].id,labels[i].chinese),MainUiKeyLabel(keys[i]));button(rx+U(28),oy+U(278+i*52),rw-U(56),U(44),533+i,keyText[i]);}
                text(2,rx+U(28),oy+U(462),accent,UiText(g_mainUiShortcuts.capture>=0?UiId::MainUiBindCapture:UiId::MainUiBindHint,g_mainUiShortcuts.capture>=0?L"按下要绑定的键；Backspace / Delete 解绑，Esc 取消。":L"固定键开启时不可改绑；关闭后可点击改绑或使用 bind / unbind。"),rw-U(56));
            }else{
			text(2,rx+U(28),oy+U(229),muted,UiText(UiId::MainUiAccentLabel,L"强调色（循环切换）"),rw-U(56));
			button(rx+U(28),oy+U(254),U(326),U(42),23,UiText(UiId::MainUiChangeAccent,L"切换强调色"));
			slider(oy+U(312),519,UiText(UiId::MainUiBackdrop,L"面板背景不透明度"));
			text(2,rx+U(28),oy+U(351),muted,UiText(UiId::MainUiBackdropHint,L"0% 全透明，仅显示文字；步进 5%。"),rw-U(56));
            button(rx+U(28),oy+U(378),U(340),U(36),586,UiText(g_mainUiBackdropFollow?UiId::MainUiBackdropFollow:UiId::MainUiBackdropUniform,g_mainUiBackdropFollow?L"面板颜色：跟随按钮":L"面板颜色：统一颜色"));
            static wchar_t backdropLabel[96]{};if(!registerButtons)swprintf_s(backdropLabel,UiText(UiId::MainUiBackdropColor,L"统一颜色：%d %d %d（切换）"),GetRValue(g_mainUiBackdropRgb),GetGValue(g_mainUiBackdropRgb),GetBValue(g_mainUiBackdropRgb));
            button(rx+U(382),oy+U(378),U(346),U(36),587,backdropLabel);
			button(rx+U(28),oy+U(429),rw-U(56),U(36),528,g_mainUiButtonLimit==256?UiText(UiId::MainUiLimit256,L"按钮上限：256（点击切换）"):UiText(UiId::MainUiLimit512,L"按钮上限：512（点击切换）"));
			text(2,rx+U(28),oy+U(477),muted,UiText(UiId::MainUiLimitHint,L"包含子项和隐藏项；超过256项时不能降档，不会删按钮。"),rw-U(56));
            button(rx+U(28),oy+U(504),rw-U(56),U(36),580,UiText(g_mainUiTextAutoScale?UiId::MainUiTextScaleOn:UiId::MainUiTextScaleOff,g_mainUiTextAutoScale?L"文字分辨率自适应：开":L"文字分辨率自适应：关"));
            }
		}
	}
	if(g_mainUiFlyout==12)MainUiDrawCustomFlyout(registerButtons);
	if (g_mainUiFlyout>=0&&g_mainUiFlyout!=12&&g_mainUiFlyout!=13&&g_mainUiFlyout!=14) {
		MainUiFlyItem items[16]{}; const int n=MainUiFlyoutItems(items);
		const bool mode=g_mainUiFlyout<8;
		const bool testMaps=g_mainUiFlyout==10||g_mainUiFlyout==11;
		const int row=testMaps?36:44;
		const int x=mode ? ox+U(274) : rx,y=oy+U(mode ? 122+g_mainUiFlyout*40 : g_mainUiFlyout==8 ? 128 : testMaps ? 220 : 282);
		const int h=U((testMaps?40:52)+n*row),maxY=oy+U(testMaps?568:558),top=y+h>maxY ? maxY-h : y;
		if (!registerButtons) {
			fill(x-U(4),top-U(4),U(360),h+U(8),MainUiBackdropColor(accent),MulDiv(255,g_mainUiBackdrop,100));
			fill(x,top,U(352),h,MainUiBackdropColor(accent),MulDiv(255,g_mainUiBackdrop,100));
			fill(x,top,U(3),h,accent,255);
		}
		const wchar_t* title=mode ? label(kMainUiModes[g_mainUiFlyout].title) : g_mainUiFlyout==8 ? UiText(UiId::MainUiGameOptions,L"游戏设置") : g_mainUiFlyout==9 ? UiText(UiId::MainUiExtras,L"更多内容") : g_mainUiFlyout==10 ? UiText(UiId::MainUiTestMaps,L"快速测试图") : UiText(UiId::MainUiMaldivesTitle,L"马尔代夫");
		text(2,x+U(18),top+U(testMaps?10:15),accent,title,U(316));
		for (int i=0;i<n;++i) button(x+U(12),top+U((testMaps?36:44)+i*row),U(328),U(testMaps?32:38),300+i,label(items[i].title));
	}
    if(g_mainUiFlyout==14){
        const int x=rx,y=oy+U(182),w=U(728),h=U(358);
        if(!registerButtons){fill(x,y,w,h,MainUiBackdropColor(accent),MulDiv(255,g_mainUiBackdrop,100));fill(x,y,U(3),h,accent,255);}
        text(2,x+U(18),y+U(14),accent,UiText(UiId::MainUiOfficialMaps,L"官图快速入口"),w-U(36));
        for(int i=0;i<14;++i)button(x+U(12+(i/7)*356),y+U(44+(i%7)*44),U(340),U(38),300+i,label(kMainUiCampaigns[i].name));
    }
	const int hintAction=hover>=0 ? hover : g_mainUiFocus;
	if (!g_mainUiNotice && (g_mainUiFlyout==10||g_mainUiFlyout==11)) text(2,rx,oy+U(568),muted,UiText(UiId::MainUiTestMapsHint,L"需安装对应地图；马尔代夫包含海景与沙滩场景。"),rw);
	else if (!g_mainUiNotice && hintAction==207) text(2,rx,oy+U(568),muted,UiText(UiId::MainUiRebuildAudioHint,L"执行游戏音频缓存重建；请等待处理完成。"),rw);
	else if (g_mainUiPanel!=0&&g_mainUiNotice) text(2,rx,oy+U(568),RGB(255,199,86),g_mainUiNotice==5?UiText(UiId::MainUiHubIoError,L"文件读取、写入或打开失败；请检查路径、文件与权限。"):g_mainUiNotice==3?UiText(UiId::MainUiHubBusy,L"任务队列忙；请稍后重试。"):g_mainUiNotice==4?UiText(UiId::MainUiProfileApplied,L"主菜单方案已应用。"):g_mainUiNotice==2 ? UiText(UiId::MainUiEditorInvalid,L"内容无效或超长；请检查动作参数或主菜单方案格式。") : UiText(UiId::MainUiNativeUnavailable,L"原生入口未通过兼容核验；可从原版主菜单入口操作。"),rw);
	else if (g_mainUiPanel==2 && !registerButtons) {
		wchar_t number[64]{}; swprintf_s(number,UiText(UiId::MainUiVolumePageState,L"第 %d / 3 页    调节步进 %d%%"),g_mainUiVolumePage+1,g_optClientSoundVolStep);
		SurfTextAt(g_mainUiFonts[2],rx,oy+U(568),muted,number);
	}
	const int footerY=oy+U(594),footerLimit=g_mainUiSh-g_mainUiFontPx[2]-4;
	if(g_mainUiPanel!=0&&g_mainUiShowHints&&MainUiLayoutHasNavigationHint())text(2,ox,footerY<footerLimit?footerY:footerLimit,muted,UiText(UiId::MainUiNavigationHint,L"鼠标 / ↑↓ / Tab / Enter    ←→ 调节滑块    Esc 返回；快捷键在主菜单设置中自定义。"),U(1040));
	if (!registerButtons && mouse && !g_mainUiUnderlay) {
		SurfColor(0,0,0,255); SurfLine(mx+1,my+1,mx+1,my+U(17)); SurfLine(mx+1,my+1,mx+U(12),my+U(12));
		SurfColor(255,255,255,255); SurfLine(mx,my,mx,my+U(16)); SurfLine(mx,my,mx+U(11),my+U(11));
		SurfLine(mx,my+U(16),mx+U(4),my+U(11)); SurfLine(mx+U(4),my+U(11),mx+U(11),my+U(11));
	}
}
