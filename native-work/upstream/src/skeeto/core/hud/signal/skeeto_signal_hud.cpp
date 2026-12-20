#include "hud/ammo/skeeto_weapon_capacity.h"
#include "shared/skeeto_animation_clock.h"
#include "hud/signal/skeeto_signal_hud.h"
#include "hud/signal/skeeto_signal_art.h"
#include "view/skeeto_xhair_engine.h"
#include "hud/satellite/skeeto_elim_hud.h"
#include "hud/satellite/skeeto_si_presence_hud.h"
#include "hud/team/skeeto_team_hud_icons.h"
#include "navigation/skeeto_navigation.h"
#include "killfeed/skeeto_killfeed_mod.h"
#include "settings/skeeto_hud_gate_settings.h"
#include "shared/skeeto_ui_text.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "hud/satellite/skeeto_memory_hud.h"
#include "hud/satellite/skeeto_netgraph_hud.h"
#include "killfeed/skeeto_killfeed_types.h"
#include "hud/world/skeeto_director_phase_hud.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include <cmath>
#include <algorithm>
#include <array>
#include <cstdio>

namespace {
using namespace signal_art;
struct Palette { COLORREF paper, muted, ink, healthy, warning, danger; };
constexpr Palette signalColors{RGB(255,246,220),RGB(178,192,191),RGB(8,17,21),
	RGB(107,249,204),RGB(255,185,38),RGB(255,108,77)};
constexpr Palette printColors{RGB(255,239,208),RGB(186,177,157),RGB(16,15,12),
	RGB(191,219,163),RGB(255,191,85),RGB(255,76,52)};
constexpr Palette orbitColors{RGB(242,250,255),RGB(172,202,230),RGB(3,12,33),
	RGB(78,237,255),RGB(255,197,87),RGB(255,77,108)};
constexpr Palette koiColors{RGB(255,248,221),RGB(206,197,175),RGB(19,16,17),
	RGB(101,237,192),RGB(255,198,87),RGB(255,87,54)};
bool isKoi() { return g_hudSuite==HudSuite::Koi; }
bool isPrint() { return g_hudSuite==HudSuite::DeadPrint; }
bool isOrbit() { return g_hudSuite==HudSuite::Orbit; }
Palette colors = signalColors;
const auto& [Paper,Muted,Ink,Mint,Gold,Coral] = colors;

struct Layout {
	float scale;
	int w, h, centerX, centerY;
	struct {
		int leftDrop, rightDrop, castCenter, directorY, feedY;
	} print;
	struct { int drop, feed; } orbit;
	struct { int left, right, roster, margin; } koi;
	const Atlas* atlas;
	DWORD now;
	SurfOwnedHudFont name, caption, title, micro;
	const TeamHudSlot* self;
	int px(int v) const { return int(v*scale + .5f); }
};
Layout ui{};
bool presented = false;
int failedEpoch[] = {-1,-1,-1,-1,-1};
static_assert(_countof(failedEpoch)==int(HudSuite::Koi)+1);
struct HealthTrail {
	void* pawn;
	int userid, capacity, last, peak;
	DWORD seen, hit;
};
std::array<HealthTrail,kTeamHudCardMax+1> trails{};
struct Level {
	DWORD sampled;
	int chapter, total;
	wchar_t name[80];
	wchar_t lines[8][80];
	int lineCount, width, fontEpoch;
};
Level level{};

void tint(COLORREF c, int a) {
	SurfColor(GetRValue(c), GetGValue(c), GetBValue(c), a);
}

void box(int x, int y, int w, int h, COLORREF c, int a = 255) {
	if (w <= 0 || h <= 0) return;
	tint(c,a);
	SurfFill(ui.px(x),ui.px(y),ui.px(x+w),ui.px(y+h));
}

// Supply texel boundaries. Source maps normalized UVs into its own
// half-texel inset, so undo that mapping once (including mirrored fades).
void blit(Region r, int x, int y, int w, int h, COLORREF c, int alpha,
	bool mirror = false, bool flip = false) {
	if (w <= 0 || h <= 0 || alpha <= 0 || !ui.atlas) return;
	const Atlas& a = *ui.atlas;
	const float u0 = (r.x-.5f)/(a.width-1), u1 = (r.x+r.w-.5f)/(a.width-1);
	const float v0 = (r.y-.5f)/(a.height-1), v1 = (r.y+r.h-.5f)/(a.height-1);
	tint(c,alpha);
	if (!SurfDrawTexturedUv(x,y,x+w,y+h,a.id,mirror ? u1 : u0,flip ? v1 : v0,
		mirror ? u0 : u1,flip ? v0 : v1)) {
		ui.atlas = nullptr;
		failedEpoch[int(a.suite)] = SurfUiFontEpoch();
	}
}

void soft(Mark key, int x, int y, int w, int h, COLORREF c, int alpha,
	bool mirror=false, bool flip=false) {
	if (!ui.atlas) return;
	blit(ui.atlas->marks[key],ui.px(x),ui.px(y),ui.px(x+w)-ui.px(x),ui.px(y+h)-ui.px(y),
		c,alpha,mirror,flip);
}

void brush(int x, int y, int w, int h, COLORREF color, int alpha=255) {
	soft(Dots,x-w/16,y,w+w/8,h,color,alpha);
}

void corner(bool right, bool bottom, COLORREF color, int alpha) {
	if (!ui.atlas) return;
	const auto r = ui.atlas->marks[Dots];
	blit(r,right ? ui.px(ui.w)-r.w : 0,bottom ? ui.px(ui.h)-r.h : 0,r.w,r.h,color,alpha,right,bottom);
}

// Both ends of a clipped run use the same rounding as its screen position.
void stamp(Mark key, int x, int y, COLORREF c, int alpha=255, int from=0, int to=-1) {
	if (!ui.atlas) return;
	auto r = ui.atlas->marks[key];
	const int left = ui.px(from);
	const int end = to < 0 ? r.w : ui.px(to);
	r.x += left;
	r.w = end-left;
	blit(r,ui.px(x)+left,ui.px(y),r.w,r.h,c,alpha);
}

void label(const SurfOwnedHudFont& font, int x, int cy, int width, const wchar_t* text,
	COLORREF color, bool right = false) {
	if (!text || !*text || width <= 0) return;
	const int limit = ui.px(width);
	int tw = SurfTextWFont(font.handle,text);
	wchar_t cut[96]{};
	if (tw > limit) {
		int lo = 0, hi = int((std::min)(wcslen(text), _countof(cut)-4));
		while (lo < hi) {
			const int mid = (lo+hi+1)/2;
			wmemcpy(cut,text,mid);
			wcscpy_s(cut+mid,_countof(cut)-mid,L"...");
			if (SurfTextWFont(font.handle,cut) <= limit) lo = mid;
			else hi = mid-1;
		}
		if (lo && IS_HIGH_SURROGATE(text[lo-1])) --lo;
		if (!lo) return;
		wmemcpy(cut,text,lo);
		wcscpy_s(cut+lo,_countof(cut)-lo,L"...");
		text = cut;
		tw = SurfTextWFont(font.handle,text);
	}
	SurfTextAt(font.handle,ui.px(x) + (right ? limit-tw : 0),ui.px(cy)-font.linePx/2,color,text);
}

int advance(char ch, int h) { return (h*(ch == ':' ? 38 : 68)+50)/100; }

int digits(int x, int cy, int h, const char* value, COLORREF c, bool right = false) {
	int w = h/12;
	for (const char* p=value; *p; ++p) w += advance(*p,h);
	if (right) x -= w;
	for (const char* p=value; *p && ui.atlas; ++p) {
		const auto& art = *ui.atlas;
		const auto r = *p == ':' ? art.colon : *p == '-' ? art.dash : art.numbers[h][*p-'0'];
		blit(r,ui.px(x),ui.px(cy)-r.h/2,r.w,r.h,c,255);
		x += advance(*p,h);
	}
	return w;
}

int number(int x, int cy, int h, int value, COLORREF c, bool right=false, bool pad=false) {
	char buf[16];
	if (value < 0) return digits(x,cy,h,"--",Muted,right);
	sprintf_s(buf,pad ? "%02d" : "%d",value);
	return digits(x,cy,h,buf,c,right);
}

void icon(int x, int y, int w, int h, int kind, const char* melee = nullptr) {
	if (kind == TW_None) return;
	if (!TeamHudTryDrawWepIconLetterbox(ui.px(x),ui.px(y),ui.px(w),ui.px(h),kind,melee))
		label(ui.caption,x,y+h/2,w,TeamHudWepLabel(kind),Paper);
}

COLORREF condition(const TeamHudSlot& s) {
	if (s.dead) return Muted;
	if (s.cap || s.hanging || s.incap || s.hp <= 24) return Coral;
	if (s.third || s.hp <= 39) return Gold;
	return Mint;
}

const wchar_t* status(const TeamHudSlot& s) {
	if (s.dead) return UiText(UiId::Text_34b1486b,L"死亡");
	if (s.revive >= 0) return UiText(UiId::Text_e8f5f3ea,L"救援");
	if (s.cap) return UiText(UiId::Text_2a093420,L"被控");
	if (s.hanging) return UiText(UiId::Text_9bb4cb32,L"挂边");
	if (s.incap) return UiText(UiId::Text_a51f774c,L"倒地");
	if (s.third) return UiText(UiId::SignalCritical,L"濒死");
	return nullptr;
}

int health(const TeamHudSlot& s) {
	return std::clamp(s.hp,0,9999) + (s.incap || s.dead ? 0 : std::clamp(s.tempHp,0,9999));
}

struct HealthSpan {
	int solid, total, peak, fade;
};

HealthSpan healthSpan(const TeamHudSlot& s,int index,int w) {
	const int cap = s.incap ? 300 : (s.maxHp > 0 ? s.maxHp : 100);
	const int solid = w*std::clamp(s.hp,0,cap)/cap;
	const int hp = (std::min)(health(s),cap);
	const int total = w*hp/cap;
	// The live bar never lags. Only the lost portion lingers. Ignore single
	// points of pill decay and discard the trail on a roster or health-cap change.
	auto& t = trails[index];
	if (t.pawn != s.sampledPawn || t.userid != s.userid || t.capacity != cap
		|| ui.now-t.seen > 250u || s.dead || hp > t.last) {
		t = {s.sampledPawn,s.userid,cap,hp,hp,ui.now,0};
	}
	if (ui.now-t.hit >= 420u) t.peak = hp;
	if (t.last-hp > 1) {
		t.peak = (std::max)(t.peak,t.last);
		t.hit = ui.now;
	}
	t.last = hp;
	t.seen = ui.now;
	const int fade=t.peak>hp ? 190-int(ui.now-t.hit)*190/420 : 0;
	return {solid,total,w*t.peak/cap,fade};
}

void healthRail(const TeamHudSlot& s, int index, int x, int y) {
	const bool self = index == kTeamHudCardMax;
	const auto fill = self ? Life : Bar;
	const auto w = Width(fill,isPrint()), h = sizes[fill].h;
	const auto [solid,total,peak,fade]=healthSpan(s,index,w);
	const COLORREF c = condition(s);
	stamp(self ? Track : Rail,x,y,Paper);
	if (fade) stamp(fill,x,y,Coral,fade,total,peak);
	stamp(fill,x,y,c,255,0,solid);
	stamp(self ? Buffer : Stripes,x,y,c,255,solid,total);
	if (s.revive >= 0 && s.revive <= 1)
		box(x,y+h+2,int(w*s.revive),3,Paper);
}

void printFace(const TeamHudSlot& s, int x, int y, int size, int ordinal) {
	const int id = TeamHudBindPlayerFace(s.steamAccount,s.character,s.incap);
	brush(x-3,y-2,size+6,size+6,condition(s),216);
	if (id >= 0) {
		tint(s.dead ? Muted : Paper,s.dead ? 134 : 255);
		SurfDrawTextured(ui.px(x),ui.px(y),ui.px(x+size),ui.px(y+size),id);
	} else {
		box(x,y,size,size,Ink,216);
		if (!s.dead && !s.incap && !s.hanging && !s.cap) {
			if (ordinal) number(x+size/2-8,y+size/2,22,ordinal,Paper);
			else label(ui.caption,x+6,y+size/2,size-12,TeamHudCharName(s.character),Paper);
		}
	}
	if (s.dead) stamp(Dead,x+size/2-13,y+size/2-12,Paper);
	else if (s.incap || s.hanging || s.cap) {
		box(x,y,size,size,Coral,82);
		const int half = size/4;
		box(x+size/2-half,y+size/2-4,half*2,8,Paper);
		box(x+size/2-4,y+size/2-half,8,half*2,Paper);
	}
}

void intensity(const TeamHudSlot& s, int x, int y) {
	const int value = std::clamp(s.intensity,0,100);
	const auto c = s.dead ? Muted : value>=80 ? Coral : value>=50 ? Gold : Paper;
	const auto meter=isOrbit() ? OrbitMeter : Rhythm;
	const int top=y-sizes[meter].h/2;
	stamp(meter,x,top,Paper,isOrbit() ? 105 : 68);
	if (value) stamp(meter,x,top,c,255,0,(std::max)(4,36*value/100));
	number(x+42,y,13,value,c);
}

constexpr COLORREF Ion = RGB(108,133,255);

void centeredNumber(int x,int cy,int h,int value,COLORREF color,bool pad=false) {
	char text[16];
	if (value<0) strcpy_s(text,"--");
	else sprintf_s(text,pad ? "%02d" : "%d",value);
	digits(x-int(strlen(text))*advance('0',h)/2,cy,h,text,color);
}

void orbitVitals(const TeamHudSlot& me) {
	const int cx=ui.w/2, hp=health(me);
	const auto c=condition(me);
	const int pulse=c==Coral ? 208-abs(int(ui.now%920)-460)/3 : 84;
	soft(Glow,cx-397,0,794,121,Ink,242);
	soft(Glow,cx-194,0,388,108,c==Coral ? Coral : Ion,pulse);
	soft(Glow,cx-87,0,174,116,Ink,186);
	const auto [solid,total,peak,fade]=healthSpan(me,kTeamHudCardMax,226);
	stamp(OrbitHeart,cx-58,2,c);
	for (int side : {-1,1}) {
		const int origin=ui.px(cx+side*59);
		auto layer=[&](Mark key,int start,int end,COLORREF tint,int alpha) {
			if (!ui.atlas || end<=start) return;
			auto tile=ui.atlas->marks[key];
			const int offset=ui.px(start);
			tile.x+=offset;
			tile.w=ui.px(end)-offset;
			blit(tile,origin+(side>0 ? offset : -ui.px(end)),ui.px(29),tile.w,tile.h,tint,alpha,side<0);
		};
		layer(OrbitScale,0,236,c,203);
		layer(OrbitWing,0,236,Muted,72);
		if (fade) layer(OrbitWing,total,peak,Coral,fade);
		layer(OrbitWing,0,solid,c,255);
		layer(OrbitWing,solid,total,Paper,248);
		if (total) soft(Glow,cx+side*(59+total)-37,42-21*total*total/(236*236),74,26,c,124);
	}
	centeredNumber(cx,53,hp<100 ? 55 : hp<1000 ? 42 : hp<10000 ? 35 : 30,hp,c==Mint ? Paper : c);
	const auto state=status(me);
	const auto title=state ? state : me.name;
	const int w=(std::min)(220,int(SurfTextWFont(ui.caption.handle,title)/ui.scale)+3);
	label(ui.caption,cx-w/2,97,w,title,c);
	if (me.tempHp>0 && !me.incap) stamp(Pill,cx+w/2+8,83,Paper);
	if (me.revive>=0 && me.revive<=1) box(cx-90,113,int(180*me.revive),4,Paper);
}

void orbitSquad(const TeamHudSlot* const* rows,int n) {
	auto& page=ui.orbit;
	page={0,43};
	int mx,my,size;
	if (skeeto_nav::MinimapBounds(mx,my,size)) {
		const int bottom=int((my+size)/ui.scale);
		if (mx<ui.px(379) && my<ui.px(276) && bottom<ui.h-535) page.drop=bottom;
		if (mx+size>ui.px(ui.w-530) && my<ui.px(184) && bottom<=ui.h-212-62*n)
			page.feed=bottom+32;
	}
	if (ui.self) orbitVitals(*ui.self);
	const int pitch=n ? (std::min)(92,(ui.h-page.feed-180)/n) : 0;
	const int faceSize=(std::min)(58,pitch-9);
	const int left=ui.w-326, top=ui.h-36-n*pitch;
	if (n) soft(Shade,ui.w-438,top-47,438,ui.h-top+47,Ink,145,true,true);
	const bool director=SignalEnabled(SigDirector);
	for (int i=0;i<n;++i) {
		const auto& s=*rows[i];
		const auto c=condition(s);
		const int cy=top+pitch*i+pitch/2, face=ui.w-65;
		const int x=face-faceSize/2, y=cy-faceSize/2;
		soft(Glow,left-56,cy-42,366,84,Ink,204);
		soft(Glow,face-48,cy-39,96,78,c,s.dead ? 24 : 59);
		const int id=TeamHudBindPlayerFace(s.steamAccount,s.character,s.incap);
		if (id>=0) {
			tint(s.dead ? Muted : Paper,s.dead ? 114 : 255);
			SurfDrawTextured(ui.px(x),ui.px(y),ui.px(x+faceSize),ui.px(y+faceSize),id);
		} else if (!s.dead) centeredNumber(face,cy,22,i+1,Paper,true);
		if (s.dead) stamp(Dead,face-13,cy-12,Paper);
		stamp(OrbitFrame,face-39,cy-31,c,s.dead ? 115 : 246);
		const auto state=status(s);
		int end=left+218;
		if (!s.dead) end-=number(end,cy-17,health(s)>999 ? 16 : 22,health(s),c,true)+10;
		if (state) {
			const int w=(std::min)(86,int(SurfTextWFont(ui.micro.handle,state)/ui.scale)+3);
			label(ui.micro,end-w,cy-17,w,state,c,true);
			end-=w+8;
		}
		label(ui.name,left,cy-17,end-left,s.name,s.dead ? Muted : Paper);
		const auto [solid,total,peak,fade]=healthSpan(s,i,218);
		stamp(OrbitRail,left,cy-2,Muted,s.dead ? 50 : 88);
		if (s.dead) continue;
		if (fade) stamp(OrbitRail,left,cy-2,Coral,fade,total,peak);
		stamp(OrbitRail,left,cy-2,c,255,0,solid);
		stamp(OrbitRail,left,cy-2,Paper,255,solid,total);
		if (total) {
			soft(Glow,left+total-22,cy-6,40,18,c,88);
			box(left+total-2,cy-2,2,10,Paper,227);
		}
		if (s.revive>=0 && s.revive<=1) box(left,cy+8,int(218*s.revive),2,Paper);
		const int gear[]={s.nade,s.kit,s.pills};
		for (int k=0;k<3;++k) icon(left+k*33,cy+10,27,22,gear[k]);
		if (director) intensity(s,left+143,cy+21);
	}
}

void orbitWeapon(const int (&kinds)[5],int slot,int clip,int reserve,int capacity) {
	const auto& me=*ui.self;
	const int cx=139, cy=ui.h-135;
	const bool loaded=clip>=0 && capacity>0;
	const float fraction=loaded ? (std::min)(1.f,float(clip)/capacity) : 1.f;
	const auto c=fraction<=.15f ? Coral : fraction<=.33f ? Gold : Mint;
	soft(Shade,0,ui.h-320,685,320,Ink,170,false,true);
	if (ui.self==&g_teamHudLocal) {
		const int speed=int(std::clamp(LocalHorizSpeed(),0.f,9999.f)+.5f);
		number(512,cy-34,16,speed,speed>=300 ? Gold : Mint,true);
		stamp(Unit,521,cy-40,Muted);
	}
	soft(Glow,0,cy-133,278,266,c==Mint ? Ion : c,c==Coral ? 224-abs(int(ui.now%920)-460)/3 : 145);
	soft(Glow,cx-107,cy-108,214,216,Ink,249);
	stamp(OrbitDial,cx-103,cy-103,Paper,217);
	stamp(OrbitCharge,cx-103,cy-103,c,57);
	if (ui.atlas && loaded && clip) {
		// Reveal the symmetric sweep by angle, so every notch costs the same ammo.
		auto r=ui.atlas->marks[OrbitCharge];
		const int skip=fraction==1.f ? 0 : ui.px(int(103-85*std::cos(2.5656f*(1-fraction))));
		r.y+=skip;
		r.h-=skip;
		blit(r,ui.px(cx-103),ui.px(cy-103)+skip,r.w,r.h,c,255);
	}
	if (loaded) {
		const int h=clip<100 ? 55 : clip<1000 ? 42 : 30;
		centeredNumber(cx,cy-3,h,clip,c==Mint ? Paper : c,true);
		if (slot==0) centeredNumber(cx,cy+43,20,reserve,Muted);
		icon(cx-45,cy-62,90,26,kinds[slot],me.melee);
	} else if (slot>=0) icon(cx-45,cy-34,90,68,kinds[slot],me.melee);
	else stamp(OrbitLogo,cx-38,cy-33,Muted);
	if (slot>=0) label(ui.name,261,cy-34,195,TeamHudWepLabel(kinds[slot]),Paper);
	box(254,cy-9,313,1,Muted,116);
	box(254,cy-10,45,3,c);
	for (int i=0;i<5;++i) {
		const bool active=slot==i;
		const int x=282+70*i, y=cy+45+(i-2)*(i-2)*3-(active ? 9 : 0);
		soft(Glow,x-48,y-48,96,96,active ? Ion : Ink,active ? 173 : 190);
		stamp(OrbitSocket,x-33,y-33,active ? c : Paper,active ? 255 : kinds[i] ? 135 : 57);
		if (active) {
			soft(Glow,x-32,y+4,64,37,c,138);
			box(x-8,y+25,16,3,c);
		}
		if (kinds[i]) icon(x-22,y-16,44,32,kinds[i],me.melee);
		else box(x-6,y,12,2,Muted);
		centeredNumber(x,y+39,13,i+1,active ? c : Muted);
	}
}

// The cast belongs above the action. Fold extended teams into two centered
// rows and keep the director reading with its owner, including the idle bot.
void printSquad(const TeamHudSlot* const* rows, int n) {
	const int center=ui.w/2;
	// Share the same minimap reservation between the cast, margin notes and feed.
	auto& page=ui.print;
	page={};
	int x0=214, x1=ui.w-214;
	int mx,my,size;
	if (skeeto_nav::MinimapBounds(mx,my,size)) {
		const int l=int(mx/ui.scale), r=int((mx+size)/ui.scale);
		const int top=int(my/ui.scale), bottom=int((my+size)/ui.scale);
		if (bottom<ui.h-425) {
			if (l<210 && top<235) page.leftDrop=bottom;
			if (r>ui.w-210 && top<160) page.rightDrop=bottom;
			if (top<210 && r<center) x0=(std::max)(x0,r+8);
			if (top<210 && l>center) x1=(std::min)(x1,l-8);
			if (r>ui.w-550 && top<410) page.feedY=bottom+36;
		}
	}
	constexpr int pitch=264;
	const int limit=std::clamp((x1-x0)/pitch,2,4);
	const int lines=(n+limit-1)/limit;
	const int columns=lines ? (n+lines-1)/lines : 1;
	const int margin=columns*pitch/2;
	page.castCenter=(std::max)(x0+margin,(std::min)(center,x1-margin));
	page.directorY=lines ? lines*91+28 : 39;
	page.feedY=(std::max)({page.feedY,page.rightDrop+200,page.directorY+44});
	const bool director=SignalEnabled(SigDirector);
	for (int i=0;i<n;++i) {
		const auto& s=*rows[i];
		const int row=i/columns;
		const int count=(std::min)(columns,n-row*columns);
		const int x=page.castCenter-count*pitch/2+pitch*(i%columns)+9, y=23+row*91;
		const auto c=condition(s);
		brush(x,y-4,246,78,Ink,108);
		printFace(s,x,y,65,i+1);
		const int l=x+73;
		int end=l+174;
		if (!s.dead) end-=number(end,y+12,health(s)>999 ? 16 : 22,health(s),c,true)+7;
		label(ui.caption,l,y+12,end-l,s.name,s.dead ? Muted : Paper);
		healthRail(s,i,l,y+27);
		const auto state=status(s);
		if (state) {
			const int w=(std::min)(94,int(SurfTextWFont(ui.micro.handle,state)/ui.scale)+3);
			box(x-1,y+46,w+5,20,Ink,208);
			label(ui.micro,x+1,y+56,w,state,c);
		}
		if (!s.dead) {
			const int gear[]={s.nade,s.kit,s.pills};
			const int shift=state ? 26 : 0;
			for (int k=0;k<3;++k) {
				icon(l+shift+(state ? 24 : 31)*k,y+43,state ? 21 : 26,24,gear[k]);
			}
		}
		if (director) intensity(s,l+103,y+55);
	}

	if (!ui.self) return;
	const auto& me=*ui.self;
	const auto c=condition(me);
	const int cy=ui.h-91;
	soft(Glow,center-498,cy-89,996,176,Ink,109);
	const int hp=health(me);
	const int tall=hp<100 ? 70 : hp<1000 ? 55 : hp<10000 ? 42 : 35;
	const int left=center-350;
	printFace(me,left,cy-23,54,0);
	const int w=number(center-104,cy,tall,hp,c==Mint ? Paper : c,true);
	const int room=246-w-67;
	label(ui.caption,left+62,cy-10,room,me.name,Paper);
	if (const auto state=status(me)) label(ui.micro,left+62,cy+14,room,state,c);
	else {
		box(left+63,cy+12,17,5,c);
		box(left+69,cy+6,5,17,c);
		if (me.tempHp>0 && !me.incap) stamp(Pill,left+86,cy+1,Gold);
	}
	healthRail(me,kTeamHudCardMax,left,cy+44);

	// The red disk and the wing print use separate plates: only the ink
	// changes on critical health. Keep the crosshair clear.
	const bool critical=c==Coral;
	const int pulse=critical ? 255-abs(int(ui.now%960u)-480)/4 : 200;
	stamp(Rays,center-72,cy-72,critical ? Coral : Gold,pulse);
	stamp(Sun,center-52,cy-52,critical ? Ink : RGB(187,39,28));
	stamp(Moth,center-83,cy-40,Ink);
	stamp(Moth,center-84,cy-42,critical ? Coral : Paper);
}

// The koi and the squad use one health snapshot. The upper current and
// the short strokes have separate native outlines with a common crop.
void koiHealth(const TeamHudSlot& s,int index,int x,int y) {
	const bool own=index==kTeamHudCardMax;
	const auto key=own ? KoiWake : KoiRail;
	const int width=sizes[key].w;
	const auto [solid,total,peak,fade]=healthSpan(s,index,width);
	stamp(key,x,y,Paper,s.dead ? 38 : 80);
	if (s.dead) return;
	if (fade) stamp(key,x,y,Coral,fade,total,peak);
	stamp(key,x,y,condition(s),255,0,solid);
	stamp(key,x,y,Paper,255,solid,total);
	if (own && total>0) stamp(KoiStar,x+total-9,y+1,Gold);
	if (s.revive>=0 && s.revive<=1) box(x,y+sizes[key].h,int(width*s.revive),3,Gold);
}

void koiSquad(const TeamHudSlot* const* rows,int n) {
	auto& page=ui.koi;
	page={};
	int mx,my,size;
	if (skeeto_nav::MinimapBounds(mx,my,size)) {
		const int bottom=int((my+size)/ui.scale);
		if (my<ui.px(280) && bottom<ui.h-542) {
			if (mx<ui.px(456)) page.left=bottom;
			if (mx+size>ui.px(ui.w-510)) page.right=bottom;
		}
	}
	const int y=page.left;
	if (ui.self) {
		const auto& me=*ui.self;
		const auto c=condition(me);
		const int hp=health(me);
		soft(Glow,0,y,538,214,Ink,226);
		soft(KoiWash,36,y+1,480,173,Ink,186);
		stamp(KoiSurf,137,y+102,RGB(255,255,255));
		const int pulse=c==Coral ? 160-abs(int(ui.now%960)-480)/4 : 48;
		soft(Glow,0,y,217,185,c==Coral ? Coral : Gold,pulse);
		koiHealth(me,kTeamHudCardMax,151,y+90);
		stamp(KoiFish,12,y+1,RGB(255,255,255));
		const int h=hp<1000 ? 55 : hp<10000 ? 42 : 35;
		const int start=175+number(160,y+62,h,hp,c==Mint ? Paper : c);
		const auto state=status(me);
		label(ui.name,start,y+51,440-start,me.name,Paper);
		if (state) label(ui.caption,start,y+78,440-start,state,c);
		else if (me.tempHp>0 && !me.incap) stamp(Pill,start,y+66,Gold);
		else stamp(KoiPetal,start,y+67,Gold);
		if (ui.self==&g_teamHudLocal) {
			const int sy=y+(state || start>317 ? 136 : 79);
			number(402,sy,16,int(std::clamp(LocalHorizSpeed(),0.f,9999.f)+.5f),Muted,true);
			stamp(Unit,409,sy-6,Muted);
		}
	}

	// Keep three teammates in one line. Extra survivors expand upwards,
	// leaving both lower corners available for the optional instruments.
	const int columns=n>4 ? (n+1)/2 : n;
	const int pitch=std::clamp((ui.w-388)/4,266,305);
	page.roster=n ? (n>4 ? 202 : 112) : 0;
	page.margin=n ? (ui.w-columns*pitch)/2 : ui.w/2;
	const bool director=SignalEnabled(SigDirector);
	for (int i=0;i<n;++i) {
		const auto& s=*rows[i];
		const int count=i<columns ? columns : n-columns;
		const int left=ui.w/2-count*pitch/2+(i%columns)*pitch+(pitch-260)/2;
		const int top=ui.h-page.roster+(i/columns)*90+13;
		const auto c=condition(s);
		soft(KoiWash,left-26,top-25,325,118,Ink,213);
		soft(Glow,left-19,top-13,298,103,Ink,160);
		const auto state=status(s);
		stamp(KoiMount,left-8,top-3,s.dead ? Muted : state ? c : Gold,state ? 255 : 206);
		const int face=TeamHudBindPlayerFace(s.steamAccount,s.character,s.incap);
		if (face>=0) {
			tint(s.dead ? Muted : Paper,s.dead ? 112 : 255);
			SurfDrawTextured(ui.px(left),ui.px(top+5),ui.px(left+56),ui.px(top+61),face);
		} else if (!s.dead) centeredNumber(left+28,top+33,30,i+1,Paper,true);
		if (s.dead) stamp(Dead,left+15,top+21,Paper);
		const int x=left+68;
		const int hp=health(s);
		const int used=s.dead ? 0 : 6+number(x+190,top+14,hp>999 ? 16 : 22,hp,c,true);
		label(ui.name,x,top+14,190-used,s.name,s.dead ? Muted : Paper);
		koiHealth(s,i,x,top+27);
		if (state) {
			soft(KoiWash,left-12,top+41,97,34,Ink,247);
			const int sw=(std::min)(78,int(SurfTextWFont(ui.micro.handle,state)/ui.scale)+3);
			label(ui.micro,left+28-sw/2,top+57,sw,state,s.dead ? Paper : c);
		}
		if (s.dead) continue;
		const int gear[]={s.nade,s.kit,s.pills};
		for(int j=0;j<3;++j) icon(x+j*32,top+43,25,24,gear[j]);
		if (director) intensity(s,x+113,top+55);
	}
}

void koiWeapon(const int (&kinds)[5],int slot,int clip,int reserve,int capacity) {
	const int y=ui.koi.right, right=ui.w-36;
	const bool loaded=clip>=0 && capacity>0;
	const auto c=loaded && clip*10<=capacity ? Coral : loaded && clip*4<=capacity ? Gold : Paper;
	const auto& me=*ui.self;
	if (slot>=0) {
		const int wash=loaded ? 456 : 266;
		soft(Glow,ui.w-wash-22,y,wash+22,164,Ink,222);
		soft(KoiWash,ui.w-wash,y+2,wash,161,Ink,193,true);
		const int h=clip>999 ? 35 : clip>99 ? 55 : 70;
		int edge=right;
		if (loaded) {
			if (slot==0) {
				edge-=number(right,y+78,reserve>999 ? 22 : 30,reserve,Gold,true)+11;
				stamp(Slash,edge-18,y+51,Muted);
				edge-=26;
			}
			edge-=number(edge,y+62,h,clip,c,true,true)+18;
		}
		if (loaded) icon(edge-142,y+28,140,42,kinds[slot],me.melee);
		else icon(edge-73,y+28,72,58,kinds[slot],me.melee);
		label(ui.caption,edge-182,y+(loaded ? 89 : 105),180,TeamHudWepLabel(kinds[slot]),Paper,true);
		if (loaded) {
			stamp(KoiRail,right-190,y+109,Paper,61);
			const int run=int(190.f*std::clamp(float(clip)/capacity,0.f,1.f));
			stamp(KoiRail,right-190,y+109,c==Paper ? Gold : c,255,190-run);
		}
	}
	// One hanging strip. Only the active lacquer tab breaks the left edge.
	const int pitch=(std::min)(82,(ui.h-y-292)/4);
	const int axis=right-27,top=y+146,bottom=top+pitch*5;
	soft(Glow,axis-102,top-30,165,bottom-top+74,Ink,188);
	box(axis-38,top,76,bottom-top,RGB(15,25,32),188);
	for (int side : {-1,1}) box(axis+side*35,top,1,bottom-top,Gold,137);
	box(axis-44,top-2,88,3,Gold,226);
	box(axis-40,bottom,80,2,Gold,214);
	stamp(KoiKnot,axis-21,bottom,RGB(255,255,255));
	for (int i=0;i<5;++i) {
		const bool chosen=i==slot;
		const int cx=axis-(chosen ? 23 : 6),cy=top+pitch*i+pitch/2;
		if (chosen) {
			stamp(KoiSash,axis-81,cy-34,Gold);
			stamp(KoiSash,axis-81,cy-34,RGB(206,44,23));
		}
		const auto col=chosen ? Paper : kinds[i] ? Gold : Muted;
		number(axis+31,cy-19,13,i+1,col,true);
		if (kinds[i]) icon(cx-24,cy-17,48,38,kinds[i],me.melee);
		else box(cx-7,cy,14,2,Muted,152);
		if (i<4 && !chosen && slot!=i+1) stamp(KoiPetal,axis-18,cy+pitch/2-10,Gold,154);
	}
}

// The squad panels and SIGNAL's director portraits follow the same visibility
// rule. Resolve the local survivor (including an idle bot) before filtering.
int teammates(const TeamHudSlot** rows) {
	if (SignalEnabled(SigSelfOnly)) return 0;
	int n = 0;
	for (const auto& s : g_teamHudSlots) {
		if (s.present && &s != ui.self) rows[n++] = &s;
		if (n == kTeamHudCardMax) break;
	}
	return n;
}

void squad() {
	const TeamHudSlot* rows[kTeamHudCardMax]{};
	const int n=teammates(rows);
	if (isKoi()) return koiSquad(rows,n);
	if (isOrbit()) return orbitSquad(rows,n);
	if (isPrint()) return printSquad(rows,n);
	if (!n && !ui.self) return;
	const int base = ui.h-132, step = n > 4 ? 52 : 64;
	const int top = base-n*step;
	soft(Shade,0,top-72,618,ui.h-top+72,Ink,151,false,true);
	for (int i=0; i<n; ++i) {
		const auto& s = *rows[i];
		const int cy = top+i*step+step/2, size = step-10, x = 87-size, y = cy-size/2;
		const auto c = condition(s);
		soft(Shade,0,cy-step/2+1,575,step+7,Ink,119);
		const int id = TeamHudBindPlayerFace(s.steamAccount,s.character,s.incap);
		box(x,y,size,size,Ink,168);
		if (id >= 0) {
			tint(s.dead ? Muted : RGB(255,255,255),s.dead ? 130 : 255);
			SurfDrawTextured(ui.px(x),ui.px(y),ui.px(x+size),ui.px(y+size),id);
		} else if (!s.dead) {
			label(ui.caption,x+2,cy,size-4,TeamHudCharName(s.character),Paper);
		}
		box(x-2,y,2,size,c);
		box(x,y,size/3,1,c);
		if (s.dead) stamp(Dead,x+size/2-13,cy-12,Paper);
		stamp(Badge,102,cy-20,c);
		number(113,cy-10,13,i+1,Ink);
		const auto state = status(s);
		const int hp = health(s);
		const int remaining = s.dead ? 338 : 331-number(338,cy-10,hp > 999 ? 16 : 22,hp,Paper,true);
		int nameEnd = remaining;
		if (state) {
			const int width = (std::min)(98,int(SurfTextWFont(ui.caption.handle,state)/ui.scale)+3);
			label(ui.caption,remaining-width,cy-10,width,state,c,true);
			nameEnd -= width+6;
		}
		label(ui.name,142,cy-10,nameEnd-142,s.name,s.dead ? Muted : Paper);
		healthRail(s,i,99,cy+7);
		if (!s.dead) {
			box(354,cy-14,1,29,Paper,48);
			const int gear[] = {s.nade,s.kit,s.pills};
			for (int k=0; k<3; ++k) {
				if (gear[k]) icon(368+37*k,cy-15,30,31,gear[k]);
				else box(379+37*k,cy,8,2,Muted,84);
			}
		}
	}
	if (!ui.self) return;
	const auto& me = *ui.self;
	const auto c = condition(me);
	soft(Shade,0,base-15,652,147,Ink,227,false,true);
	corner(false,true,c,129);
	box(31,base+2,471,1,Paper,72);
	stamp(Cross,31,base+34,c);
	const int hp = health(me);
	const int tall = hp < 100 ? 70 : hp < 1000 ? 55 : hp < 10000 ? 42 : 35;
	number(80,base+55,tall,hp,Paper);
	const auto state = status(me);
	label(ui.name,222,base+32,state ? 157 : 224,me.name,Paper);
	if (state) label(ui.caption,382,base+32,108,state,c,true);
	else stamp(Accent,447,base+30,c,177);
	healthRail(me,kTeamHudCardMax,210,base+54);
	if (me.tempHp > 0 && !me.incap) stamp(Pill,501,base+48,Gold);
}


// Keep the texture crop and pointer in the same physical pixels. No atlas
// changes or texture uploads during firing, reloading or the empty pulse.
void ammoArc(int clip, int capacity) {
	if (!ui.atlas || !SignalEnabled(SigAmmo) || clip < 0 || capacity <= 0) return;
	const auto& marks=ui.atlas->marks;
	const Region base=marks[ArcBase], fill=marks[ArcFill], trim=marks[ArcDetail], tip=marks[ArcTip];
	const int cx=ui.px(ui.w/2), cy=ui.px(ui.h/2);
	const float fraction=(std::min)(1.f,float(clip)/capacity);
	const int pulse=clip ? 255 : int(202+52*cosf(ui.now%900*6.283185f/900));
	const auto color=fraction<=.15f ? Coral : fraction<=.33f ? Gold : isPrint() ? Paper : Mint;
	const int ghost=clip ? 66 : pulse/2;
	auto pointer=[&](int x,int y,COLORREF c) {
		blit(tip,x-tip.w/2,y-tip.h/2,tip.w,tip.h,c,pulse);
	};
	if (isPrint()) {
		// The spread closes symmetrically towards the central diamond.
		const int y=cy+ui.px(48), gap=ui.px(4);
		Region wing=fill;
		wing.w=(std::min)(fill.w,(std::max)(ui.px(4),int(fill.w*fraction+.5f)));
		for (bool left : {false,true}) {
			const int x=left ? cx-gap-base.w : cx+gap;
			blit(base,x,y,base.w,base.h,Ink,216,left);
			blit(fill,x,y,fill.w,fill.h,clip ? Paper : Coral,ghost,left);
			blit(trim,x,y,trim.w,trim.h,Gold,175,left);
			if (clip) blit(wing,left ? cx-gap-wing.w : x,y,wing.w,wing.h,color,255,left);
		}
		pointer(cx,y+ui.px(13),fraction<=.33f ? color : Gold);
		return;
	}
	const int x=cx+ui.px(isOrbit() ? 38 : 47), y=cy-base.h/2;
	blit(base,x,y,base.w,base.h,Ink,205);
	blit(fill,x,y,fill.w,fill.h,clip ? Paper : Coral,ghost);
	blit(trim,x,y,trim.w,trim.h,isKoi() ? (clip ? Gold : Coral) : Paper,195);
	const int visible=clip ? (std::min)(fill.h,(std::max)(ui.px(3),int(fill.h*fraction+.5f))) : 0;
	const int skip=fill.h-visible;
	if (clip) blit({fill.x,fill.y+skip,fill.w,visible},x,y+skip,fill.w,visible,color,250);
	const auto suite=g_hudSuite;
	const auto size=GaugeSize(suite);
	const float v=float(skip)/fill.h;
	const int markerX=x+int(GaugePointerX(suite,v)*fill.w/size.w+.5f);
	if (isKoi()) {
		// Put the tail over the waterline so the final sliver stays visible.
		pointer(markerX,y+skip-ui.px(8),clip ? RGB(255,255,255) : Coral);
	} else if (isOrbit()) {
		const int cap=ui.px(4);
		pointer(markerX,y+std::clamp(skip,cap,fill.h-cap),color);
	} else {
		pointer(markerX,y+skip,clip ? Paper : Coral);
	}
}

void reticle() {
	if (!ui.atlas || !ui.self || !SignalEnabled(SigReticle) || !XhairSuiteActive()) return;
	const auto r=ui.atlas->marks[Reticle];
	blit(r,ui.centerX-r.w/2,ui.centerY-r.h/2,r.w,r.h,RGB(255,255,255),255);
}

void printWeapon(const int (&kinds)[5], int slot, int clip, int reserve, int capacity) {
	const int center=ui.w/2, cy=ui.h-91;
	const auto& me=*ui.self;
	// Five cards, indexed by distance from the middle. Their outlines turn
	// with the fan while the live item silhouettes stay upright.
	for (int i=0;i<5;++i) {
		const int d=i-2;
		const bool selected=i==slot;
		const int x=ui.w-187+d*61, y=ui.h-86+4*d*d-(selected ? 19 : 0);
		const auto card=Mark(Card+2*abs(d));
		const auto color=selected ? Paper : kinds[i] ? Gold : Muted;
		soft(card,x-42,y-54,84,108,selected ? RGB(172,40,30) : Ink,selected ? 224 : 108,d<0);
		soft(Mark(card+1),x-42,y-54,84,108,color,selected ? 255 : 154,d<0);
		number(x-5+3*d,y-29,13,i+1,color);
		if (kinds[i]) icon(x-26,y-16,52,42,kinds[i],me.melee);
		else box(x-6,y+4,12,2,Muted);
		if (selected) box(x-10-3*d,y+32,20,3,Paper);
	}
	if (slot<0) return;
	const int kind=kinds[slot], x=center+104;
	const bool loaded=clip>=0 && capacity>0;
	const auto color=loaded && clip*10<=capacity ? Coral : loaded && clip*5<=capacity ? Gold : Paper;
	const int used=loaded ? number(x,cy,clip>999 ? 35 : clip>99 ? 55 : 70,clip,color,false,true)+10 : 0;
	const int remaining=246-used;
	icon(x+used,cy-30,remaining,36,kind,me.melee);
	if (loaded && slot==0) {
		const int w=number(x+246,cy+23,reserve>999 ? 16 : 20,reserve,Gold,true);
		label(ui.micro,x+used,cy+23,remaining-w-7,TeamHudWepLabel(kind),Paper);
	} else label(ui.caption,x+used,cy+23,remaining,TeamHudWepLabel(kind),Paper,true);
	if (!loaded) {
		brush(x,cy+49,246,6,Gold,190);
		return;
	}
	const int cells=(std::min)(12,capacity);
	const int filled=int((static_cast<long long>(std::min(clip,capacity))*cells+capacity-1)/capacity);
	for (int i=0;i<cells;++i) {
		const int start=x+i*246/cells;
		const int w=(i+1)*246/cells-i*246/cells;
		const auto tint=i<filled ? (color==Coral ? Coral : Gold) : Paper;
		const int opacity=i<filled ? 255 : 65;
		box(start,cy+48,w-8,11,tint,opacity);
		box(start+w-7,cy+46,3,15,tint,opacity);
	}
}

void loadout() {
	const auto& me = *ui.self;
	const int active = TeamHudReadHandleIdx(me.sampledPawn,g_offActiveWeapon);
	const auto& gear = me;
	const int kinds[] = {gear.wep,gear.side,gear.nade,gear.kit,gear.pills};
	const int ids[] = {gear.priWepIdx,gear.sideWepIdx,gear.nadeIdx,gear.kitIdx,gear.pillsIdx};
	int slot = -1;
	if (active > 0) {
		for (int i=0; i<5; ++i)
			if (ids[i] == active) slot = i;
	}
	const int kind = slot >= 0 ? kinds[slot] : TW_None;
	const int x = ui.w-546, y = ui.h-103;
	if (g_hudSuite==HudSuite::Signal) {
		soft(Shade,ui.w-713,ui.h-304,713,304,Ink,222,true,true);
		corner(true,true,Gold,163);
	}
	if (!isKoi() && !isOrbit() && ui.self == &g_teamHudLocal) {
		const int speed = int(std::clamp(LocalHorizSpeed(),0.f,9999.f)+.5f);
		if (isPrint()) {
			number(ui.w/2+1,ui.h-20,16,speed,speed>=300 ? Gold : Paper,true);
			stamp(Unit,ui.w/2+6,ui.h-26,Paper);
		} else {
			number(x+335,y-117,20,speed,Paper,true);
			stamp(Unit,x+342,y-121,Paper);
			stamp(Speed,x+380,y-121,Paper,76);
			const int filled = (std::min)(speed,400);
			stamp(Speed,x+380,y-121,speed>=300 ? Gold : Mint,255,0,sizes[Speed].w*filled/400);
		}
	}

	int clip = -1, reserve = -1;
	const int capacity = kind != TW_None ? WepClipCapResolve(active, kind) : 0;
	if (capacity > 0) {
		TeamHudReadGunAmmo(me.sampledPawn,active,kind,&clip,slot == 0 ? &reserve : nullptr);
		if (slot == 0 && reserve < 0) reserve = gear.ammo;
	}
	ammoArc(clip,capacity);
	if (isKoi()) return koiWeapon(kinds,slot,clip,reserve,capacity);
	if (isOrbit()) return orbitWeapon(kinds,slot,clip,reserve,capacity);
	if (isPrint()) return printWeapon(kinds,slot,clip,reserve,capacity);
	if (clip >= 0) {
		const auto c = clip*10 <= capacity ? Coral : clip*5 <= capacity ? Gold : Paper;
		number(x+152,y-56,clip > 99 ? 55 : 70,clip,c,true);
		if (slot == 0) {
			stamp(Slash,x+162,y-76,Gold);
			number(x+189,y-52,reserve > 999 ? 30 : 38,reserve,Paper);
		}
	}
	// The large silhouette, caption and its slot all share the same identity.
	if (kind) {
		label(ui.caption,x+292,y-86,220,TeamHudWepLabel(kind),Gold,true);
		icon(x+303,y-72,205,55,kind,gear.melee);
	}
	constexpr int offsets[] = {0,142,254,341,428};
	constexpr Mark plates[] = {Plate,Secondary,Item,Item,Item};
	constexpr Mark rims[] = {Edge,SecondaryEdge,ItemEdge,ItemEdge,ItemEdge};
	for (int i=0; i<5; ++i) {
		const int tx = x+offsets[i], w = sizes[plates[i]].w;
		const bool selected = i == slot;
		stamp(plates[i],tx,y,Ink,231);
		if (selected) {
			stamp(plates[i],tx,y,Gold,54);
			soft(Glow,tx,y+12,w,63,Gold,43);
			const int phase = int(ui.now%2600u);
			if (phase < 910) soft(Glow,tx+16+(w-60)*phase/910,y+3,43,61,Gold,65);
		}
		stamp(rims[i],tx,y,selected ? Gold : Paper,selected ? 255 : 67);
		number(tx+21,y+13,13,i+1,selected ? Gold : kinds[i] ? Paper : Muted);
		if (selected) {
			box(tx+17,y,w-18,3,Gold);
			stamp(Accent,tx+4,y+57,Gold);
		}
		if (kinds[i]) icon(tx+17,y+17,w-34,39,kinds[i],gear.melee);
		else box(tx+w/2-5,y+35,10,2,Muted,80);
	}
}

void missionTitle(int tx,int cy,int available) {
	const auto& font = SurfTextWFont(ui.title.handle,level.name) <= ui.px(available) ? ui.title :
		SurfTextWFont(ui.name.handle,level.name) <= ui.px(available) ? ui.name : ui.caption;
	if (SurfTextWFont(font.handle,level.name) <= ui.px(available)) {
		label(font,tx,cy,available,level.name,Paper);
	} else {
		// Page very long workshop titles in two-line groups without cutting a surrogate pair.
		auto& lines = level.lines;
		int& n = level.lineCount;
		if (!n || level.width != ui.px(available) || level.fontEpoch != SurfUiFontEpoch()) {
			level.width = ui.px(available);
			level.fontEpoch = SurfUiFontEpoch();
			n = 0;
			for (const wchar_t* p=level.name; *p && n<_countof(lines); ++n) {
				int lo=1, hi=int(wcslen(p));
				while (lo<hi) {
					const int mid=(lo+hi+1)/2;
					wcsncpy_s(lines[n],p,mid);
					if (SurfTextWFont(font.handle,lines[n]) <= level.width) lo=mid;
					else hi=mid-1;
				}
				if (p[lo] && IS_HIGH_SURROGATE(p[lo-1])) lo += lo>1 ? -1 : 1;
				wcsncpy_s(lines[n],p,lo);
				p+=lo;
			}
		}
		const int first = int(ui.now/4000u%((n+1)/2))*2;
		label(font,tx,cy-12,available,lines[first],Paper);
		if (first+1<n) label(font,tx,cy+12,available,lines[first+1],Paper);
	}
}

void mission() {
	if (!level.sampled || ui.now-level.sampled >= 1000u) {
		level = {};
		level.sampled = ui.now;
		char stem[80]{};
		MapHudStem(g_elimLastMap,stem,80);
		MapHudChapterCounts(stem,&level.chapter,&level.total);
		wchar_t campaign[64]{};
		MapHudCopyDisplayNames(stem,campaign,64,level.name,80);
		if (!level.name[0]) KillFeedCopyUtf8(level.name,80,stem);
	}
	const DWORD sec = RoundElapsedMs()/1000;
	char time[20];
	if (sec >= 3600) sprintf_s(time,"%lu:%02lu:%02lu",sec/3600,sec/60%60,sec%60);
	else sprintf_s(time,"%02lu:%02lu",sec/60,sec%60);
	if (isKoi()) {
		const int center=ui.w/2;
		const int w=std::clamp(int(SurfTextWFont(ui.title.handle,level.name)/ui.scale)+4,151,351);
		const int tx=center-w/2+(level.chapter>0 ? 47 : 0);
		soft(Glow,center-306,0,612,157,Ink,228);
		if (level.chapter>0) {
			stamp(KoiSeal,tx-97,13,RGB(203,44,21));
			centeredNumber(tx-54,level.total>0 ? 48 : 56,level.chapter>99 ? 20 : 30,level.chapter,Paper,true);
			if (level.total>0) centeredNumber(tx-54,77,13,level.total,Gold,true);
		}
		missionTitle(tx,46,w);
		soft(KoiWash,tx-8,64,w+43,4,Gold,227);
		stamp(KoiPetal,tx,78,Gold);
		digits(tx+46,87,20,time,Paper);
	} else if (isOrbit()) {
		const int y=ui.orbit.drop;
		soft(Shade,0,y,465,SignalEnabled(SigKills) ? 334 : 188,Ink,168);
		soft(Glow,0,y,149,129,Ion,125);
		stamp(OrbitLogo,32,y+20,Mint);
		missionTitle(123,y+42,273);
		int tx=123;
		if (level.chapter>0) {
			tx+=number(tx,y+84,20,level.chapter,Mint,false,true)+7;
			if (level.total>0) {
				box(tx,y+75,2,18,Muted,140);
				tx+=number(tx+9,y+84,16,level.total,Muted,false,true)+16;
			}
		}
		stamp(Clock,tx,y+74,Muted);
		digits(tx+28,y+84,20,time,Paper);
		box(40,y+108,302,1,Mint,126);
		if (level.total>0 && level.chapter>0) {
			const int cells=(std::min)(level.total,16);
			for (int i=0;i<cells;++i) {
				const int start=302*i/cells;
				const bool reached=i*level.total<level.chapter*cells;
				box(40+start,y+107,302/cells-5,3,reached ? Mint : Muted,reached ? 255 : 76);
			}
		}
	} else if (isPrint()) {
		const int y=ui.h-101;
		soft(Shade,0,y-71,400,172,Ink,108,false,true);
		int tx=32;
		if (level.chapter>0) {
			const int w=level.chapter<100 ? 81 : 105;
			brush(tx,y-26,w,74,RGB(204,48,34));
			const int digitH=level.chapter<100 ? 42 : 30;
			const int shift=level.total>0 ? 0 : 10;
			number(tx+11,y+shift,digitH,level.chapter,Paper,false,true);
			if (level.total>0) {
				const int mid=tx+w/2;
				box(mid-26,y+33,9,1,Paper);
				box(mid+16,y+33,9,1,Paper);
				number(mid-10,y+33,13,level.total,Paper,false,true);
			}
			tx+=w+14;
		}
		missionTitle(tx,y,359-tx);
		stamp(Clock,tx,y+30,Paper);
		digits(tx+28,y+40,20,time,Gold);
		if (level.total>0 && level.chapter>0 && level.chapter<=level.total) {
			const int cells=(std::min)(level.total,16);
			for (int i=0;i<cells;++i) {
				const int progress=level.chapter*cells-i*level.total;
				box(34+i*324/cells,y+66,324/cells-4,5,progress>0 ? Coral : Paper,progress>0 ? 255 : 80);
			}
		}
	} else {
		const int bottom = 151 + (SignalEnabled(SigDirector) ? 60 : 0);
		soft(Shade,0,0,679,bottom+94,Ink,219);
		corner(false,false,Mint,125);
		stamp(Pulse,33,27,Gold);
		int tx = 108;
		if (level.chapter > 0) {
			tx += number(tx,43,35,level.chapter,Gold,false,true) + 9;
			stamp(Divider,tx,26,Paper);
			tx += 23;
			tx += number(tx,43,35,level.total > 0 ? level.total : -1,Paper,false,true) + 20;
		}
		const int titleEnd = SignalEnabled(SigKills) ? (std::min)(558,ui.w/2-239) : 558;
		const int available = titleEnd-tx;
		missionTitle(tx,43,available);
		stamp(Clock,34,78,Paper);
		const int start = 65+digits(65,88,20,time,Paper)+21;
		if (level.total > 0 && level.chapter > 0 && level.chapter <= level.total) {
			const int cells = (std::min)(level.total,16);
			for (int i=0; i<cells; ++i) {
				const int a = start + (483-start)*i/cells;
				const int b = start + (483-start)*(i+1)/cells;
				const int progress = level.chapter*cells - i*level.total;
				const bool current = progress > 0 && progress <= level.total;
				box(a,current ? 84 : 86,b-a-4,current ? 8 : 4,progress>0 ? Gold : Paper,
					current ? 255 : progress>0 ? 174 : 77);
			}
		}
	}
	if (isPrint()) soft(Shade,ui.w-248,ui.print.rightDrop,248,208,Ink,106,true);
	const auto counts = SiPresenceHudCounts();
	const auto counter = [](Mark symbol, Mark text, int x, int value, int end) {
		const auto c = value <= 0 ? Muted : symbol == Biohazard ? (value < 5 ? Paper : Gold)
			: (value == 1 ? Gold : Coral);
		const auto identity = symbol == Biohazard ? Paper : symbol == Tank ? Gold : Coral;
		if (isKoi()) {
			const int left=symbol==Biohazard ? 40 : symbol==Tank ? 148 : 256;
			const int y=ui.koi.left+(ui.self ? 170 : 57);
			if (symbol==Biohazard) soft(Glow,0,y-48,416,106,Ink,195);
			stamp(symbol,left,y-sizes[symbol].h/2,identity,value>0 ? 255 : 145);
			number(left+44,y,value>99 ? 16 : 22,value,c,false,true);
			return;
		}
		if (isOrbit()) {
			const int left=symbol==Biohazard ? 42 : symbol==Tank ? 147 : 252;
			const int y=ui.orbit.drop+143;
			stamp(symbol,left,y-sizes[symbol].h/2,identity,value>0 ? 255 : 145);
			number(left+45,y,value>99 ? 16 : 22,value,c,false,true);
			return;
		}
		if (isPrint()) {
			const int y=ui.print.rightDrop+(symbol==Biohazard ? 47 : symbol==Tank ? 91 : 135);
			stamp(symbol,ui.w-67,y-sizes[symbol].h/2,identity,value>0 ? 255 : 145);
			stamp(text,ui.w-145-sizes[text].w,y-8,value==0 ? Muted : Paper);
			number(ui.w-84,y,value>99 ? 16 : 22,value,c,true,true);
			return;
		}
		stamp(symbol,x,133-sizes[symbol].h/2,identity,value > 0 ? 255 : 145);
		stamp(text,x+sizes[symbol].w+8,125,value == 0 ? Muted : Paper);
		number(end,133,value > 99 ? 16 : 22,value,c,true,true);
	};
	counter(Biohazard,SpecialText,33,counts.special,137);
	counter(Tank,TankText,168,counts.tanks,310);
	counter(Claws,WitchText,343,counts.witches,482);
}

void killStrip() {
	const int center = ui.w/2;
	const int y = 46;
	const int drop=ui.print.leftDrop;
	if (isPrint()) soft(Shade,0,drop,251,269,Ink,108);
	else if (!isOrbit() && !isKoi()) soft(Glow,center-299,0,598,119,Ink,211);
	const wchar_t* captions[] = {
		UiText(UiId::Text_b1024cf3,L"特感"), UiText(UiId::TabBoardColCi,L"普感"),
		UiText(UiId::SignalMelee,L"刀杀"), UiText(UiId::SignalSkeet,L"空爆"),
		UiText(UiId::SignalMeleeSkeet,L"刀爆")
	};
	if (isKoi()) {
		const int top=ui.h-185;
		soft(Shade,0,top-55,196,240,Ink,106,false,true);
		soft(KoiWash,6,top-44,195,54,Ink,229);
		soft(KoiWash,9,top-40,141,44,RGB(183,38,19),241);
		stamp(KillsText,36,top-26,Paper);
		stamp(KoiPetal,124,top-29,Gold);
		box(24,top-1,1,164,Gold,159);
		for (int i=0;i<5;++i) {
			const int cy=top+13+34*i,count=ElimCountAt(i);
			const int used=number(160,cy,count>999 ? 13 : 20,count,count ? Paper : Muted,true);
			label(ui.micro,36,cy,115-used,captions[i],Muted);
		}
		return;
	}
	if (isOrbit()) {
		const int y=ui.orbit.drop+193;
		for (int i=0;i<5;++i) {
			const int x=41+68*i, count=ElimCountAt(i);
			label(ui.micro,x,y,i==4 ? 115 : 66,captions[i],Muted);
			number(x,y+26,count>9999 ? 13 : count>999 ? 16 : 22,count,count ? Paper : Muted);
		}
		return;
	}
	if (isPrint()) {
		brush(30,drop+25,42,35,Coral);
		stamp(Dead,38,drop+30,Ink);
		stamp(KillsText,84,drop+36,Paper);
		box(143,drop+41,56,1,Paper,170);
	} else {
		stamp(KillsText,center-221,y-14,Paper);
		stamp(Accent,center-221,y+9,Mint,202);
	}
	for (int i=0; i<5; ++i) {
		const int x = center-152+i*75;
		const int count = ElimCountAt(i);
		const auto color = count == 0 ? Muted : i<3 ? (isPrint() ? Paper : Mint) : Gold;
		const int tall = count>99999 ? 13 : count>9999 ? 16 : 22;
		if (isPrint()) {
			const int row=drop+84+i*33;
			label(ui.micro,33,row,104,captions[i],Paper);
			number(200,row,tall,count,color,true,true);
			continue;
		}
		number(x,y-10,tall,count,color,false,true);
		label(ui.micro,x,y+15,i==4 ? 112 : 75,captions[i],Paper);
	}
}

void directorStrip(int y) {
	int phase = 0;
	const bool known = DirectorTempoRead(&phase) && phase>=0 && phase<=3;
	const COLORREF phases[] = {Gold,Coral,Paper,Mint};
	if (isKoi()) {
		const int cy=ui.koi.left+(ui.self ? 219 : 105);
		soft(KoiWash,6,cy-25,396,50,Ink,170);
		stamp(DirectorText,39,cy-6,Muted);
		if (known) stamp(Mark(BuildUp+phase),130,cy-7,phases[phase]);
		else digits(130,cy,16,"--",Muted);
		if (ui.self) intensity(*ui.self,264,cy);
		return;
	}
	if (isOrbit()) {
		const int cy=ui.orbit.drop+(SignalEnabled(SigKills) ? 260 : 201);
		soft(Glow,0,cy-28,428,56,Ink,168);
		stamp(DirectorText,41,cy-6,Muted);
		if (known) stamp(Mark(BuildUp+phase),136,cy-7,phases[phase]);
		else digits(136,cy,16,"--",Muted);
		if (ui.self) intensity(*ui.self,267,cy);
		return;
	}
	if (isPrint()) {
		const int cx=ui.print.castCenter;
		const int line=ui.print.directorY;
		soft(Glow,cx-246,line-27,492,54,Ink,108);
		stamp(DirectorText,cx-155,line-6,Paper);
		if (known) {
			const auto phaseMark=Mark(BuildUp+phase);
			stamp(phaseMark,cx-sizes[phaseMark].w/2,line-7,phases[phase]);
		} else digits(cx-14,line,16,"--",Muted);
		if (ui.self) intensity(*ui.self,cx+77,line);
		return;
	}
	stamp(DirectorText,34,y-16,Muted);
	if (known) stamp(Mark(BuildUp+phase),34,y+5,phases[phase]);
	else digits(34,y+12,22,"--",Muted);

	// Keep portraits in the same order as the squad. Use a second row
	// on expanded servers, with enough room for the local survivor + 8.
	const TeamHudSlot* players[kTeamHudCardMax+1] = {ui.self};
	const int local = ui.self ? 1 : 0;
	const int count = local + teammates(players+local);
	const int columns = count>8 ? 5 : 4;
	const int step = columns==5 ? 66 : 82;
	const int face = columns==5 ? 24 : 32;
	for (int i=0; i<count; ++i) {
		const auto& s = *players[i];
		const int x = 163+(i%columns)*step;
		const int cy = y+(count>4 ? (i/columns)*40 : 0);
		const int value = std::clamp(s.intensity,0,100);
		const auto c = s.dead ? Muted : value>=80 ? Coral : value>=50 ? Gold : Mint;
		const int id = TeamHudBindPlayerFace(s.steamAccount,s.character,s.incap);
		if (id >= 0) {
			tint(RGB(255,255,255),s.dead ? 92 : 255);
			SurfDrawTextured(ui.px(x),ui.px(cy-face/2),ui.px(x+face),ui.px(cy+face/2),id);
		} else if (!i && ui.self) stamp(Cross,x-5,cy-20,Mint);
		else {
			stamp(Badge,x-3,cy-10,c);
			number(x+8,cy,13,i,Ink);
		}
		const int left = x+face+4;
		number(left,cy-6,16,value,value ? c : Paper);
		stamp(Rhythm,left,cy+6,Paper,65);
		if (value) stamp(Rhythm,left,cy+6,c,255,0,(std::max)(4,36*value/100));
	}
}

void instruments() {
	if (SignalEnabled(SigKills)) killStrip();
	if (SignalEnabled(SigDirector)) directorStrip(185);
	const int center = ui.w/2;
	int line = isPrint() ? ui.h-173 : ui.h-28;
	auto telemetry = [&](const wchar_t* text, COLORREF color) {
		if (isKoi()) {
			const int available=(std::min)(384,ui.koi.margin-52);
			label(ui.micro,ui.w-32-available,line,available,text,color,true);
			line-=23;
			return;
		}
		if (isPrint()) {
			label(ui.micro,34,line,384,text,color);
			line-=22;
			return;
		}
		soft(Glow,center-287,line-27,574,54,Ink,205);
		const int w = (std::min)(392,int(SurfTextWFont(ui.micro.handle,text)/ui.scale)+2);
		label(ui.micro,center-w/2,line,w,text,color);
		line -= 21;
	};
	wchar_t text[96]{};
	if (SignalEnabled(SigMemory)) {
		MemoryHudCompact(text);
		telemetry(text,Muted);
	}
	if (SignalEnabled(SigNetwork)) {
		NetGraphHudCompact(text);
		telemetry(text,Paper);
	}
	if (SignalEnabled(SigTime)) {
		SYSTEMTIME t{};
		GetLocalTime(&t);
		char clock[12];
		sprintf_s(clock,"%02d:%02d:%02d",t.wHour,t.wMinute,t.wSecond);
		if (isKoi()) digits(ui.w-32,line-6,16,clock,Gold,true);
		else if (isOrbit()) digits(ui.w-34,ui.h-20,16,clock,Muted,true);
		else if (isPrint()) digits(34,line-5,20,clock,Muted);
		else digits(ui.w-513,ui.h-220,20,clock,Muted);
	}
}

void dispatches() {
	const bool feed = SignalEnabled(SigFeed);
	const bool announce = SignalEnabled(SigAnnouncement);
	if (!feed && !announce) return;
	bool toast = false;
	// At narrow aspect ratios a long attacker/victim pair can reach the counters.
	int top=43;
	if (isKoi()) top=ui.koi.right+(ui.self || ui.w<1660 ? 172 : 56);
	else if (isOrbit()) top=ui.orbit.feed;
	else if (isPrint()) top=ui.print.feedY;
	else if (SignalEnabled(SigKills) && ui.w/2<818) top=103;
	for (int i=0; i<4; ++i) {
		KillFeedEntry row{};
		if (!KillFeedRecent(i,ui.now,row)) break;
		int red, green, blue;
		KillFeedVicRgb(row.victimKind,&red,&green,&blue);
		const COLORREF c = RGB(red,green,blue);
		if (feed) {
			if (!i && g_hudSuite==HudSuite::Signal) {
				// Leave the minimap unobstructed if it occupies the feed corner.
				int mx, my, size;
				if (skeeto_nav::MinimapBounds(mx,my,size) && mx+size > ui.px(ui.w-530)
					&& my < ui.px(top+152) && my+size < ui.px(ui.h-485))
					top = (std::max)(top,43+int((my+size)/ui.scale));
			}
			const int slide = row.age < 150u ? int(150u-row.age)/6 :
				row.age > 4800u ? int(row.age-4800u)/9 : 0;
			const int inset=isKoi() && ui.self ? 206 : isPrint() ? 57 : 32;
			const int cy=top+41*i, right=ui.w-inset+slide;
			const int victim = (std::min)(164,int(SurfTextWFont(ui.name.handle,row.victim)/ui.scale)+3);
			const int target = right-(row.headshot ? (g_hudSuite==HudSuite::Signal ? 39 : 48) : 0);
			const int slash = target-victim-(isOrbit() ? 7 : 21);
			// Reserve the reticle when a corner minimap pushes the feed down.
			const int start=isKoi() ? (std::max)(slash-285,ui.w/2+100) : slash-285;
			if (isKoi()) soft(KoiWash,start-30,cy-25,right-start+36,50,Ink,164,true);
			else if (isOrbit()) {
				soft(Glow,slash-350,cy-26,ui.w-(slash-350),52,Ink,194);
				box(right+4,cy-10,3,20,row.local ? Mint : Muted);
			} else if (isPrint()) brush(slash-287,cy-18,right-slash+283,36,Ink,105);
			else soft(Shade,slash-351,cy-21,ui.w-(slash-351),44,Ink,172,true);
			if (row.headshot) stamp(Feed,right-30,cy-15,Gold);
			label(ui.name,target-victim,cy,victim,row.victim,row.infected ? c : Mint,true);
			if (!isOrbit()) stamp(Tick,slash,cy-11,row.local ? Gold : Mint);
			if (row.weapon) icon(slash-78,cy-15,66,30,row.weapon,row.melee);
			else stamp(Chevron,slash-57,cy-14,Paper);
			const int end=slash-(g_hudSuite==HudSuite::Signal ? 88 : 100);
			label(ui.name,start,cy,end-start,row.attacker,row.local ? Paper : Mint,true);
		}

		if (!announce || toast || !row.local || !row.infected || row.age >= 1250u) continue;
		toast = true;
		const int cx = ui.w/2;
		const int aboveBottom=isKoi() ? (std::max)(ui.koi.roster+62,82) : isPrint() ? 222 : 104;
		const int y=ui.h-aboveBottom+int(row.age<150u ? (150u-row.age)/(isPrint() ? 10 : 8) : 0);
		const int portrait = KillFeedBindVictimPortrait(row.victimKind);
		const int spread = (std::min)(39,int(row.age/5u));
		const auto headline=row.headshot ? UiText(UiId::SignalHeadshot,L"爆头") : UiText(UiId::SignalKill,L"击杀");
		if (isKoi()) {
			soft(KoiWash,cx-165,y-52,350,104,Ink,221);
			stamp(KoiSeal,cx-128,y-43,RGB(200,43,22));
		} else if (isOrbit()) {
			soft(Glow,cx-204,y-44,408,88,Ink,239);
			soft(Glow,cx-157,y-42,159,84,Ion,159);
			stamp(OrbitSocket,cx-118,y-33,Mint);
		} else if (isPrint()) {
			brush(cx-122,y-29,244,58,Ink,109);
			const int titleWidth=(std::min)(146,int(SurfTextWFont(ui.name.handle,headline)/ui.scale)+4);
			brush(cx-56,y-25,titleWidth+16,30,Coral);
		} else {
			soft(Glow,cx-185,y-61,370,122,Ink,220);
			soft(Glow,cx-120,y-49,112,98,c,row.age<240u ? int(240u-row.age)/2 : 0);
		}
		if (portrait >= 0) {
			tint(RGB(255,255,255),255);
			SurfDrawTextured(ui.px(cx-109),ui.px(y-24),ui.px(cx-61),ui.px(y+24),portrait);
		} else if (row.victimKind == kKfVicWitch) {
			stamp(Witch,cx-101,y-16,c);
		} else {
			stamp(Toast,cx-111,y-24,c);
		}
		label(ui.name,cx-48,y-10,146,headline,isPrint() ? Ink : Paper);
		label(ui.caption,cx-48,y+14,146,row.victim,c);
		if (isKoi()) {
			stamp(KoiPetal,cx-162-spread,y-10,Gold);
			stamp(KoiPetal,cx+100+spread,y-10,Gold);
		} else if (isOrbit()) {
			box(cx-125-spread,y,spread,2,Mint);
			box(cx+62,y,spread,2,Mint);
		} else {
			box(cx-123-spread,y,spread,2,c);
			box(cx+102,y,spread,2,c);
		}
		if (!feed) break;
	}
}
} // namespace

bool SignalHudWanted() {
	return HudSuiteEnabled() && !HudCustomHidden() && !g_hudPostMissionQuiet
		&& !HudLayoutSubPage()
		&& (g_dbgLocalTeam.load(std::memory_order_relaxed) == 1
			|| (g_dbgLocalTeam.load(std::memory_order_relaxed) == 2
				&& (g_dbgLifeState.load(std::memory_order_relaxed) > 0 || !TeamHudLocalIsSpectating())));
}

bool SignalHudNeedsKillFeed() {
	return (SignalEnabled(SigFeed) || SignalEnabled(SigAnnouncement)) && SignalHudReplacingStock();
}

bool SignalHudReplacingStock() {
	return presented && ui.atlas && ui.atlas->suite == g_hudSuite && SignalHudWanted();
}

bool SignalHudReplacingWeapon() {
	return ui.self && SignalHudReplacingStock();
}

void SignalHudReset() {
	presented = false;
	level = {};
	ui.self = nullptr;
	trails = {};
}

bool SignalHudBegin() {
	presented = false;
	if (!SignalHudWanted() || IdleSwapHudQuietActive() || failedEpoch[int(g_hudSuite)] == SurfUiFontEpoch()) return false;
	ui.self = &g_teamHudLocal;
	const int team = g_dbgLocalTeam.load(std::memory_order_relaxed);
	// Death camera can remove the local slot from the roster entirely.
	if (team == 2 && g_dbgLifeState.load(std::memory_order_relaxed) > 0) {
		ui.self = nullptr;
	} else if (team == 1) {
		ui.self = nullptr;
		for (const auto& slot : g_teamHudSlots)
			if (slot.present && slot.idleOwnerUid > 0 && slot.idleOwnerUid == g_localUserId) {
				ui.self = &slot;
				break;
			}
		if (!ui.self) return false;
	} else if (ui.self->ent != EngLocal()) return false;
	if (ui.self) {
		const auto& me = *ui.self;
		if (!me.present || me.dead || !me.sampledPawn || me.sampledPawn != EntGet(me.ent)
			|| !me.nadeValid || g_offActiveWeapon < 0 || g_offActiveWeapon > 0x4000) return false;
	}
	if (!MenuEnsureSurf() || SurfUiFontsHeld()) return false;
	int sw,sh;
	if (!SurfGetScreenSize(&sw,&sh) || sw <= 0 || sh <= 0) return false;
	ui.scale = std::clamp((std::min)(sw/1500.f,sh/1024.f),g_hudSuite != HudSuite::Signal ? .4f : .5f,2.25f);
	ui.centerX = sw/2;
	ui.centerY = sh/2;
	ui.w = int(sw/ui.scale+.5f);
	ui.h = int(sh/ui.scale+.5f);
	if (g_hudSuite != HudSuite::Signal && (ui.w<1460 || ui.h<900)) return false;
	ui.now = SkeetoAnimationMs();
	colors = isKoi() ? koiColors : isOrbit() ? orbitColors : isPrint() ? printColors : signalColors;
	ui.atlas = signal_art::Acquire(ui.scale,g_hudSuite,SignalEnabled(SigReticle));
	if (!ui.atlas) return false;
	constexpr int flags = kFontFlagAntiAlias | kFontFlagDropShadow;
	const int italic = g_hudSuite != HudSuite::Signal ? flags : flags | 0x001; // vgui::ISurface::FONTFLAG_ITALIC
	if (!SurfAcquireOwnedHudFont(ui.name,ui.px(24),800,italic)
		|| !SurfAcquireOwnedHudFont(ui.caption,ui.px(18),700,flags)
		|| !SurfAcquireOwnedHudFont(ui.micro,ui.px(15),700,flags)
		|| !SurfAcquireOwnedHudFont(ui.title,ui.px(36),900,italic))
		return false;
	return true;
}

void SignalHudPaint() {
	squad();
	if (ui.self) loadout();
	mission();
	instruments();
	dispatches();
	reticle();
	presented = ui.atlas != nullptr;
}
