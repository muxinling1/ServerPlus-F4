#include "ui_main/skeeto_mainui_layout.h"

#include "ui_main/skeeto_mainui_services.h"

#include <Windows.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>

MainUiAppliedLayout g_mainUiAppliedLayout;

struct LayoutDraft {
	MainUiAppliedLayout layout;
	bool seen[kMainUiLayoutMax]{};
	bool read = false;
	bool bad = false;
	bool accentLinePresent = false;
	int version = 0;
};

static constexpr const char* kMainUiConfigHeader="SKEETO_MAINMENU_UI=1\n";

static void ResetLayout(MainUiAppliedLayout& layout) {
	MainUiLayoutDefault(layout.slots, &layout.count);
	layout.hideDecor = false;
}

void MainUiLayoutReset() {
	ResetLayout(g_mainUiAppliedLayout);
}

// Subpages follow the same hint component visibility as the homepage preset.
bool MainUiLayoutHasNavigationHint() {
 for(int i=0;i<g_mainUiAppliedLayout.count;++i){const auto& b=g_mainUiAppliedLayout.slots[i];if(b.action==935&&b.visible&&b.opacity!=0&&b.parent<0)return true;}
 return false;
}
static int MainUiHexDigit(char c) {
	return c>='0'&&c<='9'?c-'0':c>='A'&&c<='F'?c-'A'+10:c>='a'&&c<='f'?c-'a'+10:-1;
}
template<class Append> static bool MainUiLayoutSerialize(Append append) {
 bool ok=append("mainmenu_layout_v=1\nmainmenu_layout_count=%d\nmainmenu_layout_decor=%d\nmainmenu_layout_accent_elem=1\n",g_mainUiAppliedLayout.count,g_mainUiAppliedLayout.hideDecor?0:1);
 for(int i=0;i<g_mainUiAppliedLayout.count;++i){const auto& b=g_mainUiAppliedLayout.slots[i];ok=append("mainmenu_layout_row_%d=%d,%d,%d,%d,%d,%d,%d,%d,%d,%d\n",i,b.id,b.action,b.x,b.y,b.w,b.h,b.visible,b.color,b.opacity,b.font)&&ok;ok=append("mainmenu_layout_parent_%d=%d\n",i,b.parent)&&ok;
  for(int field=0;field<2;++field){const char* text=field?b.parameter:b.title;int length=(int)strlen(text);for(int chunk=0;chunk<(field?8:4);++chunk){char hex[97]{};int n=0;for(int k=chunk*48;k<(chunk+1)*48&&k<length;++k){unsigned c=(unsigned char)text[k];hex[n++]="0123456789ABCDEF"[c>>4];hex[n++]="0123456789ABCDEF"[c&15];}ok=append("mainmenu_layout_%s_%d_%d=%s\n",field?"param":"title",i,chunk,hex)&&ok;}}
 }return ok;
}
static bool MainUiLayoutReadLine(LayoutDraft& draft, const char* line) {
	if (strncmp(line,"mainmenu_layout_",16)) return false;
	draft.read=true;
	int v=0,index=-1,chunk=-1,pos=0;
	if (sscanf(line,"mainmenu_layout_v=%d",&v)==1) {draft.version=v;return true;}
	if (sscanf(line,"mainmenu_layout_count=%d",&v)==1) {
		if(v<0||v>kMainUiLayoutMax)draft.bad=true;else draft.layout.count=v;return true;
	}
	if (sscanf(line,"mainmenu_layout_decor=%d",&v)==1) {draft.layout.hideDecor=v==0;return true;}
	if (sscanf(line,"mainmenu_layout_accent_elem=%d",&v)==1) {draft.accentLinePresent=true;return true;}
	if (sscanf(line,"mainmenu_layout_row_%d=%n",&index,&pos)==1 && pos) {
		if(index<0||index>=kMainUiLayoutMax){draft.bad=true;return true;}
		MainUiLayoutSlot b=MainUiLayoutBlank();b.parent=draft.layout.slots[index].parent;int* fields[]={&b.id,&b.action,&b.x,&b.y,&b.w,&b.h,&b.visible,&b.color,&b.opacity,&b.font};
		const char* p=line+pos;
		for(int k=0;k<10;++k) {
			char* end=nullptr;const long n=strtol(p,&end,10);
			if(end==p||n<-100000||(k==7?!MainUiColorValid((int)n):n>100000)||(k<9?*end!=',':*end!='\r'&&*end!='\n'&&*end!=0)){draft.bad=true;return true;}
			*fields[k]=(int)n;p=end+(k<9?1:0);
		}
		// Metadata may precede geometry: preserve accumulated text chunks.
		memcpy(b.title,draft.layout.slots[index].title,sizeof(b.title));memcpy(b.parameter,draft.layout.slots[index].parameter,sizeof(b.parameter));
		draft.layout.slots[index]=b;draft.seen[index]=true;return true;
	}
	pos=0;
	if(sscanf(line,"mainmenu_layout_parent_%d=%n",&index,&pos)==1&&pos){
		char* end=nullptr;long parent=strtol(line+pos,&end,10);
		if(index<0||index>=kMainUiLayoutMax||end==line+pos||parent<-1||parent>=600+kMainUiLayoutMax||(*end&&*end!='\r'&&*end!='\n'))draft.bad=true;
		else draft.layout.slots[index].parent=(int)parent;return true;
	}
	pos=0;bool parameter=false;
	if(!(sscanf(line,"mainmenu_layout_title_%d_%d=%n",&index,&chunk,&pos)==2 && pos)) {
		pos=0;parameter=true;
		if(!(sscanf(line,"mainmenu_layout_param_%d_%d=%n",&index,&chunk,&pos)==2 && pos)){draft.bad=true;return true;}
	}
	if(index<0||index>=kMainUiLayoutMax||chunk<0||chunk>=(parameter?8:4)){draft.bad=true;return true;}
	char* dst=parameter?draft.layout.slots[index].parameter:draft.layout.slots[index].title;
	const int cap=parameter?384:192;const char* p=line+pos;const size_t n=strcspn(p,"\r\n");
	if(n>96||n%2){draft.bad=true;return true;}
	memset(dst+chunk*48,0,48);
	for(size_t k=0;k<n/2;++k) {
		int a=MainUiHexDigit(p[2*k]),b=MainUiHexDigit(p[2*k+1]);int offset=chunk*48+(int)k;
		if(a<0||b<0||offset>=cap-1||!(a||b)){draft.bad=true;return true;}
		dst[offset]=(char)((a<<4)|b);
	}
	return true;
}
static bool MainUiLayoutFinalize(LayoutDraft& draft) {
	if(!draft.read)return true;
	bool good=!draft.bad&&draft.version==1;
	for(int i=0;i<draft.layout.count && good;++i) {
		auto& b=draft.layout.slots[i];good=draft.seen[i]&&MainUiActionKnown(b.action)
			&& (!MainUiIsElement(b.action)||b.parent<0)
			&& (MainUiActionKnown(b.id)||b.id>=600&&b.id<600+kMainUiLayoutMax);
		for(int j=0;j<i;++j) if(draft.layout.slots[j].id==b.id)good=false;
		if(b.title[0]&&!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,b.title,-1,b.text,64))good=false;
		for(const wchar_t* p=b.text;*p;++p)if(*p<32||*p==127)good=false;
		MainUiLayoutClamp(b);
		if(b.parameter[0]&&!MainUiLayoutParamValid(b.action,b.parameter))b.parameter[0]=0;
		if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,b.parameter,-1,b.paramText,384)){b.parameter[0]=0;b.paramText[0]=0;}
	}
 int parents[kMainUiLayoutMax]{};
 for(int i=0;i<draft.layout.count&&good;++i){parents[i]=-1;if(draft.layout.slots[i].parent<0)continue;
  for(int j=0;j<draft.layout.count;++j)if(draft.layout.slots[j].id==draft.layout.slots[i].parent)parents[i]=j;
  if(parents[i]<0||draft.layout.slots[parents[i]].action!=903)good=false;
 }
 for(int i=0;i<draft.layout.count&&good;++i){int at=parents[i],steps=0;while(at>=0){if(at==i||++steps>draft.layout.count){good=false;break;}at=parents[at];}}

	// Older saved layouts have no 938 slot; keep the previous hardcoded bar (0,101,46,3).
	if(good){
		bool has=false;for(int i=0;i<draft.layout.count;++i)if(MainUiIsAccentLine(draft.layout.slots[i].action))has=true;
		if(!has&&!draft.accentLinePresent&&draft.layout.count<kMainUiLayoutMax){
			int id=705;for(int offset=0;offset<kMainUiLayoutMax;++offset){int cand=705+(offset%(kMainUiLayoutMax));bool used=false;for(int i=0;i<draft.layout.count;++i)if(draft.layout.slots[i].id==cand)used=true;if(!used){id=cand;break;}}
			auto& b=draft.layout.slots[draft.layout.count++];b=MainUiLayoutBlank();b.id=id;b.action=938;b.x=0;b.y=101;b.w=46;b.h=3;b.color=-1;b.parent=-1;MainUiLayoutClamp(b);
		}
		draft.accentLinePresent=true;
	}
	return good;
}

bool MainUiConfigWriteProfile(char* body, const MainUiConfigValues& v){
 size_t used=0;auto append=[&](const char* format,auto... args){int n=snprintf(body+used,kMainUiProfileBytes-used,format,args...);if(n<0||(size_t)n>=kMainUiProfileBytes-used)return false;used+=n;return true;};
 return append("%s",kMainUiConfigHeader)&&append("enabled=%d\naccent=%d\nbackdrop=%d\nmode=%d\ndifficulty=%d\nrecord_servers=%d\nquery_servers=%d\nrecord_battles=%d\nbutton_limit=%d\n",v.enabled,v.accent,v.backdrop,v.mode,v.difficulty,v.recent,v.query,v.battles,v.limit)&&append("show_hints=%d\nshow_version=%d\nshow_game_name=%d\ntext_auto_scale=%d\nshow_logo=%d\nshow_accent_line=%d\n",v.hints,v.version,v.gameName,v.textAutoScale,v.logo,v.accentLine)&&append("backdrop_follow=%d\nbackdrop_rgb=%d\nfixed_shortcuts=%d\n",v.backdropFollow,v.backdropRgb,v.fixedShortcuts)&&MainUiLayoutSerialize(append);
}

bool MainUiConfigReadProfile(const char* body, MainUiConfigValues& out) {
 const size_t header=strlen(kMainUiConfigHeader);
 if(strncmp(body,kMainUiConfigHeader,header))return false;
 // Startup and Paint serialize profile import. Keep the large draft off the stack.
 static LayoutDraft draft;
 ResetLayout(draft.layout);
 memset(draft.seen, 0, sizeof(draft.seen));
 draft.read = draft.bad = draft.accentLinePresent = false;
 draft.version = 0;
 MainUiConfigValues v{};int* values[]={&v.enabled,&v.accent,&v.backdrop,&v.mode,&v.difficulty,&v.recent,&v.query,&v.battles,&v.limit,&v.hints,&v.version,&v.gameName,&v.textAutoScale,&v.logo,&v.accentLine,&v.backdropFollow,&v.backdropRgb,&v.fixedShortcuts};
 static const char* names[]={"enabled","accent","backdrop","mode","difficulty","record_servers","query_servers","record_battles","button_limit","show_hints","show_version","show_game_name","text_auto_scale","show_logo","show_accent_line","backdrop_follow","backdrop_rgb","fixed_shortcuts"};
 static const int maximum[]={1,5,100,6,3,1,1,1,kMainUiLayoutMax,1,1,1,1,1,1,1,0xffffff,1};unsigned mask=0;bool layoutVersion=false,layoutCount=false,layoutDecor=false,layoutAccentElem=false;
 unsigned short fields[kMainUiLayoutMax]{};int keyCount=0;const char* p=body+header;bool ok=true;
 while(*p&&ok){const char* end=strchr(p,'\n');if(!end)end=p+strlen(p);size_t length=end-p;if(length&&p[length-1]=='\r')--length;
  if(length>240){ok=false;break;}if(length&&*p!='#'&&*p!=';'){
   char line[256]{};memcpy(line,p,length);char* eq=strchr(line,'=');if(!eq||eq==line||(size_t)(eq-line)>=80||keyCount>=kMainUiLayoutMax*14+32){ok=false;break;}
   char key[80]{};memcpy(key,line,eq-line);++keyCount;
   if(!strncmp(key,"mainmenu_layout_",16)){
    const bool versionKey=!strcmp(key,"mainmenu_layout_v"),countKey=!strcmp(key,"mainmenu_layout_count"),decorKey=!strcmp(key,"mainmenu_layout_decor"),accentElemKey=!strcmp(key,"mainmenu_layout_accent_elem");
    if(versionKey||countKey||decorKey||accentElemKey){if((versionKey&&layoutVersion)||(countKey&&layoutCount)||(decorKey&&layoutDecor)||(accentElemKey&&layoutAccentElem)){ok=false;break;}char* tail=nullptr;long n=strtol(eq+1,&tail,10);if(tail==eq+1||*tail||(versionKey?n!=1:countKey?n<0||n>kMainUiLayoutMax:n<0||n>1)){ok=false;break;}}
    else {int index=-1,chunk=-1,pos=0,bit=-1;
     if(sscanf(key,"mainmenu_layout_row_%d%n",&index,&pos)==1&&pos&&key[pos]==0)bit=0;
     else {pos=0;if(sscanf(key,"mainmenu_layout_parent_%d%n",&index,&pos)==1&&pos&&key[pos]==0)bit=1;
      else {pos=0;if(sscanf(key,"mainmenu_layout_title_%d_%d%n",&index,&chunk,&pos)==2&&pos&&key[pos]==0&&chunk>=0&&chunk<4)bit=2+chunk;
       else {pos=0;if(sscanf(key,"mainmenu_layout_param_%d_%d%n",&index,&chunk,&pos)==2&&pos&&key[pos]==0&&chunk>=0&&chunk<8)bit=6+chunk;}}}
     if(index<0||index>=kMainUiLayoutMax||bit<0||(fields[index]&(1u<<bit))){ok=false;break;}fields[index]|=1u<<bit;
    }
    layoutVersion|=versionKey;layoutCount|=countKey;layoutDecor|=decorKey;layoutAccentElem|=accentElemKey;MainUiLayoutReadLine(draft, line);
   }
   else {int at=-1;for(int i=0;i<(int)_countof(names);++i)if(!strcmp(key,names[i]))at=i;if(at>=0){if(mask&(1u<<at)){ok=false;break;}char* tail=nullptr;long number=strtol(eq+1,&tail,10);if(tail==eq+1||*tail||number<(at==8?256:0)||number>maximum[at]||(at==8&&number!=256&&number!=512)){ok=false;break;}*values[at]=(int)number;mask|=1u<<at;}}
  }p=*end?end+1:end;
 }
 ok=ok&&(mask&255)==255&&layoutVersion&&layoutCount&&layoutDecor&&draft.layout.count<=v.limit;
 for(int i=0;i<kMainUiLayoutMax&&ok;++i){if(i>=draft.layout.count){if(fields[i])ok=false;continue;}
  const auto& b=draft.layout.slots[i];wchar_t text[384]{};
  if(fields[i]!=16383||(b.parameter[0]&&(!MainUiLayoutParamValid(b.action,b.parameter)||!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,b.parameter,-1,text,384))))ok=false;
 }
 ok=ok&&MainUiLayoutFinalize(draft);

 if(!ok)return false;
 g_mainUiAppliedLayout = draft.layout;
 out = v;
 return true;
}
