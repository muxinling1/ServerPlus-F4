#include "hud/signal/skeeto_signal_art.h"
#include "hud/ammo/skeeto_overlay_window.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include <gdiplus.h>
#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <memory>
#include <array>
#include <optional>

namespace signal_art {
// Track center and marker share design coordinates, including the round stops.
float GaugePointerX(HudSuite suite, float v) {
	if (suite==HudSuite::Koi) return 15+6*sinf(4.8f*v-.4f)-2*v;
	if (suite==HudSuite::Orbit) {
		const float dy=std::clamp((v-.5f)*96,-44.f,44.f);
		return sqrtf(66*66-dy*dy)-38;
	}
	return 3+(std::max)(0.f,13-fabsf(v*84-42))*.38f;
}

namespace {
using namespace Gdiplus;

// The Source procedural material uses point sampling. Pack raster sizes
// independently instead of resampling a single large glyph in the game.
bool Pack(Atlas& a, float scale) {
	for (auto& mark : a.marks) mark={};
	struct Shelf { int y, h, used; };
	Shelf rows[48]{};
	int count = 0, nextY = 2;
	auto pack = [&](Region& r, int w, int h) {
		for (int i=0; i<count; ++i) {
			auto& row = rows[i];
			if (h > row.h || row.used+w+2 > a.width) continue;
			r = {row.used,row.y,w,h};
			row.used += w+2;
			return true;
		}
		if (count == _countof(rows) || nextY+h+2 > a.height || w+4 > a.width) return false;
		rows[count++] = {nextY,h,w+4};
		r = {2,nextY,w,h};
		nextY += h+2;
		return true;
	};
	// The larger designs need height-ordered shelves to fit both existing texture sizes.
	Region* queue[Count + 10*_countof(heights) + 2];
	int pending=0;
	auto place = [&](Region& r,int w,int h) {
		if (a.suite == HudSuite::Signal) return pack(r,w,h);
		r = {0,0,w,h};
		queue[pending++]=&r;
		return true;
	};
	auto px = [scale](int v) { return int(v*scale+.5f); };
	for (int i=0; i<Count; ++i) {
		if (i>=KoiFish && a.suite!=HudSuite::Koi) break;
		if (i>=OrbitDial && i<KoiFish && a.suite!=HudSuite::Orbit) continue;
		if (i>=Moth && i<OrbitDial && a.suite!=HudSuite::DeadPrint) continue;
		if (a.suite != HudSuite::Signal && i>=Plate && i<=ItemEdge) continue;
		if ((a.suite==HudSuite::Orbit || a.suite==HudSuite::Koi) && i>=Bar && i<=Dots) continue;
		if (i==Reticle) {
			// Even dimensions keep the point on the exact screen axis at 1:1.
			const int d=2*(std::max)(14,px(sizes[i].w/2));
			if (!place(a.marks[i],d,d)) return false;
			continue;
		}
		const bool gauge = i>=ArcBase && i<=ArcDetail;
		const auto size = gauge ? GaugeSize(a.suite) : sizes[i];
		const bool fixed = i == Shade || i == Glow || i == KoiWash;
		if (!place(a.marks[i],fixed ? size.w : px(gauge ? size.w : Width(Mark(i),a.suite == HudSuite::DeadPrint)),fixed ? size.h : px(size.h))) return false;
	}
	for (int h : heights) {
		for (auto& d : a.numbers[h])
			if (!place(d,px((h*3+2)/4),px(h))) return false;
	}
	if (!place(a.colon,px(7),px(20)) || !place(a.dash,px(13),px(22))) return false;
	if (a.suite != HudSuite::Signal) {
		std::sort(queue,queue+pending,[](const Region* a,const Region* b) {
			return a->h!=b->h ? a->h>b->h : a->w>b->w;
		});
		for (int i=0;i<pending;++i)
			if (!pack(*queue[i],queue[i]->w,queue[i]->h)) return false;
	}
	return true;
}

void Fit(Graphics& g, Region r, int w, int h) {
	Matrix m(float(r.w)/w,0,0,float(r.h)/h,float(r.x),float(r.y));
	g.SetTransform(&m);
}

// Outline master for the counter face. All figures share a 56 x 96 body,
// a 1:6 rake and a fixed advance. Cut counters remain open at small sizes.
bool Figures(Graphics& target, BYTE* data, const Atlas& a) {
	// One reusable supersampled tile. Resolve the alpha mask only, keeping
	// white RGB even at transparent counter edges for tinting by Surface.
	constexpr int ss = 4;
	const int pitch = ss*a.numbers[70][0].w, rows = ss*a.numbers[70][0].h;
	std::unique_ptr<BYTE[]> tile(new (std::nothrow) BYTE[pitch*rows*4]);
	if (!tile) return false;
	Bitmap bitmap(pitch,rows,pitch*4,PixelFormat32bppARGB,tile.get());
	Graphics g(&bitmap);
	g.SetSmoothingMode(SmoothingModeAntiAlias);
	g.SetPixelOffsetMode(PixelOffsetModeHalf);
	SolidBrush ink(Color::White), hole(Color(0, 255, 255, 255));
	g.SetCompositingMode(CompositingModeSourceCopy);
	auto poly = [&](std::initializer_list<Point> p, bool cut = false) {
		g.FillPolygon(cut ? &hole : &ink, p.begin(), int(p.size()));
	};
	// Build the ten upright masters once per bake, then resolve at each pixel size.
	std::optional<std::array<GraphicsPath,10>> uprightDigits;
	RectF bounds[10]{};
	if (a.suite != HudSuite::Signal) {
		uprightDigits.emplace();
		const bool koi=a.suite==HudSuite::Koi;
		const int style=koi ? FontStyleBold : FontStyleRegular;
		FontFamily family(koi ? L"Georgia" : a.suite==HudSuite::Orbit ? L"Bahnschrift" : L"Impact"), arial(L"Arial");
		const bool installed = family.GetLastStatus()==Ok && family.IsStyleAvailable(style);
		for (int i=0;i<10;++i) {
			const wchar_t ch = wchar_t(L'0'+i);
			// Winding keeps self-overlapping glyph strokes (Bahnschrift "4") solid;
			// Alternate would punch a transparent hole at the cross.
			(*uprightDigits)[i].SetFillMode(FillModeWinding);
			if ((*uprightDigits)[i].AddString(&ch,1,installed ? &family : &arial,
				installed ? style : FontStyleBold,96.f,PointF(0,0),
				StringFormat::GenericTypographic()) != Ok ||
				(*uprightDigits)[i].GetBounds(&bounds[i]) != Ok ||
				bounds[i].Width<=0 || bounds[i].Height<=0) return false;
		}
	}
	for (int h : heights) for (int i = 0; i < 10; ++i) {
		const auto r = a.numbers[h][i];
		const float sx = ss*r.w/72.f, sy = ss*r.h/96.f;
		g.ResetTransform();
		g.SetClip(Rect(0,0,ss*r.w,ss*r.h));
		g.FillRectangle(&hole,0,0,ss*r.w,ss*r.h);
		Matrix m(sx,0,-sx/6,sy,16*sx,0.f);
		g.SetTransform(&m);
		if (a.suite != HudSuite::Signal) {
			const auto& b = bounds[i];
			const float body = i==1 ? 40.f : 56.f;
			const float dx = sx*body/b.Width, dy = sy*96/b.Height;
			Matrix upright(dx,0,0,dy,(32-body/2)*sx-b.X*dx,-b.Y*dy);
			g.SetTransform(&upright);
			if (g.FillPath(&ink,&(*uprightDigits)[i]) != Ok) return false;
		} else switch (i) {
		case 0: case 8:
			poly({{10,0},{46,0},{56,10},{56,86},{46,96},{10,96},{0,86},{0,10}});
			if (i == 0) {
				poly({{22,17},{37,17},{37,76},{34,79},{19,79},{19,20}}, true);
			} else {
				poly({{19,16},{37,16},{37,38},{19,38}}, true);
				poly({{19,55},{37,55},{37,80},{19,80}}, true);
				poly({{-1,39},{7,46},{-1,54}}, true);
				poly({{57,39},{49,46},{57,54}}, true);
			}
			break;
		case 1:
			poly({{4,16},{25,0},{42,0},{42,96},{21,96},{21,25},{4,35}});
			break;
		case 2:
			poly({{0,10},{10,0},{46,0},{56,10},{56,42},{19,69},{19,78},{56,78},
				{56,96},{0,96},{0,60},{37,33},{37,17},{19,17},{19,30},{0,30}});
			break;
		case 3:
			poly({{0,10},{10,0},{46,0},{56,10},{56,39},{48,47},{56,55},{56,86},{46,96},
				{10,96},{0,86},{0,67},{19,67},{19,79},{37,79},{37,56},{15,56},{15,39},
				{37,39},{37,17},{19,17},{19,28},{0,28}});
			break;
		case 4:
			poly({{24,0},{43,0},{18,56},{34,56},{34,32},{52,32},{52,56},{56,56},
				{56,73},{52,73},{52,96},{33,96},{33,73},{0,73},{0,55}});
			break;
		case 5:
			poly({{0,0},{56,0},{56,18},{19,18},{19,36},{46,36},{56,46},{56,86},{46,96},
				{10,96},{0,86},{0,66},{19,66},{19,79},{37,79},{37,53},{0,53}});
			break;
		case 9:
			g.RotateTransform(180);
			g.TranslateTransform(-56,-96);
			[[fallthrough]];
		case 6:
			poly({{0,10},{10,0},{46,0},{56,10},{56,27},{37,27},{37,17},{19,17},
				{19,37},{46,37},{56,47},{56,86},{46,96},{10,96},{0,86}});
			poly({{19,54},{37,54},{37,79},{19,79}}, true);
			break;
		case 7:
			poly({{0,0},{56,0},{56,18},{27,96},{6,96},{36,18},{0,18}});
			break;
		}
		g.Flush(FlushIntentionSync);
		if (g.GetLastStatus() != Ok) return false;
		for (int y=0; y<r.h; ++y) for (int x=0; x<r.w; ++x) {
			int sum = 0;
			for (int j=0; j<ss; ++j) {
				const BYTE* p = tile.get()+4*((ss*y+j)*pitch+ss*x)+3;
				for (int k=0; k<ss; ++k) sum += p[4*k];
			}
			auto dst = data+4*((r.y+y)*a.width+r.x+x);
			dst[0] = dst[1] = dst[2] = 255;
			dst[3] = BYTE((sum+ss*ss/2)/(ss*ss));
			if (a.suite == HudSuite::DeadPrint && h >= 30) {
				const unsigned grain = unsigned(x+31*y+137*i)*2654435761u;
				if ((grain>>24) < 10) dst[3] /= 2;
			}
		}
	}
	target.SetCompositingMode(CompositingModeSourceCopy);
	Fit(target,a.colon,34,96);
	target.FillRectangle(&ink,12,20,20,20);
	target.FillRectangle(&ink,2,60,20,20);
	target.ResetTransform();
	target.FillRectangle(&ink,a.dash.x,a.dash.y+a.dash.h*2/5,a.dash.w,a.dash.h/5);
	return true;
}

// Fixed Latin legends are part of the artwork. A game font override can still
// style campaign and player names without changing the size of these labels.
bool Legends(Graphics& g, const Atlas& a) {
	FontFamily family(L"Arial");
	SolidBrush ink(Color::White);
	const wchar_t* names[] = {L"U/S",L"SI",L"TANK",L"WITCH",
		L"ELIMS",L"DIRECTOR",L"BUILD UP",L"SUSTAIN PEAK",L"PEAK FADE",L"RELAX"};
	static_assert(_countof(names) == Relax-Unit+1);
	for (int i=0; i<_countof(names); ++i) {
		GraphicsPath path;
		if (path.AddString(names[i],-1,&family,a.suite != HudSuite::Signal ? FontStyleBold : FontStyleBoldItalic,64.f,PointF(0,0),
			StringFormat::GenericTypographic()) != Ok) return false;
		RectF bounds{};
		if (path.GetBounds(&bounds) != Ok || bounds.Width <= 0 || bounds.Height <= 0) return false;
		const auto r = a.marks[Unit+i];
		const float sx = r.w/bounds.Width, sy = r.h/bounds.Height;
		Matrix m(sx,0,0,sy,r.x-bounds.X*sx,r.y-bounds.Y*sy);
		g.SetTransform(&m);
		if (g.FillPath(&ink,&path) != Ok) return false;
	}
	g.ResetTransform();
	return true;
}

void Symbols(Graphics& g, const Atlas& a) {
	SolidBrush ink(Color::White), hole(Color(0, 255, 255, 255));
	Pen line(Color::White, 7);
	auto at = [&](Mark key, int w=96) { Fit(g,a.marks[key],w,96); };
	auto path = [&](std::initializer_list<Point> p, bool cut = false) {
		g.FillPolygon(cut ? &hole : &ink, p.begin(), int(p.size()));
	};
	at(Pulse,148);
	const int heights[] = {12,26,16,44,32,68,96,52,26,38,20,12};
	for (int i = 0; i < 12; ++i) g.FillRectangle(&ink, i*12+4, 48-heights[i]/2, 8, heights[i]);
	at(Clock);
	g.DrawEllipse(&line, 6, 8, 84, 84);
	g.DrawLine(&line, 48, 18, 48, 51);
	g.DrawLine(&line, 46, 49, 68, 62);
	at(Cross);
	path({{38,4},{66,4},{61,34},{93,34},{88,62},{56,62},{51,92},{23,92},
		{28,62},{1,62},{6,34},{33,34}});
	for (Mark key : {Toast,Dead}) {
		at(key,104);
		path({{11,32},{21,15},{42,7},{65,10},{78,21},{99,1},{83,31},{86,49},{79,67},
			{66,69},{61,88},{53,91},{53,78},{48,93},{41,93},{40,78},{36,91},{28,87},
			{26,70},{13,65},{6,51}});
		path({{14,35},{40,46},{34,58},{21,56},{15,49}}, true);
		path({{52,46},{77,34},{73,52},{61,58},{53,55}}, true);
		path({{45,55},{38,69},{51,68}}, true);
		path({{66,11},{55,29},{70,23},{52,40},{57,28}}, true);
	}
	// Headshot: a compact skull enclosed by four broken sight arcs.
	at(Feed);
	Pen sight(Color::White,6);
	for (int angle=0; angle<360; angle+=90)
		g.DrawArc(&sight,10,10,76,76,angle+13,64);
	for (int i=0; i<4; ++i) {
		g.FillRectangle(&ink,44,1,8,18);
		g.TranslateTransform(96,0);
		g.RotateTransform(90);
	}
	g.FillEllipse(&ink,25,24,46,41);
	path({{31,49},{65,49},{60,69},{36,69}});
	path({{31,40},{45,45},{43,53},{33,51}},true);
	path({{65,40},{51,45},{53,53},{63,51}},true);
	path({{48,51},{43,59},{53,59}},true);
	g.FillRectangle(&hole,42,63,4,7);
	g.FillRectangle(&hole,50,63,4,7);
	// Keep the three threat silhouettes distinct from the kill/death stamps.
	at(Biohazard,100);
	g.TranslateTransform(50,53);
	g.SetCompositingMode(CompositingModeSourceOver);
	for (int i=0; i<3; ++i) {
		g.FillEllipse(&ink,-24,-47,48,48);
		g.RotateTransform(120);
	}
	g.SetCompositingMode(CompositingModeSourceCopy);
	for (int i=0; i<3; ++i) {
		g.FillEllipse(&hole,-18,-49,36,36);
		g.FillRectangle(&hole,-2,-17,4,17);
		g.RotateTransform(120);
	}
	g.FillEllipse(&hole,-8,-8,16,16);
	Pen band(Color::White,8);
	for (int i=0; i<3; ++i) {
		g.DrawArc(&band,-26,-26,52,52,-117,54);
		g.RotateTransform(120);
	}

	// Raised fist. The diagonal thumb folds across the knuckles.
	at(Tank,108);
	g.TranslateTransform(-7,0);
	path({{18,36},{23,18},{38,15},{35,36}});
	path({{40,34},{44,10},{60,7},{57,31}});
	path({{62,30},{66,5},{83,4},{79,27}});
	path({{84,26},{88,8},{103,11},{100,25}});
	path({{17,41},{72,34},{62,48},{44,50},{52,55},{67,54},{82,32},{105,30},
		{100,55},{80,74},{77,88},{31,92},{34,77},{17,59}});
	path({{33,77},{69,68},{57,77}},true);

	// Taper each slash to a different length, leaving daylight at small sizes.
	at(Claws,101);
	g.TranslateTransform(2,0);
	for (int i=0; i<3; ++i) {
		GraphicsPath claw;
		claw.AddBezier(1,90,5,58,24,23,50,3);
		claw.AddBezier(50,3,41,20,35,34,31,49);
		claw.AddLine(31,49,28,45);
		claw.AddBezier(28,45,18,57,6,78,1,90);
		g.FillPath(&ink,&claw);
		g.TranslateTransform(22,6);
		g.ScaleTransform(1.f,.85f);
	}

	at(Witch);
	path({{4,94},{14,59},{19,25},{30,9},{49,3},{65,10},{78,28},{81,56},{94,94},
		{77,71},{72,53},{75,90},{62,66},{49,76},{34,65},{23,91},{26,54},{15,83}});
	path({{32,31},{32,54},{47,69},{59,58},{65,37},{55,49},{58,22},{47,53},{45,29},
		{36,46}}, true);
	path({{37,47},{45,52},{38,52}});
	path({{53,52},{61,47},{58,53}});
	at(Chevron);
	path({{7,37},{55,37},{55,16},{93,48},{55,80},{55,59},{7,59}});
	at(Pill,88);
	g.TranslateTransform(44, 48);
	g.RotateTransform(37);
	g.DrawArc(&line, -20, -42, 40, 40, 180, 180);
	g.DrawLine(&line, -20, -22, -20, 22);
	g.DrawLine(&line, 20, -22, 20, 22);
	g.FillRectangle(&ink, -22, 1, 44, 21);
	g.FillEllipse(&ink, -22, 4, 44, 42);
	for (Mark key : {Slash,Divider,Tick}) {
		at(key,42);
		path({{32,0},{42,0},{10,96},{0,96}});
	}
	g.ResetTransform();
}

// Distance across a single pixel approximates area coverage at each sloped
// edge. Keep a constant rake and stroke across all five inventory slots.
float coverage(float d) { return std::clamp(d+.5f,0.f,1.f); }

// A dry brush mask lives in the unused corner-dot tile of the print atlas.
float BrushCoverage(int x, int y, float u, float v) {
	const unsigned row = unsigned(y)*2246822519u;
	const unsigned grain = (row+unsigned(x)*3266489917u) ^ (row>>13);
	const float lip = .012f + .086f*((row>>24)/255.f);
	const float edge = (std::min)(u,1-u)-lip;
	const float bristle = (std::min)(v,1-v)-.045f*((grain>>24)/255.f);
	return std::clamp(48.f*(std::min)(edge,bristle)+.45f,0.f,1.f)
		* ((grain&255)<13 ? .52f : 1.f);
}

// Draw the wing engraving at the same resolution as the live type. Resolve
// the mask once at bake time; no pixel loop or file access during play.
void PrintArt(BYTE* data, const Atlas& a, float scale) {
	static constexpr unsigned wings[] = {
#include "hud/signal/dead_print_moth.inc"
	};
	static_assert(_countof(wings)==512*256/32);
	for (int key=Moth;key<OrbitDial;++key) {
		const auto r = a.marks[key];
		const float angle = key<Card ? 0.f : ((key-Card)/2)*.10472f;
		const float co=cosf(angle), si=sinf(angle);
		for (int y=0;y<r.h;++y) for (int x=0;x<r.w;++x) {
			const float dx=x+.5f-r.w*.5f, dy=y+.5f-r.h*.5f;
			const unsigned grain = (x*7919u+y*51347u)*2246822519u;
			float alpha=0;
			if (key==Moth) {
				int hits=0;
				for (int j=0;j<4;++j) {
					const int sy=(y*4+j)*256/(4*r.h);
					for (int i=0;i<4;++i) {
						const int sx=(x*4+i)*512/(4*r.w);
						hits+=(wings[16*sy+sx/32]>>(sx%32))&1u;
					}
				}
				alpha=hits/16.f;
			} else if (key==Sun || key==Rays) {
				const float radius=sqrtf(dx*dx+dy*dy)/scale;
				if (key==Sun) {
					alpha=coverage((47-radius)*scale)+coverage((1.f-fabsf(radius-50))*scale);
				} else {
					const float phase=atan2f(dy,dx)*24.f/3.14159265f;
					const float ray=roundf(phase);
					const float length=int(ray)%3 ? 61.f : 71.f;
					const float side=(length-radius)*.125f-7.f*fabsf(phase-ray);
					alpha=coverage((std::min)(side,radius-53)*scale);
				}
			} else {
				const float u=fabsf(dx*co+dy*si)/scale, v=fabsf(dy*co-dx*si)/scale;
				const float edge=(std::min)((std::min)(31-u,46-v),72-u-v);
				const float pip=fabsf(u-23)+fabsf(v-38);
				alpha=(key-Card)%2 ? coverage((1.f-fabsf(edge-2))*scale)
					+coverage((3.f-pip)*scale) : coverage(edge*scale);
			}
			if ((grain>>24)<9) alpha*=.65f;
			BYTE* pixel=data+4*((r.y+y)*a.width+r.x+x);
			pixel[0]=pixel[1]=pixel[2]=255;
			pixel[3]=BYTE((std::min)(1.f,alpha)*255+.5f);
		}
	}
}

// Static optical layers. The live gauges reveal slices of these masks without
// tessellating curves or drawing individual ticks on the game thread.
void OrbitArt(BYTE* data, const Atlas& a, float scale) {
	for (int key=OrbitDial;key<KoiFish;++key) {
		const auto r=a.marks[key];
		const auto size=sizes[key];
		for (int j=0;j<r.h;++j) {
			BYTE* p=data+4*((r.y+j)*a.width+r.x);
			for (int i=0;i<r.w;++i,p+=4) {
				const float x=((i+.5f)/r.w-.5f)*size.w, y=((j+.5f)/r.h-.5f)*size.h;
				auto edge=[&](float d) { return coverage(d*scale); };
				auto line=[&](float d,float w) { return edge(w*.5f-fabsf(d)); };
				float v=0;
				if (key==OrbitMeter) {
					const int step=int((x+18)/4);
					v=line(x+16-4*step,2.65f)*line(y,4+step*1.15f);
				} else if (key==OrbitFrame) {
					// Open frame around the portrait. Break the outer rim at its
					// midpoint to leave room for three short registration marks.
					const float t=fabsf(y);
					const float rim=(std::max)({x-34,t-30,.7071f*(x+t-56)});
					v=(std::max)({line(rim,2.2f)*edge(t-11)*edge(x+8),
						line(rim+3.2f,1.f)*edge(x-20)*edge(t-13)*.54f,
						line(x-35,6)*line(t,2.6f),
						line(x-34,4)*line(t-6,2)*.78f,
						line(t-30,1.6f)*edge(-x-18)*edge(x+29)});
				} else if (key==OrbitHeart) {
					const float u=fabsf(x), t=fabsf(y);
					const float cross=edge((std::min)(7-(std::max)(u,t),2.1f-(std::min)(u,t)));
					const float inset=fabsf(u-14)+t;
					v=(std::max)({cross,line(inset-10,1.3f)*edge(u-14)*.82f,
						line(y,1.4f)*edge(u-29)*(58-u)/29});
				} else if (key==OrbitRail) {
					const float u=x+109+.56f*y;
					const float inset=fmodf(u,21.8f);
					const float cell=edge(u)*edge(218-u)*edge(inset-1.65f);
					v=cell*line(y,8)*std::clamp(1.f-.085f*(y+1),.62f,1.f);
				} else if (key==OrbitLogo) {
					// A suspended planet with an inclined, partially occulted orbit.
					const float u=.91f*x-.415f*y, t=.415f*x+.91f*y;
					const float planet=sqrtf(x*x+y*y);
					const float orbit=sqrtf(u*u+13*t*t);
					v=(std::max)({line(planet-21,2.6f)*edge(fabsf(t-6)-3),
						edge(15-planet)*edge(fabsf(t-8)-3),
						line(orbit-38,5)*edge((std::max)(t,planet-22)),
						edge(3.6f-hypotf(x-18,y+21))});
				} else if (key==OrbitWing || key==OrbitScale) {
					const float u=x/236+.5f;
					const float d=y-9+21*u*u;
					const float width=10-5*u;
					if (key==OrbitWing) {
						const float notch=fmodf(x+118+.4f*d+24.f,23.6f);
						v=line(d,width)*edge(notch-1.7f)*edge(227-x-118-d*1.35f)
							*std::clamp(1.f-.6f*d/width,.68f,1.f);
					} else {
						const float tick=fmodf(x+118,5.9f);
						v=(std::max)({line(d-width*.5f-4,1.35f)*.88f,
							line(d+width*.5f+4,1.2f)*.45f,
							line(tick-1,1.25f)*line(d+width*.5f+7,4)*.72f});
					}
				} else {
					const float radius=sqrtf(x*x+y*y);
					const float deg=atan2f(fabsf(x),-y)*57.29578f;
					if (key==OrbitSocket) {
						v=(std::max)(line(radius-28,1.5f)*.58f,
							line(radius-31,3)*edge(28-fabsf(deg-90)));
					} else if (key==OrbitCharge) {
						v=line(radius-85,8)*std::clamp(1.f-.09f*(radius-84),.64f,1.f)*edge(147-deg)*edge(4.25f-fabsf(fmodf(deg+5,10)-5));
					} else {
						const float step=fabsf(fmodf(deg+1.5f,3)-1.5f);
						const float len=fmodf(deg+1.5f,15)<3 ? 8.f : 3.5f;
						v=(std::max)({line(radius-75,1.3f)*.55f,line(radius-92,1.3f)*.62f,
							edge(.48f-step)*line(radius-94-len/2,len)*edge(151-deg),
							line(radius-85,2.5f)*edge(deg-156),
							line(radius-69,2)*edge(17-fabsf(deg-90))});
					}
				}
				// GDI+ can clear transparent pixels to black. Surface multiplies
				// RGB by the draw color, so each tintable mask needs white texels.
				p[0]=p[1]=p[2]=255;
				p[3]=BYTE(255*v+.5f);
			}
		}
	}
}

// Original curved koi. All paths are in the same 160 x 156 design space.
// Paint back to front once on atlas creation, including fin rays and scale details.
void PaintKoi(Graphics& g, const Atlas& a) {
	const auto r=a.marks[KoiFish];
	Fit(g,r,160,156);
	g.SetClip(Rect(0,0,160,156));
	g.SetCompositingMode(CompositingModeSourceOver);
	const Color black(255,29,23,24), gold(255,255,205,110), red(255,226,45,22),
		orange(255,255,102,28), silk(255,255,245,215), grey(255,187,181,161);
	using Curve=std::initializer_list<Point>;
	auto wash=[&](Color color, Curve points) {
		GraphicsPath path;
		path.AddBeziers(points.begin(),int(points.size()));
		SolidBrush brush(color);
		g.FillPath(&brush,&path);
	};
	auto stroke=[&](Color color,float width,Curve points) {
		Pen pen(color,width);
		g.DrawBeziers(&pen,points.begin(),int(points.size()));
	};
	auto spot=[&](Color color,int x,int y,int d) {
		SolidBrush brush(color);
		g.FillEllipse(&brush,x-d/2,y-d/2,d,d);
	};
	// Breaking wave, spray and two ribbons of tail.
	stroke(gold,1.6f,{{18,113},{-5,58},{32,15},{71,22}});
	stroke(silk,3,{{14,90},{12,45},{54,20},{79,28}});
	stroke(gold,1,{{16,99},{19,134},{57,148},{88,144}});
	for (auto p : {Point(9,106),Point(19,120),Point(22,39),Point(52,13),Point(112,55),Point(139,84)}) {
		spot(gold,p.X,p.Y,5);
		spot(silk,p.X+5,p.Y-6,2);
	}
	wash(silk,{{71,40},{91,23},{83,3},{143,8},{119,12},{123,29},{102,32},
		{126,33},{125,43},{151,32},{134,65},{103,36},{77,50}});
	wash(orange,{{82,40},{104,19},{94,13},{129,10},{106,17},{126,24},{82,40}});
	wash(red,{{81,41},{113,30},{125,51},{145,37},{127,56},{101,35},{81,46}});
	for (int i=0;i<4;++i) {
		stroke(black,.9f,{{81,42},{102,27},{96+i*6,19+i*3},{126+i*2,10}});
		stroke(gold,1,{{84,43},{108,29+i*3},{121,54+i*2},{141,39}});
	}
	// Pectoral fins.
	wash(silk,{{67,98},{65,70},{94,73},{101,53},{117,78},{84,93},{93,100}});
	wash(silk,{{93,120},{95,142},{62,155},{32,149},{50,126},{64,124},{65,110}});
	for (int i=0;i<6;++i) {
		stroke(i%2 ? grey : orange,1.4f,{{80,102},{76+i*3,80},{92+i*3,80},{100,60}});
		stroke(i%2 ? grey : orange,1.4f,{{82,126},{74,126+i*4},{55,126+i*4},{40,147}});
	}
	// The dark outer contour is visible on snow as well as against a dark map.
	Curve body={{142,103},{140,121},{104,139},{75,130},{15,113},{5,47},{70,39},
		{82,38},{88,32},{94,33},{87,45},{64,47},{62,65},
		{60,86},{91,91},{108,91},{125,90},{141,95},{142,103}};
	stroke(black,4,body);
	wash(silk,body);
	wash(grey,{{138,111},{93,146},{27,107},{35,70},{17,111},{101,161},{138,111}});
	wash(orange,{{81,41},{56,48},{47,53},{45,68},{36,74},{46,84},{39,88},
		{28,74},{28,48},{81,41}});
	wash(red,{{55,61},{44,80},{72,83},{64,95},{86,86},{105,98},{89,109},
		{102,130},{72,126},{65,117},{39,105},{41,74},{55,61}});
	wash(black,{{29,85},{52,82},{40,103},{65,100},{73,112},{59,108},{70,122},
		{44,114},{34,99},{29,85}});
	wash(black,{{40,61},{42,48},{53,49},{68,43},{56,55},{60,66},{52,73},
		{45,69},{49,59},{40,61}});
	for(int col=0;col<6;++col) for(int row=0;row<3;++row) {
		const int x=47+7*col+row%2*3,y=82+col*4+row*6;
		stroke(Color(193,255,213,136),1.f,{{x+1,y-3},{x-7,y-3},{x-7,y+4},{x-2,y+4}});
	}
	stroke(black,1.4f,{{101,94},{92,105},{96,119},{108,126}});
	wash(red,{{107,95},{119,87},{122,102},{134,105},{125,110},{128,117},{114,116},
		{101,115},{101,103},{107,95}});
	spot(black,79,94,6);
	spot(black,88,100,4);
	spot(black,123,98,6);
	spot(gold,125,117,11);
	spot(black,125,117,8);
	spot(silk,126,116,3);
	stroke(black,1.5f,{{142,105},{138,104},{137,109},{135,110}});
	stroke(gold,1.4f,{{137,107},{158,114},{128,134},{155,128}});
	stroke(silk,1.2f,{{138,100},{149,97},{145,86},{154,84}});
	g.ResetClip();
	// A short shore break under the gauge. The darker engraved currents
	// are a separate plate, so their colour never obscures the live fill.
	Fit(g,a.marks[KoiSurf],312,54);
	g.SetClip(Rect(0,0,312,54));
	const Color sea(255,17,75,86),jade(255,44,151,156),foam(255,166,233,211);
	wash(sea,{{0,21},{69,10},{119,50},{210,24},{255,12},{280,33},{311,16},
		{282,52},{228,31},{174,46},{113,67},{36,27},{0,21}});
	wash(jade,{{9,22},{97,20},{144,57},{247,16},{277,3},{280,25},{309,17},
		{298,38},{259,26},{221,35},{130,56},{96,48},{9,22}});
	stroke(gold,2,{{0,21},{76,10},{163,60},{256,18}});
	stroke(foam,2,{{12,26},{82,28},{131,57},{224,28}});
	stroke(silk,1,{{83,40},{154,65},{254,15},{298,31}});
	stroke(gold,1.4f,{{140,52},{196,51},{207,33},{289,36}});
	// Curl and spray on the trailing end.
	wash(sea,{{157,41},{208,43},{235,25},{248,12},{270,-8},{293,5},{287,19},
		{274,10},{268,22},{282,23},{289,24},{303,22},{312,14},{294,43},{263,26},{237,33},
		{220,32},{183,45},{157,41}});
	wash(jade,{{208,36},{244,26},{244,8},{266,6},{256,13},{251,21},{263,26},
		{247,21},{230,37},{208,36}});
	stroke(foam,2,{{195,39},{250,31},{239,7},{272,6}});
	stroke(foam,1.2f,{{223,35},{251,32},{246,14},{261,10}});
	stroke(gold,1.4f,{{255,24},{246,10},{280,3},{268,14},{261,19},{277,37},{304,21}});
	wash(silk,{{211,32},{238,28},{244,1},{269,3},{283,1},{294,14},{285,21},
		{288,14},{282,12},{279,12},{283,14},{280,18},{278,17},
		{273,9},{271,18},{268,14},{263,5},{257,11},{256,14},
		{258,6},{250,13},{249,17},{242,17},{234,33},{211,32}});
	stroke(silk,2,{{267,17},{267,31},{301,28},{309,14}});
	for(auto p:{Point(242,11),Point(295,9),Point(237,17),Point(284,4),Point(300,17),
		Point(261,19),Point(270,8),Point(212,28),Point(121,48),Point(79,39)}) {
		spot(silk,p.X,p.Y,4);
		spot(gold,p.X+5,p.Y-4,2);
	}
	g.ResetClip();
	Fit(g,a.marks[KoiKnot],42,72);
	g.SetClip(Rect(0,0,42,72));
	stroke(gold,2,{{21,0},{18,24},{6,15},{7,11},{10,2},{33,36},{21,34},
		{9,36},{32,2},{35,11},{36,15},{24,24},{21,0}});
	wash(red,{{20,28},{25,34},{29,52},{24,70},{19,66},{21,65},{12,63},{16,54},{12,37},{20,28}});
	stroke(orange,2,{{21,32},{13,46},{22,57},{16,64}});
	stroke(gold,1,{{23,35},{27,48},{21,54},{25,66}});
	spot(gold,21,18,10);
	spot(red,21,18,6);
	stroke(gold,3,{{15,34},{18,36},{23,36},{26,34}});
	g.ResetClip();
	Fit(g,a.marks[KoiPetal],36,20);
	wash(Color::White,{{18,16},{13,13},{13,6},{18,0},{23,6},{23,13},{18,16}});
	wash(Color::White,{{14,16},{7,15},{5,9},{5,3},{10,4},{14,9},{14,16}});
	wash(Color::White,{{22,16},{29,15},{31,9},{31,3},{26,4},{22,9},{22,16}});
	wash(Color::White,{{0,12},{8,13},{10,18},{16,18},{10,21},{4,19},{0,12}});
	wash(Color::White,{{36,12},{28,13},{26,18},{20,18},{26,21},{32,19},{36,12}});
	g.ResetTransform();
}

// A dry brush edge follows the length of each stroke. The rail, seal and
// wake use the same grain so a cropped fill stays registered with its track.
void KoiArt(BYTE* data,const Atlas& a,float scale) {
	for (int key=KoiFish;key<Count;++key) {
		const auto r=a.marks[key];
		const auto size=sizes[key];
		for (int j=0;j<r.h;++j) {
			BYTE* p=data+4*((r.y+j)*a.width+r.x);
			for (int i=0;i<r.w;++i,p+=4) {
				if (key<=KoiKnot) {
					std::swap(p[0],p[2]); // GDI+ BGRA to Surface RGBA
					continue;
				}
				const float u=(i+.5f)/r.w,v=(j+.5f)/r.h;
				const float x=u*size.w,y=(v-.5f)*size.h;
				const unsigned seed=i*3266489917u+j*2246822519u;
				const float grain=float((seed^(seed>>13))&255)/255.f;
				auto edge=[&](float d) { return coverage(d*scale); };
				float alpha=0;
				if (key==KoiSeal) {
					const float dx=fabsf(x-43+y*.045f),dy=fabsf(y-(x-43)*.045f);
					const float d=(std::max)({dx+5,dy,(dx+dy-25)*.7f})+grain;
					alpha=(std::max)(edge(35-d),edge(1.8f-fabsf(d-39)));
					if (grain<.10f) alpha*=d>33 ? .12f : .71f;
				} else if (key==KoiMount) {
					const float dx=fabsf(x-36),dy=fabsf(y);
					const float d=(std::max)(dx,dy),t=(std::min)(dx,dy);
					alpha=edge(1-fabsf(d-30))*(t<12 ? .42f : 1.f);
					if (t>=18) alpha=(std::max)(alpha,edge(1-fabsf(d-34)));
					if (t>26) alpha=(std::max)(alpha,edge(1-fabsf(dx+dy-62)));
				} else if (key==KoiSash) {
					const float d=(std::min)({x-fabsf(y)*.55f,120-x,33-fabsf(y)});
					alpha=edge(d)*(.92f+.08f*grain);
					if (d>3 && d<5) alpha*=.23f;
				} else if (key==KoiStar) {
					alpha=edge(7-fabsf(x-9)-fabsf(y)*.5f);
				} else if (key==KoiPetal) {
					p[0]=p[1]=p[2]=255;
					continue;
				} else {
					const bool wash=key==KoiWash;
					const float curve=key==KoiWake ? 3*sinf(u*5.4f-.7f) : wash ? 6*sinf(4*u) : 1.5f-3*u;
					const float half=(wash ? 29.f : key==KoiWake ? 10.4f : 5.8f)*(wash ? 1.1f-.5f*u : 1.06f-.24f*u);
					const float across=y-curve;
					const int row=int(across*scale+128);
					const unsigned hash=unsigned(row)*2246822519u;
					const float fiber=(((hash^(hash>>11))*3266489917u)>>24)/255.f;
					const float tips=(std::min)(u*2,1-u);
					const float ragged=wash ? .18f : .025f;
					const float body=edge(half-fabsf(across)+grain-.55f)*edge((tips-fiber*ragged)*size.w);
					alpha=body*(.89f+.11f*grain);
					if (key==KoiWake) {
						const float ripple=fabsf(across-half-3);
						alpha=(std::max)(alpha,edge(1.1f-ripple)*(.95f-u*.7f));
						if (across>1) alpha*=.72f+.27f*grain;
						if (across>half-3 && across<half-1) alpha*=.33f;
					}
					if (wash) alpha*=.62f+.38f*fiber;
				}
				p[0]=p[1]=p[2]=255;
				p[3]=BYTE(255*alpha+.5f);
			}
		}
	}
}

// Three aligned masks per gauge. Only the live mask is cropped at draw time.
// DEAD PRINT stores one wing, mirrored about the center by the renderer.
void AmmoArt(BYTE* data, const Atlas& a) {
	const auto base=a.marks[ArcBase], fill=a.marks[ArcFill], detail=a.marks[ArcDetail];
	const Size size=GaugeSize(a.suite);
	const float scale=float(base.h)/size.h;
	auto ink=[scale](float d){ return coverage(d*scale); };
	auto mask=[&](Region r,int x,int y,float alpha) {
		BYTE* p=data+4*((r.y+y)*a.width+r.x+x);
		p[0]=p[1]=p[2]=255;
		p[3]=BYTE(255*std::clamp(alpha,0.f,1.f)+.5f);
	};
	for (int j=0;j<base.h;++j) {
		const float v=(j+.5f)/base.h, y=v*size.h;
		const float cursor=GaugePointerX(a.suite,v);
		for (int i=0;i<base.w;++i) {
			const float u=(i+.5f)/base.w, x=u*size.w;
			float bed=0,live=0,trim=0;
			if (a.suite==HudSuite::DeadPrint) {
				// Engraved forewing and scalloped hindwing, with a torn outer edge.
				const float top=9-7*u-3*sinf(3.14f*u);
				const float span=1-u;
				const float rib=y-top;
				const float bite=fabsf(fmodf(x+.9f*y,12.f)-6);
				const float feather=(std::min)(rib,span*10+2-.65f*bite-rib);
				const float lower=(std::min)(18+2*u-y, y-13+5*u);
				const float tail=(std::min)(lower,29-x-.8f*(y-13)-3*fabsf(sinf(x*.38f)));
				const float wing=(std::max)(feather,tail);
				const float grain=BrushCoverage(i,j,.5f,.5f);
				bed=ink(wing+1.4f);
				live=ink(wing-.6f)*grain*(1-ink(.65f-bite)*ink(rib-1.8f));
				trim=(ink(.55f-fabsf(rib-.6f))+ink(.8f-fabsf(rib-4))*ink(17-x))*grain;
			} else if (a.suite==HudSuite::Orbit) {
				const float dx=x+38, dy=y-48;
				const float r=sqrtf(dx*dx+dy*dy);
				const float angle=atan2f(dy,dx);
				// Finish both ends with circular caps, not a clipped annulus.
				const float delta=fabsf(dy)>44 ? hypotf(dx-sqrtf(66*66-44*44),fabsf(dy)-44) : fabsf(r-66);
				const float ticks=fabsf(angle*12.f-roundf(angle*12.f))*6;
				const float tick=ink(.72f-ticks)*ink(2-fabsf(r-73));
				const float axis=ink(1-fabsf(dy))*ink(4-fabsf(r-74));
				const float end=ink((.665f-fabsf(angle))*r);
				bed=ink(4-delta)+.55f*ink(10-fabsf(r-69))*end;
				live=ink(2.1f-delta)+.45f*expf(-.085f*delta*delta);
				trim=end*((std::max)(axis,tick)+.65f*ink(.6f-fabsf(r-59)));
			} else if (a.suite==HudSuite::Koi) {
				// Ink wash, a broken gilded line and rising bubbles.
				const float d=x-cursor;
				const float belly=sinf(v*3.141593f);
				const float width=.25f+4.05f*belly;
				const float sweep=d+5+1.3f*sinf(9*v);
				const float droplet=hypotf(x-27,y-40);
				bed=ink(width+1.2f-fabsf(d))+.54f*ink(2.1f-fabsf(sweep))*ink(29-fabsf(y-52));
				live=ink(width-fabsf(d))*(.72f+.28f*BrushCoverage(i,j,.5f,.5f));
				trim=ink(1.f-fabsf(sweep))*ink(27-fabsf(y-52))
					+ink(.8f-fabsf(droplet-2.6f))+ink(1.35f-hypotf(x-25,y-31))
					+ink(.6f-fabsf(d-width-2))*ink(19-fabsf(y-60));
			} else {
				// Ten slanted cells on a dogleg spine. The long datum marks half.
				const float d=x-cursor-9;
				const float phase=fmodf(y+.32f*d+8.4f,8.4f);
				const float cell=(std::min)(phase,8.4f-phase);
				const float rail=fabsf(d-7);
				const float half=ink(1.2f-fabsf(y-42))*ink(3.5f-fabsf(x-26));
				bed=ink(6-fabsf(d))+.8f*ink(1.8f-rail)+half;
				live=ink(4.3f-fabsf(d))*ink(cell-.95f);
				trim=ink(.72f-rail)*ink(cell-.32f)+half;
			}
			mask(base,i,j,bed);
			mask(fill,i,j,live);
			mask(detail,i,j,trim);
		}
	}
}

// Resolve small multicolor silhouettes in straight RGBA, including the dark keyline.
template<class Sample>
void ColorMark(BYTE* data, const Atlas& a, Mark key, Sample sample) {
	const Region r=a.marks[key];
	const Size size=sizes[key];
	for (int j=0;j<r.h;++j) for (int i=0;i<r.w;++i) {
		int red=0,green=0,blue=0,count=0;
		for (int sy=0;sy<4;++sy) for (int sx=0;sx<4;++sx) {
			const float x=((i+.125f+.25f*sx)/r.w-.5f)*size.w;
			const float y=((j+.125f+.25f*sy)/r.h-.5f)*size.h;
			const unsigned c=sample(x,y);
			if (c) { red+=c>>16; green+=(c>>8)&255; blue+=c&255; ++count; }
		}
		BYTE* p=data+4*((r.y+j)*a.width+r.x+i);
		if (count) {
			p[0]=BYTE(red/count); p[1]=BYTE(green/count); p[2]=BYTE(blue/count);
		}
		p[3]=BYTE((255*count+8)/16);
	}
}

unsigned GaugePointer(HudSuite suite, float x, float y) {
	constexpr unsigned dark=0x101821, white=0xffffff;
	unsigned c=0;
	if (suite==HudSuite::Koi) {
		const float d=x-1.8f*sinf(.34f*y);
		const float body=d*d/(y< -5 ? 20 : 18)+(y+5)*(y+5)/(y< -5 ? 31 : 99);
		const float fluke=fabsf(fabsf(d)-.55f*(y-4))+.16f*y;
		const float fin=fabsf(fabsf(x)-4.9f+.42f*y)+.38f*fabsf(y+1.5f);
		if (body<1.5f || (y>2 && fluke<2.95f) || fin<2.52f) c=dark;
		if (y>2 && fluke<2.06f) c=y>8 ? 0xfff1c2 : 0xff7030;
		if (fin<1.7f) c=0xffbf53;
		if (body<=1) {
			c=0xfff5d8;
			if (hypotf(d+.6f,y+7)<2.8f || hypotf(d-2,y+1.8f)<2.9f || y>2) c=0xf33c1a;
			if (fabsf(d)>2.7f && fabsf(y+7)<.77f) c=dark;
		}
	} else {
		const float d=suite==HudSuite::Orbit ? hypotf(x,y)-4.3f
			: suite==HudSuite::DeadPrint ? fabsf(x)+.65f*fabsf(y)-6
			: (std::max)(-3-x,x+1.4f*fabsf(y)-3);
		if (d<1.65f) c=dark;
		if (d<=0) c=white;
		if (suite==HudSuite::Orbit && d < -1.35f) c=d<-3 ? white : dark;
		if (suite==HudSuite::DeadPrint && d < -1.65f) c=d<-4.35f ? white : dark;
	}
	return c;
}

// Leave a clear aperture around the fixed aim point. Outer shapes identify
// the suite without motion or a change of zero as the weapon fires.
unsigned Sight(HudSuite suite,float x,float y) {
	constexpr unsigned ink=0x0b141b, bone=0xfff6da, gold=0xffba36;
	const float u=fabsf(x), v=fabsf(y);
	if (suite==HudSuite::Signal) {
		// Open top, cut-away jaws and a two-stage front post.
		const float dot=(std::max)(u,v);
		const float jaw=(std::max)({v-1.12f,5.6f-u-.55f*y,u+.55f*y-13.f});
		const float stop=(std::max)(fabsf(u-15.7f)-.7f,v-2.7f);
		const float post=(std::max)(u-1.1f,fabsf(y-9.2f)-3.4f);
		if (dot<1.32f) return bone;
		if (jaw<0 || post<0) return 0x61ffcd;
		if (stop<0 || (u<1.1f && fabsf(y-15)<.9f)) return gold;
		return dot<2.2f || (std::min)({jaw,stop,post})<1 || (u<2 && fabsf(y-15)<1.8f) ? ink : 0;
	}
	if (suite==HudSuite::DeadPrint) {
		// Engraved spearheads around a small amber lozenge.
		const float d=u+v;
		const float along=(std::max)(u,v), across=(std::min)(u,v);
		const float lance=across+.52f*fabsf(along-10.4f);
		const float notch=across+fabsf(along-15.9f)*.65f;
		if (d<1.85f || notch<1.2f) return gold;
		if (lance<2.75f) return along>10 && across<.64f ? ink : bone;
		return d<3.1f || lance<3.9f || notch<2.35f ? 0x27161a : 0;
	}
	const float r=hypotf(x,y);
	if (suite==HudSuite::Orbit) {
		// Split orbital track, radial range indices and paired satellites.
		const float node=hypotf(u-10.1f,v-5.4f);
		const float ring=(std::max)(fabsf(r-11.5f)-.85f,3.6f-(std::min)(u,v));
		const float axis=(std::max)((std::min)(u,v)-.8f,fabsf((std::max)(u,v)-9.9f)-3.2f);
		if (r<1.42f || axis<0) return 0xf0ffff;
		if (x*y<0 && node<2.75f) return node<1.52f ? gold : ink;
		if (ring<0) return 0x3eebff;
		return r<2.5f || (std::min)(ring,axis)<1 ? ink : 0;
	}
	// Pinwheel of curved petals, with a vermilion seal and gilt edges.
	if (r<1.45f) return 0xfff9cf;
	if (r<2.52f) return ink;
	if (u<v) { const float t=x; x=y; y=-t; }
	if (x<0) { x=-x; y=-y; }
	const float t=(x-5.6f)/10;
	const float bend=y-2.5f+7*t*t;
	const float leaf=fabsf(bend)+.52f*fabsf(x-10.4f);
	if (leaf<2.65f) return bend<-.9f ? 0xffbe4a : u<v ? 0xff5933 : 0xfff5ce;
	return leaf<3.9f ? ink : 0;
}

void Finishes(BYTE* data, const Atlas& a, float scale) {
	for (Mark key : {Shade,Glow,Plate,Edge,Secondary,SecondaryEdge,Item,ItemEdge,
		Speed,Accent,Badge,Bar,Stripes,Rail,Life,Buffer,Track,Dots,Rhythm}) {
		if (!a.marks[key].w) continue;
		const auto r = a.marks[key];
		const float skew = key >= Speed || key == Badge ? .34f : .245f;
		const float stroke = (std::max)(1.f,1.25f*scale);
		const float period = (key == Speed ? 7.f : 6.f)*scale;
		for (int y=0; y<r.h; ++y) {
			const float py = y+.5f, v = py/r.h;
			BYTE* p = data + 4*((r.y+y)*a.width+r.x);
			for (int x=0; x<r.w; ++x, p+=4) {
				const float px = x+.5f, u = px/r.w;
				const float along = px+skew*py;
				const float d = (std::min)(along-skew*r.h,r.w-along);
				const float side = coverage(d);
				const float edge = (std::min)(d,(std::min)(py,r.h-py));
				float alpha = side, luma = 255;
				switch (key) {
				case Dots: {
					const float dx = fmodf(px,period)-period*.5f;
					const float dy = fmodf(py,period)-period*.5f;
					alpha = coverage(scale*1.32f-sqrtf(dx*dx+dy*dy))*(1-u)*(1-v);
					break;
				}
				case Shade: {
					const float m = (std::max)(0.f,(u-.58f)/.42f);
					const float n = (std::max)(0.f,(v-.56f)/.44f);
					alpha = (1-m*m*(3-2*m))*(1-n*n*(3-2*n));
					break;
				}
				case Glow:
					alpha = 16*u*(1-u)*v*(1-v);
					alpha *= alpha;
					break;
				case Edge: case SecondaryEdge: case ItemEdge:
					alpha = side-coverage(edge-stroke);
					break;
				case Plate: case Secondary: case Item:
					alpha *= .72f+.28f*v;
					break;
				case Rail: case Track:
					alpha = .34f*side - .22f*coverage(edge-.85f*stroke);
					break;
				case Bar: case Life:
					luma = 195+46*u+14*(1-v);
					break;
				case Speed: case Stripes: case Buffer: case Accent: case Rhythm: {
					const float offset = fmodf(along,period);
					const float half = period*(key == Speed ? .18f : .26f);
					alpha *= coverage(half-fabsf(offset-period*.5f));
					break;
				}
				default: break;
				}
				if (a.suite == HudSuite::DeadPrint) {
					if (key == Dots) alpha = BrushCoverage(x,y,u,v);
					if (key == Bar || key == Life || key == Track || key == Rail ||
						key == Stripes || key == Buffer) {
						// Keep all fills registered, even for a single point of health.
						const float bristle = .035f + .12f*((unsigned(x)*2654435761u)>>24)/255.f;
						const float nick = (key>=Life && fabsf(fmodf(u*4+.5f,1.f)-.5f)<.014f) ? .34f : 1.f;
						const float ink = BrushCoverage(x,y,.5f,v)*nick*
							coverage(((std::min)(v,1-v)-bristle)*r.h);
						if (key == Stripes || key == Buffer) alpha *= ink;
						else alpha = ink * (key == Track || key == Rail ? .28f : 1.f);
						luma = 255;
					}
				}
				p[0] = p[1] = p[2] = BYTE(luma);
				p[3] = BYTE(255*alpha+.5f);
			}
		}
	}
}

bool Bake(BYTE* data, const Atlas& a) {
	XhairGdiplusInit();
	XhairGdiBorrow borrow;
	if (!borrow.live) return false;
	Bitmap bitmap(a.width,a.height,4*a.width,PixelFormat32bppARGB,data);
	if (bitmap.GetLastStatus() != Ok) return false;
	Graphics g(&bitmap);
	if (g.GetLastStatus() != Ok || g.Clear(Color(0,255,255,255)) != Ok) return false;
	g.SetSmoothingMode(SmoothingModeAntiAlias);
	g.SetPixelOffsetMode(PixelOffsetModeHalf);
	g.Flush(FlushIntentionSync);
	if (!Figures(g,data,a)) return false;
	Symbols(g,a);
	if (a.suite==HudSuite::Koi) PaintKoi(g,a);
	if (!Legends(g,a)) return false;
	g.Flush(FlushIntentionSync);
	return g.GetLastStatus() == Ok;
}

bool Upload(const Atlas& a, BYTE* data) {
	__try {
		SurfSetTextureRGBA(a.id,data,a.width,a.height,1);
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		return false;
	}
	int w, h;
	return SurfTryTextureSize(a.id,&w,&h) && w == a.width && h == a.height;
}
} // namespace

const Atlas* Acquire(float requested, HudSuite suite, bool reticle) {
	static Atlas a{};
	static int ids[] = {-1,-1};
	static float lastScale = 0;
	static int epoch = -1;
	static void* surface = nullptr;
	static bool ready = false, hasReticle = false;
	const float scale = std::clamp(requested,suite != HudSuite::Signal ? .4f : .5f,2.25f);
	const int current = SurfUiFontEpoch();
	if (surface == g_surf && epoch == current && scale == lastScale && a.suite == suite && (!reticle || hasReticle)) return ready ? &a : nullptr;
	if (surface != g_surf) ids[0] = ids[1] = -1;
	surface = g_surf;
	epoch = current;
	lastScale = scale;
	a.suite = suite;
	hasReticle = reticle;
	ready = false;
	const auto factory = SurfFindRgbaTextureFactory();
	if (!factory.create) return nullptr;
	// Source procedural texture IDs cannot grow after their first upload.
	// Keep one per supported POT size across mode and UI resets.
	const int large = scale > 1.6f;
	a.width = large ? 2048 : 1024;
	a.height = 1024;
	if (!Pack(a,scale)) return nullptr;
	std::unique_ptr<BYTE[]> pixels(new (std::nothrow) BYTE[a.width*a.height*4]);
	if (!pixels || !Bake(pixels.get(),a)) return nullptr;
	Finishes(pixels.get(),a,scale);
	AmmoArt(pixels.get(),a);
	ColorMark(pixels.get(),a,ArcTip,[suite](float x,float y){ return GaugePointer(suite,x,y); });
	if (reticle) ColorMark(pixels.get(),a,Reticle,[suite](float x,float y){ return Sight(suite,x,y); });
	if (suite == HudSuite::Koi) KoiArt(pixels.get(),a,scale);
	if (suite == HudSuite::Orbit) OrbitArt(pixels.get(),a,scale);
	if (suite == HudSuite::DeadPrint) PrintArt(pixels.get(),a,scale);
	if (ids[large] < 0) ids[large] = factory.create(factory.surface,true);
	a.id = ids[large];
	ready = a.id >= 0 && Upload(a,pixels.get());
	return ready ? &a : nullptr;
}
} // namespace signal_art
