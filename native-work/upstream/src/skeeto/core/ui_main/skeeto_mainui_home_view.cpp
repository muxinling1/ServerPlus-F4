#include "ui_main/skeeto_mainui_home_view.h"

#include "platform/skeeto_background.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "shared/skeeto_fcvar_bits.h"
#include "ui_main/skeeto_mainui_editor.h"
#include "ui_main/skeeto_mainui_editor_host.h"
#include "ui_main/skeeto_mainui_layout.h"
#include "ui_main/skeeto_mainui_slot_paint.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "shared/skeeto_ui_text.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <float.h>

// Paint-owned homepage layout, live controls and action dispatch.
const wchar_t* MainUiSlotTitle(const MainUiLayoutSlot& b){
 if(b.id==0&&b.action==916&&!b.text[0])return UiText(UiId::MainUiCreateLobby,L"快速创建大厅");
 if(b.action>=930&&b.action<=937&&b.paramText[0])return b.paramText;
 if(b.text[0])return b.text;
 if(b.action==928){const auto state=SkeetoBackgroundGetPlayback();return !state.available?UiText(UiId::MainUiPlaybackUnavailable,L"MP4 不可用"):state.paused?UiText(UiId::MainUiPlaybackResume,L"继续"):UiText(UiId::MainUiPlaybackPause,L"暂停");}
 if(MainUiIsElement(b.action))return MainUiElementText(b.action);
 if(b.action==218)return UiText(UiId::MainUiExportButton,L"导出主菜单");
 if(b.action==219)return UiText(UiId::MainUiImportButton,L"导入主菜单");
 if(b.action==211)return UiText(UiId::MainUiHudProfiles,L"主菜单方案");
 if(b.id==644&&b.action==904)return UiText(UiId::SkeetoDeveloper,L"Skeeto开发者");
if(b.id==645&&b.action==904)return UiText(UiId::SkeetoOpenSource,L"skeeto开源仓库");
 if(b.id==620&&b.action==903)return UiText(UiId::MainUiRelated,L"Skeeto 相关");
 if(b.id==636&&b.action==905)return UiText(UiId::MainUiAutoexec,L"打开 autoexec.cfg");
 if(b.id==637&&b.action==906)return UiText(UiId::MainUiWorkshopL4d2,L"创意工坊");
 if(b.id==217&&b.action==903)return UiText(UiId::MainUiFavoritesTab,L"收藏服务器");
 if(b.id==621&&b.action==903)return UiText(UiId::MainUiWebPresets,L"常用网页");
 if(b.id==622&&b.action==901)return UiText(UiId::MainUiMapSample,L"地图入口：死亡中心");
 if(b.id==632&&b.action==906)return UiText(UiId::MainUiAssetsSample,L"预设素材包");
 if(b.id==634&&b.action==905)return UiText(UiId::MainUiProfileFolderSample,L"主菜单方案目录");
 if(b.id==635&&b.action==905)return UiText(UiId::MainUiFolderSample,L"打开 cfg 文件夹");
 if(b.action==904){switch(b.id){case 640:return UiText(UiId::MainUiWebSoda,L"汽水查服网页");case 641:return UiText(UiId::MainUiWebMaps,L"三方图下载");case 642:return UiText(UiId::MainUiWebSherlock,L"夏洛克查服网页");case 643:return UiText(UiId::MainUiWebCat,L"猫服查服网页");}}
 return MainUiActionTitle(b.action);
}
COLORREF MainUiSlotColor(int preset) {
	static const COLORREF colors[]={RGB(255,199,86),RGB(105,222,235),RGB(137,224,175),RGB(223,164,245),RGB(255,153,125),RGB(238,240,245),RGB(150,225,210),RGB(145,195,255),RGB(255,145,150),RGB(255,184,125),RGB(190,201,215),RGB(215,229,145)};
	return preset>=0x1000000&&preset<=0x1ffffff?(COLORREF)(preset&0xffffff):preset>=0&&preset<12?colors[preset]:MainUiAccentColor();
}
MainUiLayoutSlot* MainUiLayoutFind(int id) {
	for(int i=0;i<g_mainUiAppliedLayout.count;++i)if(g_mainUiAppliedLayout.slots[i].id==id)return &g_mainUiAppliedLayout.slots[i];
	return nullptr;
}
static void MainUiGameExecute(int action,const char* parameter){
 MainUiGameSpec v{};if(!MainUiGameSpecValid(action,parameter)||!MainUiGameTokens(parameter,&v)){g_mainUiHomeState.notice=2;return;}
 if(action>=911&&action<=915||action==924){const char* prefixes[]={"QuickMatch_","CustomMatch_","FriendsMatch_","GroupServer_","SoloPlay_"};char command[128]{};snprintf(command,sizeof(command),"%s%s",action==924?"FriendsMatch_":prefixes[action-911],v.token[0]);
  if(action==915)MainUiClearExpertPending();
  else if(action==911||action==912||action==913||action==924)MainUiPushExpertDifficulty();
  MainUiOpenNative(command);return;}
 if(action==916){if(v.count==1)MainUiOpenLobbyPreset("coop - - Impossible friends listen");else MainUiOpenLobbyPreset(parameter);return;}
 if(action==917||action==925){MainUiOpenNative(v.token[0]);return;}
 if(action>=919&&action<=921){void* var=CvarFind(v.token[0]);float current=0;if(!var||(CvarFlagsOf(var)&(kFCvarCheat|kFCvarDevOnly|kFCvarHidden))||!CvarReadPair(var,nullptr,&current)||!_finite(current)){g_mainUiHomeState.notice=2;return;}
  int next=1;if(action==920){if(current==strtof(v.token[1],nullptr))next=2;}else if(action==921){for(int i=1;i<v.count;++i)if(current==strtof(v.token[i],nullptr)){next=i+1<v.count?i+1:1;break;}}
  char command[192]{};snprintf(command,sizeof(command),"%s %s",v.token[0],v.token[next]);EngClientCmd(command);return;
 }
 char command[384]{};if(action==918){if(v.count==3)snprintf(command,sizeof(command),"z_difficulty %s; map %s %s",v.token[2],v.token[0],v.token[1]);else snprintf(command,sizeof(command),"z_difficulty Impossible; map %s %s",v.token[0],v.token[1]);}
 else if(action==922)snprintf(command,sizeof(command),"playdemo %s",v.token[0]);else return;
 MainUiRestore();g_mainUiHomeState.flyout=-1;g_mainUiHomeState.pressed=-1;EngClientCmdUnrestricted(command);
}
bool MainUiLayoutDispatch(int id) {
	if(g_mainUiHomeState.panel!=0)return false;
	auto* b=MainUiLayoutFind(id);if(!b)return false;if(!b->visible)return true;
	if(b->action==903){g_mainUiHomeState.flyout=g_mainUiHomeState.flyout==12&&g_mainUiHomeState.customMenu==id?-1:12;
		g_mainUiHomeState.customMenu=id;g_mainUiHomeState.customPage=0;g_mainUiHomeState.flyAnchor=id;g_mainUiHomeState.focus=g_mainUiHomeState.flyout<0?id:kMainUiCustomItemAction;g_mainUiHomeState.pressed=-1;return true;}
	if(b->action==910)return true;
 if(b->action>=911&&b->action<=925){if(!MainUiLayoutParamValid(b->action,b->parameter)){g_mainUiHomeState.notice=2;return true;}MainUiGameExecute(b->action,b->parameter);return true;}
	if(b->action>=904&&b->action<=909){
  if(!MainUiLayoutParamValid(b->action,b->parameter)){g_mainUiHomeState.notice=2;return true;}
  MainUiHubParameterized(b->action,b->parameter);return true;
 }
 if(b->action==900||b->action==901||b->action==902) {
		if(!MainUiLayoutParamValid(b->action,b->parameter)){g_mainUiHomeState.notice=2;return true;}
		char command[512]{},parameter[384]{};if(b->action==902)strcpy_s(command,b->parameter);else {MainUiServerConnectParameter(b->parameter,parameter,sizeof(parameter));snprintf(command,sizeof(command),"%s %s",b->action==900?"connect":"map",parameter);}
		g_mainUiHomeState.notice=0;g_mainUiHomeState.flyout=-1;if(b->action!=902)MainUiRestore();
		g_mainUiHomeState.pressed=-1;g_mainUiHomeState.inputSeed=true;g_mainUiHomeState.popupAt=0;EngClientCmdUnrestricted(command);return true;
	}
	{
		// Dispatch one resolved fixed action; never recurse through another slot.
		g_mainUiHomeState.resolving=true;MainUiDispatch(b->action);g_mainUiHomeState.resolving=false;
		if(g_mainUiHomeState.flyout>=0)g_mainUiHomeState.flyAnchor=id;return true;
	}
}
static MainUiLayoutSlot* MainUiCustomSliderSlot(int action){
 if(MainUiEditorActive()||g_mainUiHomeState.panel!=0)return nullptr;
 if(g_mainUiHomeState.flyout==12 && action>=kMainUiCustomItemAction && action<kMainUiCustomItemAction+kMainUiCustomItemMax){int count=0,perPage=MainUiCustomPageSize(),wanted=g_mainUiHomeState.customPage*perPage+action-kMainUiCustomItemAction;
  for(int i=0;i<g_mainUiAppliedLayout.count;++i){auto& b=g_mainUiAppliedLayout.slots[i];if(!b.visible||b.parent!=g_mainUiHomeState.customMenu)continue;if(count++==wanted)return b.action==910?&b:nullptr;}return nullptr;}
 auto* b=MainUiLayoutFind(action);return b&&b->visible&&b->parent<0&&b->action==910?b:nullptr;
}
bool MainUiCustomSlider(int action){return MainUiCustomSliderSlot(action)!=nullptr;}
bool MainUiPlaybackSlider(int action){
 if(MainUiEditorActive())return false;
 if(g_mainUiHomeState.panel==1)return action==929;
 if(g_mainUiHomeState.panel!=0)return false;
 if(g_mainUiHomeState.flyout==12&&action>=kMainUiCustomItemAction&&action<kMainUiCustomItemAction+kMainUiCustomItemMax){int count=0,wanted=g_mainUiHomeState.customPage*MainUiCustomPageSize()+action-kMainUiCustomItemAction;for(int i=0;i<g_mainUiAppliedLayout.count;++i){const auto& b=g_mainUiAppliedLayout.slots[i];if(!b.visible||b.parent!=g_mainUiHomeState.customMenu)continue;if(count++==wanted)return b.action==929;}return false;}
 auto* b=MainUiLayoutFind(action);return b&&b->visible&&b->parent<0&&b->action==929;
}
void MainUiPlaybackStep(int action,int direction){if(!MainUiPlaybackSlider(action))return;const auto state=SkeetoBackgroundGetPlayback();if(state.seekable)SkeetoBackgroundSeek(state.position+direction*50000000LL);}
void MainUiCustomSliderSet(int action,float fraction,int direction,bool throttled,bool final) {
 if (const auto* b = MainUiCustomSliderSlot(action))
  MainUiSetCvarSlider(*b, g_mainUiHomeState.textRevision, fraction, direction, throttled, final);
}
void MainUiCustomSliderDrag(int action,int x,bool final){for(int i=0;i<g_mainUiHomeState.buttonCount;++i){const auto& b=g_mainUiHomeState.buttons[i];if(b.action!=action)continue;int padding=(b.x1-b.x0)/24;if(padding<4)padding=4;int span=b.x1-b.x0-2*padding;if(span<=0)return;float f=float(x-b.x0-padding)/span;if(f<0)f=0;if(f>1)f=1;MainUiCustomSliderSet(action,f,0,true,final);return;}}
int MainUiSlotHeight(int action, int height, int bodyFontPx, bool titleOverride) {
	const int minimum = bodyFontPx + 16;
	if ((action == 910 || action == 929) && !titleOverride && height < minimum)
		return minimum;
	return height;
}

void MainUiDrawSlot(const MainUiLayoutSlot& b,int x,int y,int w,int h,bool registration,int hoverId,int inputId,int fontOverride,const wchar_t* titleOverride) {
	const int id=inputId<0?b.id:inputId;
	h = MainUiSlotHeight(b.action, h, g_mainUiHomeState.fontPx[2], titleOverride != nullptr);
	if(registration){if(g_mainUiHomeState.buttonCount<kMainUiHitMax)g_mainUiHomeState.buttons[g_mainUiHomeState.buttonCount++]={x,y,x+w,y+h,id};return;}
	const MainUiSlotPaintState paint{g_mainUiHomeState.fonts, g_mainUiHomeState.fontPx, g_mainUiHomeState.underlay, g_mainUiHomeState.mouseMode,
		g_mainUiHomeState.focus, g_mainUiHomeState.pressed, g_mainUiHomeState.backdrop, g_mainUiHomeState.textRevision};
	MainUiPaintSlot(b, paint, id, x, y, w, h, hoverId, fontOverride, titleOverride);
}
void MainUiDrawLayout(bool registration) {
    // Any open flyout owns the screen. Home buttons stay out of both pixels and hits.
    if(g_mainUiHomeState.flyout>=0)return;
	float s=(g_mainUiHomeState.width-48.f)/1040.f;float v=(g_mainUiHomeState.height-48.f)/600.f;if(v<s)s=v;
	auto U=[=](int n){return(int)(n*s+.5f);};int ox=(g_mainUiHomeState.width-U(1040))/2,oy=(g_mainUiHomeState.height-U(600))/2;
	int mx=0,my=0,hover=-1;
	if(!registration&&g_mainUiHomeState.mouseMode&&!g_mainUiHomeState.underlay.load(std::memory_order_relaxed)&&MainUiMouse(&mx,&my))hover=MainUiHit(mx,my);
	for(int i=0;i<g_mainUiAppliedLayout.count;++i) {
		const auto& b=g_mainUiAppliedLayout.slots[i];if(!b.visible||b.parent>=0)continue;
        if(MainUiIsElement(b.action)){if(MainUiElementVisible(b.action)){if(b.action==937)MainUiDrawFriends(b,ox+U(b.x),oy+U(b.y),U(b.w),U(b.h),registration);else if(MainUiIsAccentLine(b.action)){if(!registration)MainUiDrawAccentLine(b,ox+U(b.x),oy+U(b.y),U(b.w),U(b.h));}else if(!registration)MainUiDrawElement(b,ox+U(b.x),oy+U(b.y),U(b.w),U(b.h));}continue;}
		MainUiDrawSlot(b,ox+U(b.x),oy+U(b.y),U(b.w),U(b.h),registration,hover);
	}
}
int MainUiCustomChildren(int* indices) {
 int count=0;for(int i=0;i<g_mainUiAppliedLayout.count;++i)if(g_mainUiAppliedLayout.slots[i].visible&&g_mainUiAppliedLayout.slots[i].parent==g_mainUiHomeState.customMenu)indices[count++]=i;return count;
}
static bool MainUiCustomServerList(){if(g_mainUiHomeState.customMenu==217)return true;for(int i=0;i<g_mainUiAppliedLayout.count;++i)if(g_mainUiAppliedLayout.slots[i].visible&&g_mainUiAppliedLayout.slots[i].parent==g_mainUiHomeState.customMenu&&g_mainUiAppliedLayout.slots[i].action==900)return true;return false;}
int MainUiCustomPageSize(){if(MainUiCustomServerList())return kMainUiCustomServerPageSize;for(int i=0;i<g_mainUiAppliedLayout.count;++i)if(g_mainUiAppliedLayout.slots[i].visible&&g_mainUiAppliedLayout.slots[i].parent==g_mainUiHomeState.customMenu&&g_mainUiAppliedLayout.slots[i].action==910)return 5;return 9;}
void MainUiCustomBack() {
 auto* menu=MainUiLayoutFind(g_mainUiHomeState.customMenu);int parent=menu?menu->parent:-1;
 if(parent>=0){g_mainUiHomeState.customMenu=parent;g_mainUiHomeState.customPage=0;g_mainUiHomeState.focus=kMainUiCustomItemAction;}
 else {g_mainUiHomeState.flyout=-1;g_mainUiHomeState.focus=g_mainUiHomeState.customMenu;}g_mainUiHomeState.pressed=-1;
}
bool MainUiCustomDispatch(int action) {
 if(action==318){MainUiCustomBack();return true;}
 if(action==320){g_mainUiHomeState.queryServers=!g_mainUiHomeState.queryServers;MainUiSettingsChanged();++g_mainUiHomeState.textRevision;return true;}
 if(action==321){MainUiEditorAddServer(g_mainUiHomeState.customMenu);return true;}
 int indices[kMainUiLayoutMax]{};int count=MainUiCustomChildren(indices),perPage=MainUiCustomPageSize();
 if(action==319){g_mainUiHomeState.customPage=(g_mainUiHomeState.customPage+1)%((count+perPage-1)/perPage? (count+perPage-1)/perPage:1);g_mainUiHomeState.focus=kMainUiCustomItemAction;return true;}
 if(action<kMainUiCustomItemAction||action>=kMainUiCustomItemAction+kMainUiCustomItemMax)return false;
 int at=g_mainUiHomeState.customPage*perPage+action-kMainUiCustomItemAction;if(at>=count)return true;
 int id=g_mainUiAppliedLayout.slots[indices[at]].id;if(g_mainUiAppliedLayout.slots[indices[at]].action==910)return true;g_mainUiHomeState.flyout=-1;
 MainUiLayoutDispatch(id);return true;
}
void MainUiDrawCustomFlyout(bool registration) {
 auto* menu=MainUiLayoutFind(g_mainUiHomeState.customMenu);if(!menu||menu->action!=903)return;
 int indices[kMainUiLayoutMax]{};int count=MainUiCustomChildren(indices),perPage=MainUiCustomPageSize(),pages=(count+perPage-1)/perPage;
 if(g_mainUiHomeState.customPage<0||g_mainUiHomeState.customPage>=(pages?pages:1))g_mainUiHomeState.customPage=0;
 float s=(g_mainUiHomeState.width-48.f)/1040.f;float v=(g_mainUiHomeState.height-48.f)/600.f;if(v<s)s=v;
 auto U=[=](int n){return(int)(n*s+.5f);};int ox=(g_mainUiHomeState.width-U(1040))/2,oy=(g_mainUiHomeState.height-U(600))/2;
 const bool servers=MainUiCustomServerList();
 // Server lists reuse the raised wide 2-column chrome from skeeto_mainui_hub.h (16/1008, list 140, footer 510, 11x2=22).
 int x=ox+U(servers?16:312),y=oy+U(servers?24:122),hover=-1,mx=0,my=0;COLORREF accent=MainUiAccentColor();
 if(!registration){if(!g_mainUiHomeState.underlay&&MainUiMouse(&mx,&my))hover=MainUiHit(mx,my);
  COLORREF backdrop=MainUiBackdropColor(MainUiSlotColor(menu->color));SurfColor(GetRValue(backdrop),GetGValue(backdrop),GetBValue(backdrop),MulDiv(245,g_mainUiHomeState.backdrop,100));
  SurfFill(x,y,x+U(servers?1008:728),oy+U(servers?560:558));SurfColor(GetRValue(accent),GetGValue(accent),GetBValue(accent),255);SurfFill(x,y,x+U(3),oy+U(servers?560:558));
  MainUiText(g_mainUiHomeState.fonts[1],x+U(18),oy+U(servers?40:136),accent,MainUiSlotTitle(*menu),U(servers?984:692));
  if(!count)MainUiText(g_mainUiHomeState.fonts[2],x+U(18),oy+U(servers?140:192),RGB(180,188,197),UiText(UiId::MainUiCustomEmpty,L"暂无子项；进入编辑模式后新增按钮。"),U(servers?984:692));
 }
 if(servers){
  const int cols=2,gap=24,colW=(984-gap)/2,listY=140,pitch=33,rowH=31;
  for(int i=0;i<perPage&&g_mainUiHomeState.customPage*perPage+i<count;++i){const auto& b=g_mainUiAppliedLayout.slots[indices[g_mainUiHomeState.customPage*perPage+i]];
   const int col=i%cols,row=i/cols;
   MainUiDrawSlot(b,x+U(12+col*(colW+gap)),oy+U(listY+row*pitch),U(colW),U(rowH),registration,hover,kMainUiCustomItemAction+i);}
  const int fy=oy+U(510),btnW=234,btnGap=16;int bx=x+U(12);
  MainUiLayoutSlot chrome=MainUiLayoutBlank();chrome.font=0;chrome.id=320;
  MainUiDrawSlot(chrome,bx,fy,U(btnW),U(32),registration,hover,-1,-1,UiText(g_mainUiHomeState.queryServers?UiId::MainUiQueryOn:UiId::MainUiQueryOff,g_mainUiHomeState.queryServers?L"状态查询：开":L"状态查询：关"));
  bx+=U(btnW+btnGap);chrome.id=321;MainUiDrawSlot(chrome,bx,fy,U(btnW),U(32),registration,hover,-1,-1,UiText(UiId::MainUiAddServer,L"添加服务器"));
  bx+=U(btnW+btnGap);chrome.id=318;MainUiDrawSlot(chrome,bx,fy,U(btnW),U(32),registration,hover,-1,-1,UiText(UiId::MainUiCustomBack,L"返回上级"));
  if(pages>1){bx+=U(btnW+btnGap);chrome.id=319;MainUiDrawSlot(chrome,bx,fy,U(btnW),U(32),registration,hover,-1,-1,UiText(UiId::MainUiCustomNext,L"下一页"));}
 }else{
  for(int i=0;i<perPage&&g_mainUiHomeState.customPage*perPage+i<count;++i){const auto& b=g_mainUiAppliedLayout.slots[indices[g_mainUiHomeState.customPage*perPage+i]];
   MainUiDrawSlot(b,x+U(18),y+U(53+i*(perPage==5?60:36)),U(b.action==910?(b.w<320?b.w:320):692),U(b.action==910?36:perPage==5?56:32),registration,hover,kMainUiCustomItemAction+i);}
  MainUiLayoutSlot back=MainUiLayoutBlank();back.id=318;back.font=0;
  MainUiDrawSlot(back,x+U(18),oy+U(514),U(316),U(32),registration,hover,-1,-1,UiText(UiId::MainUiCustomBack,L"返回上级"));
  if(pages>1){back.id=319;MainUiDrawSlot(back,x+U(380),oy+U(514),U(330),U(32),registration,hover,-1,-1,UiText(UiId::MainUiCustomNext,L"下一页"));}
 }
}
