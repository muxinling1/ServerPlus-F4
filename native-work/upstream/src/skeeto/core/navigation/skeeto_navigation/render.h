#pragma once
#include <initializer_list>
#include "navigation/skeeto_navigation/nav.h"
#include "navigation/skeeto_navigation/guidance.h"
#include "navigation/skeeto_navigation/items.h"
namespace minimap {
constexpr int Pixels=320;
constexpr int DetailedPixels=480;
constexpr bool WantsDetailedRaster(int drawSize){return drawSize>Pixels;}
struct Point {float x,y;};
inline void SinCos(float degrees,float& s,float& c){
    // Bounded polynomial; avoids an external CRT dependency.
    float x=degrees*0.0174532925199433f;
    while(x>3.141592654f)x-=6.283185307f;while(x< -3.141592654f)x+=6.283185307f;
    float x2=x*x;
    s=x*(1+x2*(-1.f/6+x2*(1.f/120+x2*(-1.f/5040+x2*(1.f/362880+x2*(-1.f/39916800))))));
    c=1+x2*(-1.f/2+x2*(1.f/24+x2*(-1.f/720+x2*(1.f/40320+x2*(-1.f/3628800+x2/479001600)))));
}
struct View {
    Vec player{};float yaw=0,range=1200,ground=0,band=96;int layer=0,style=0,shape=0;bool rotate=true,layering=true;
    float s=0,c=1,scale=1,markerScale=1;
    unsigned groundArea=nav::Invalid;
    void Prepare(){SinCos(yaw,s,c);scale=(Pixels-16)/(2*range);}
    Point Project(float x,float y)const{float dx=x-player.x,dy=y-player.y;
        return rotate?Point{Pixels*.5f+(dx*s-dy*c)*scale,Pixels*.5f-(dx*c+dy*s)*scale}:Point{Pixels*.5f+dx*scale,Pixels*.5f-dy*scale};}
    Vec World(float x,float y)const{float dx=(x-Pixels*.5f)/scale,dy=-(y-Pixels*.5f)/scale;
        return rotate?Vec{player.x+dx*s+dy*c,player.y-dx*c+dy*s,0}:Vec{player.x+dx,player.y+dy,0};}
    float LayerZ()const{return ground+layer*192.f;}
};
inline unsigned Color(unsigned r,unsigned g,unsigned b,unsigned a=255){return r|(g<<8)|(b<<16)|(a<<24);}
struct Scene {
    View view;Vec teammates[64]{};int count=0;unsigned meshSerial=0,overlaySerial=0,routeSerial=0;
    static bool Moved(Vec a,Vec b,float tolerance){return nav::Abs(a.x-b.x)>tolerance||nav::Abs(a.y-b.y)>tolerance||nav::Abs(a.z-b.z)>2;}
    bool TerrainMatches(const Scene& other)const {
        const auto& a=view;const auto& b=other.view;
        float delta=nav::Abs(a.yaw-b.yaw);if(delta>180)delta=nav::Abs(delta-360);
        return meshSerial==other.meshSerial&&a.style==b.style&&a.shape==b.shape&&a.rotate==b.rotate&&(!a.rotate||delta<=.25f)&&
            a.markerScale==b.markerScale&&a.range==b.range&&a.groundArea==b.groundArea&&a.band==b.band&&a.layer==b.layer&&a.layering==b.layering&&
            nav::Abs(a.ground-b.ground)<=2&&!Moved(a.player,b.player,.35f/a.scale);
    }
    bool Matches(const Scene& other)const {
        const auto& a=view;const auto& b=other.view;
        float delta=nav::Abs(a.yaw-b.yaw);if(delta>180)delta=nav::Abs(delta-360);
        if(meshSerial!=other.meshSerial||overlaySerial!=other.overlaySerial||routeSerial!=other.routeSerial||count!=other.count||a.style!=b.style||a.shape!=b.shape||delta>.25f||
           a.markerScale!=b.markerScale||a.range!=b.range||a.groundArea!=b.groundArea||a.band!=b.band||a.layer!=b.layer||a.rotate!=b.rotate||a.layering!=b.layering||
           nav::Abs(a.ground-b.ground)>2||Moved(a.player,b.player,.35f/a.scale))return false;
        for(int i=0;i<count;++i)if(Moved(teammates[i],other.teammates[i],.35f/a.scale))return false;
        return true;
    }
};
// The panel is the map disc only; no text rows sit above or below it.
struct Layout {
    int x,y,size,font,margin;
    static Layout Make(int width,int height,int requested,int posX,int posY){
        Layout l{};l.font=Limit(height*14/1080,12,26);l.margin=Limit(20*height/1080,12,64);
        int maximum=int(nav::Min(float(width-2*l.margin),float(height-2*l.margin)));
        l.size=Limit(requested*height/1080,160,Limit(maximum,160,16000));
        int travelX=width-2*l.margin-l.size,travelY=height-2*l.margin-l.size;
        if(travelX<0)travelX=0;if(travelY<0)travelY=0;
        l.x=l.margin+(Limit(posX,0,10000)*travelX+5000)/10000;
        l.y=l.margin+(Limit(posY,0,10000)*travelY+5000)/10000;return l;
    }
};
// Disc geometry in texture pixels around the texture centre.
constexpr float Center=Pixels*.5f,Rim=Pixels*.5f-1.5f,RingInner=Rim-5,TickOuter=RingInner-1;
constexpr float TargetRadius=TickOuter-22,TeamRadius=TickOuter-16;
inline float Root(float x){
    if(x<=0)return 0;union{float f;unsigned u;}bits{x};bits.u=(bits.u>>1)+0x1fbd1df5u;float r=bits.f;
    for(int i=0;i<3;++i)r=.5f*(r+x/r);return r;
}
// Shape 0 is the disc, shape 1 a rounded square with the same outer extent.
constexpr float SquareCorner=22;
// Clamp a texture point into the shape; `limit` is the disc radius or square half extent.
inline Point ClampShape(Point p,int shape,float limit,bool* clamped=nullptr){
    float dx=p.x-Center,dy=p.y-Center;
    if(!shape){float d=Root(dx*dx+dy*dy);bool outside=d>limit;
        if(clamped)*clamped=outside;return outside?Point{Center+dx*limit/d,Center+dy*limit/d}:p;}
    bool outside=false;
    if(dx>limit){dx=limit;outside=true;}else if(dx<-limit){dx=-limit;outside=true;}
    if(dy>limit){dy=limit;outside=true;}else if(dy<-limit){dy=-limit;outside=true;}
    const float corner=nav::Max(SquareCorner-(Rim-limit),6.f),inner=limit-corner;
    float ax=nav::Abs(dx)-inner,ay=nav::Abs(dy)-inner;
    if(ax>0&&ay>0){float d=Root(ax*ax+ay*ay);if(d>corner){float k=corner/d;ax*=k;ay*=k;dx=(dx<0?-1.f:1.f)*(inner+ax);dy=(dy<0?-1.f:1.f)*(inner+ay);outside=true;}}
    if(clamped)*clamped=outside;return outside?Point{Center+dx,Center+dy}:p;
}
inline float NorthBadge(float markerScale){return float(Limit(int(8*markerScale+.5f),6,15));}
inline Point NorthPoint(const View& v){
    Point north=v.Project(v.player.x,v.player.y+v.range);float dx=north.x-Center,dy=north.y-Center,d=Root(dx*dx+dy*dy);
    float r=TickOuter-NorthBadge(v.markerScale)-3;if(d<=.001f)return {Center,Center-r};
    if(!v.shape)return {Center+dx*r/d,Center+dy*r/d};
    float m=nav::Max(nav::Abs(dx),nav::Abs(dy));return ClampShape({Center+dx*r/m,Center+dy*r/m},1,r);
}
// Project off-screen markers along their bearing. Independent X/Y clamping
// would pile distant objectives into the square's corners.
inline Point EdgePoint(const View& v,Vec world,float limit,float reach,bool* clamped){
    const Point p=v.Project(world.x,world.y);
    const float dx=p.x-Center,dy=p.y-Center;
    const float extent=v.shape?nav::Max(nav::Abs(dx),nav::Abs(dy)):Root(dx*dx+dy*dy);
    const float scale=extent>limit?limit/extent:1.f;
    bool corner=false;
    Point at{Center+dx*scale,Center+dy*scale};
    if(v.shape)at=ClampShape(at,1,limit,&corner);
    const bool edge=extent>limit||corner;
    if(clamped)*clamped=edge;
    if(!edge)return p;
    // Only edge arrows can slide inward to make room for the north badge.
    const Point north=NorthPoint(v);
    const float clear=NorthBadge(v.markerScale)+2+reach;
    const float x=at.x-north.x,y=at.y-north.y;
    if(x*x+y*y<clear*clear){
        const float nx=north.x-Center,ny=north.y-Center;
        const float radius=Root(nx*nx+ny*ny)-clear;
        const float ax=at.x-Center,ay=at.y-Center;
        const float k=nav::Min(radius/Root(ax*ax+ay*ay),1.f);
        at={Center+ax*k,Center+ay*k};
    }
    return at;
}
inline Point TargetPoint(const View& v,const guidance::Navigator& n,bool* clamped=nullptr){
    const float reach=18*v.markerScale;
    return EdgePoint(v,n.Target(),nav::Min(TargetRadius,TickOuter-reach),reach,clamped);
}
inline Point TeamPoint(const View& v,Vec p,bool* clamped=nullptr){
    const float reach=12*v.markerScale;
    return EdgePoint(v,p,nav::Min(TeamRadius,TickOuter-reach),reach,clamped);
}
constexpr int SurveyStyle=2,BloomStyle=3;
struct DiscPalette {
    unsigned casing,accent,major,minor,badge;
    unsigned northEdge=Color(255,102,76),north=Color(199,54,40);
};
inline DiscPalette Palette(int style){
    if(style==SurveyStyle)return {Color(29,48,54),Color(211,153,76),Color(34,50,52),Color(64,82,84),Color(255,240,200)};
    if(style==BloomStyle)return {Color(26,9,52),Color(224,147,255),Color(255,214,249),Color(252,190,236),Color(66,23,94),Color(255,181,238),Color(179,30,132)};
    return style?DiscPalette{Color(6,14,16),Color(227,181,104),Color(255,225,160),Color(183,164,124),Color(28,31,26)}
                :DiscPalette{Color(5,11,21),Color(94,191,222),Color(176,240,255),Color(115,164,193),Color(12,28,44)};
}
// Source point-samples procedural textures. Resolve the moving map before
// applying the static bezel, then submit the active square at 1:1 with Surface.
struct Display {
    static constexpr int MaxSide=960; // 480 design pixels at 2160p
    static constexpr int tiers[]={320,480,640,MaxSide};
    static int Tier(int size){
        int i=0;
        while(i+1<int(_countof(tiers))&&size>tiers[i])++i;
        return i;
    }
    struct Sample {int lo,hi;unsigned weight;};
    struct Finish {unsigned ink;unsigned keep;};
    Sample axis[MaxSide]{};
    // One quadrant is enough for both the disc and the rounded square.
    Finish quadrant[MaxSide/2][MaxSide/2]{};
    unsigned rgba[MaxSide*MaxSide]{};
    int side=0,source=0,shape=0,style=0;
    static unsigned Lerp(unsigned a,unsigned b,unsigned t){
        const unsigned rb=0x00ff00ffu,g=0x0000ff00u;
        const unsigned w=256-t;
        return ((((a&rb)*w+(b&rb)*t+0x800080u)>>8)&rb)
             | ((((a&g)*w+(b&g)*t+0x8000u)>>8)&g);
    }
    static float Sat(float x){return Limit(x,0.f,1.f);}
    static float Stroke(float d,float width){return Sat(.5f+width*.5f-nav::Abs(d));}
    Finish Bake(float x,float y)const{
        const float scale=side/float(Pixels);
        const float distance=Root(x*x+y*y);
        const float radius=Rim*scale;
        float depth=radius-distance;
        if(shape){
            const float corner=SquareCorner*scale;
            const float ax=x-radius+corner,ay=y-radius+corner;
            const float u=nav::Max(ax,0.f),v=nav::Max(ay,0.f);
            depth=corner-Root(u*u+v*v)-nav::Min(nav::Max(ax,ay),0.f);
        }
        // Work in physical pixels. A dark outer lip, continuous hairline,
        // four polished shoulders and a recessed inner edge share one mask.
        const float alpha=Sat(.5f+depth*.7f);
        if(!alpha)return {};
        if(depth>44*scale&&nav::Abs(distance-(Pixels-16)*.25f*scale)>1.f)
            return {0xff000000u,256};
        const auto palette=Palette(style);
        if(style==SurveyStyle){
            // A paper margin with two ink rules and brass registration tabs.
            // Cache the range circle with the bezel, above the terrain.
            const float d=depth/scale;
            if(d<5.8f){
                const float ruled=nav::Max(Stroke(depth-3.9f*scale,scale),Sat(1.65f*scale-depth+.5f));
                const unsigned paper=nav::Min(x,y)<4*scale?palette.accent:palette.badge;
                return {Lerp(paper,palette.casing,unsigned(ruled*256))|(unsigned(alpha*255+.5f)<<24),0};
            }
            const float ring=Stroke(distance-76*scale,1);
            const unsigned tone=unsigned(50*ring+72*Sat(1-d/23));
            return {palette.casing,256-tone};
        }
        if(style==BloomStyle){
            // Two luminous filaments meet at four white flares.
            const float d=depth/scale,axis=nav::Min(x,y)/scale;
            const float flare=Sat(1-axis/26);
            const float wire=Stroke(depth-2*scale,nav::Max(1.f,1.4f*scale));
            const float light=Sat(wire+.48f*Stroke(depth-4.7f*scale,1)+.48f*flare*flare);
            const float glow=Sat(1-d/19);
            const unsigned hue=Lerp(palette.accent,Color(255,149,190),unsigned(256*y/(x+y+1)));
            const unsigned tint=Lerp(hue,palette.major,unsigned(256*flare));
            const unsigned ink=Lerp(palette.casing,tint,unsigned(256*Sat(light+.32f*glow*glow)));
            const float opacity=Sat(1.5f-d*.17f)+.32f*glow;
            return {ink|(unsigned(alpha*255+.5f)<<24),256-unsigned(256*Sat(opacity))};
        }
        const float inset=nav::Max(1.65f,2.65f*scale);
        const float rim=nav::Max(1.f,1.1f*scale);
        const float along=nav::Min(x,y)/scale;
        const float shoulder=Sat((along-5)*scale)*Sat((38-along)*scale);
        const float edge=Stroke(depth-inset,rim+shoulder*scale*.65f);
        const float thread=Stroke(depth-inset-2.4f*scale,1.f);
        const float fade=Sat(1-depth/(44*scale));
        const float backing=Sat(1-depth/(9*scale));
        const float deep=nav::Max(.34f*fade*fade,backing);
        const float guide=Stroke(distance-(Pixels-16)*.25f*scale,1.f)*Sat(nav::Min(x,y)-6*scale);
        const float shine=Sat(edge*(.59f+.35f*shoulder)+.26f*thread+.14f*guide);
        const unsigned metal=Lerp(palette.accent,palette.major,unsigned(shoulder*235));
        const unsigned weight=unsigned(256*nav::Max(deep,shine)+.5f);
        if(!weight)return {0xff000000u,256};
        // Store the combined accent only where the metal covers the map.
        const unsigned ink=shine>0 ? Lerp(palette.casing,metal,unsigned(Sat(shine*256/weight)*256)) : palette.casing;
        return {(ink&0xffffffu)|(unsigned(alpha*255+.5f)<<24),256-weight};
    }
    void Prepare(int size,int input,const View& v){
        if(side==size&&source==input&&shape==v.shape&&style==v.style)return;
        side=size;source=input;shape=v.shape;style=v.style;
        for(int i=0;i<side;++i){
            const float p=Limit((i+.5f)*source/side-.5f,0.f,float(source-1));
            const int lo=int(p);
            axis[i]={lo,lo+1<source?lo+1:lo,unsigned((p-lo)*256+.5f)};
        }
        for(int y=0;y<(side+1)/2;++y)for(int x=0;x<(side+1)/2;++x)
            quadrant[y][x]=Bake((side-1)*.5f-x,(side-1)*.5f-y);
    }
    void Resolve(const unsigned* pixels,int input,int requested,const View& v){
        // One cached table per axis. Only dirty scenes and physical size
        // changes reach this pass. No sampling work on a reused frame.
        const int pitch=tiers[Tier(requested)];
        Prepare(requested>MaxSide?MaxSide:requested,input,v);
        for(int y=0;y<side;++y){
            const auto row=axis[y];
            const unsigned *a=pixels+row.lo*source,*b=pixels+row.hi*source;
            const Finish* mask=quadrant[y<side/2?y:side-1-y];
            auto* out=rgba+y*pitch;
            for(int x=0;x<side;++x){
                const auto& f=mask[x<side/2?x:side-1-x];
                if(!f.keep){out[x]=f.ink;continue;}
                unsigned c;
                if(side==source)c=a[x];
                else {
                    const auto col=axis[x];
                    const unsigned p=a[col.lo],q=a[col.hi],r=b[col.lo],s=b[col.hi];
                    // Most flat terrain samples have four identical texels.
                    c=(p==q&&p==r&&p==s)?p:Lerp(Lerp(p,q,col.weight),Lerp(r,s,col.weight),row.weight);
                }
                out[x]=(f.ink&0xff000000u)|(f.keep==256?(c&0xffffffu):Lerp(f.ink,c,f.keep));
            }
        }
    }
};

template<int Size>
struct RasterAt {
    static constexpr int TextureSize=Size;
    static constexpr float Scale=float(Size)/Pixels;
    static constexpr unsigned TerrainPixelLimit=unsigned(2000000ull*Size*Size/Pixels/Pixels);
    static Point TexturePoint(Point p){return {p.x*Scale,p.y*Scale};}
    unsigned rgba[Size*Size]{};
    unsigned terrain[Size*Size]{};unsigned terrainBuilds=0;
    unsigned char coverage[Size*Size]{};
    unsigned char heightColor[Size*Size]{};
    // Render-only topology: no coverage, height, or NAV connection is changed.
    unsigned char detail[Size*Size]{};
    unsigned flood[Size*Size]{};
    unsigned softenedHoles=0,softenedIslands=0;
    unsigned activeAreas=0,pixelWork=0;bool budgetExceeded=false;
    // Clip world-space projections before rasterizing the stroke.
    bool Clip(Point& a,Point& b){
        float dx=b.x-a.x,dy=b.y-a.y,t0=0,t1=1;
        const float p[]={-dx,dx,-dy,dy},q[]={a.x-3,Pixels-4-a.x,a.y-3,Pixels-4-a.y};
        for(int i=0;i<4;++i){if(nav::Abs(p[i])<.00001f){if(q[i]<0)return false;continue;}float t=q[i]/p[i];if(p[i]<0){if(t>t1)return false;t0=nav::Max(t0,t);}else{if(t<t0)return false;t1=nav::Min(t1,t);}}
        Point origin=a;a={origin.x+dx*t0,origin.y+dy*t0};b={origin.x+dx*t1,origin.y+dy*t1};return true;
    }
    static unsigned Mix(unsigned dst,unsigned src,unsigned w){
        const unsigned inv=255-w;
        return Color(((dst&255)*inv+(src&255)*w)/255,(((dst>>8)&255)*inv+((src>>8)&255)*w)/255,
                     (((dst>>16)&255)*inv+((src>>16)&255)*w)/255);
    }
    void Blend(int x,int y,unsigned color,unsigned alpha){
        if(x<3||y<3||x>=Size-3||y>=Size-3)return;auto& dest=rgba[y*Size+x];
        dest=(dest&0xff000000u)|(Mix(dest,color,alpha)&0xffffffu);
    }
    // Sweep along the major axis. Each column visits only a narrow band
    // around the capsule, even for routes crossing the whole map diagonally.
    void Stroke(Point a,Point b,unsigned color,int radius){
        a=TexturePoint(a);b=TexturePoint(b);
        const bool transpose=nav::Abs(b.y-a.y)>nav::Abs(b.x-a.x);
        if(transpose){a={a.y,a.x};b={b.y,b.x};}
        if(a.x>b.x){const Point start=a;a=b;b=start;}
        const float dx=b.x-a.x,dy=b.y-a.y;
        const float invLengthSq=dx>0.f?1.f/(dx*dx+dy*dy):0.f;
        const float slope=dx>0.f?dy/dx:0.f;
        const float inner=(radius+.5f)*Scale-.5f,outer=inner+1.f;
        const float outerSq=outer*outer,innerSq=inner*inner;
        const float band=outer*(1.f+nav::Abs(slope));
        const int first=Limit(int(a.x-outer),3,Size-4),last=Limit(int(b.x+outer),3,Size-4);
        for(int u=first;u<=last;++u){
            const float px=u+.5f-a.x;
            const float middle=a.y+slope*Limit(px,0.f,dx);
            const int low=Limit(int(middle-band),3,Size-4),high=Limit(int(middle+band),3,Size-4);
            for(int v=low;v<=high;++v){
                const float py=v+.5f-a.y;
                const float along=Limit((px*dx+py*dy)*invLengthSq,0.f,1.f);
                const float ex=px-dx*along,ey=py-dy*along,distSq=ex*ex+ey*ey;
                if(distSq>=outerSq)continue;
                const unsigned alpha=distSq<=innerSq?255u:unsigned((outer-Root(distSq))*255.f+.5f);
                Blend(transpose?v:u,transpose?u:v,color,alpha);
            }
        }
    }
    void Dot(Point at,unsigned color,int radius){Stroke(at,at,color,radius);}
    void Line(Point a,Point b,unsigned color,int radius=0){
        if(Clip(a,b))Stroke(a,b,color,radius);
    }
    static float Side(Point a,Point b,Point p){return (b.x-a.x)*(p.y-a.y)-(b.y-a.y)*(p.x-a.x);}
    void Triangle(Point a,Point b,Point c,unsigned color,unsigned alpha=255){
        a=TexturePoint(a);b=TexturePoint(b);c=TexturePoint(c);
        int x0=Limit(int(nav::Min(a.x,nav::Min(b.x,c.x)))-1,3,Size-4),x1=Limit(int(nav::Max(a.x,nav::Max(b.x,c.x)))+1,3,Size-4);
        int y0=Limit(int(nav::Min(a.y,nav::Min(b.y,c.y)))-1,3,Size-4),y1=Limit(int(nav::Max(a.y,nav::Max(b.y,c.y)))+1,3,Size-4);
        float sign=Side(a,b,c)>=0?1.f:-1.f;
        for(int y=y0;y<=y1;++y)for(int x=x0;x<=x1;++x){unsigned covered=0;for(int j=0;j<2;++j)for(int i=0;i<2;++i){Point p{float(x)+.25f+i*.5f,float(y)+.25f+j*.5f};if(Side(a,b,p)*sign>=0&&Side(b,c,p)*sign>=0&&Side(c,a,p)*sign>=0)++covered;}if(covered)Blend(x,y,color,alpha*covered/4);}
    }
    void Cover(int at,unsigned char level,unsigned char tint){
        if(level>coverage[at]||(level==coverage[at]&&nav::Abs(float(tint)-128)<nav::Abs(float(heightColor[at])-128))){coverage[at]=level;heightColor[at]=tint;}
    }
    // Only real ground links across a shared, step-height seam extend the visible floor.
    static bool WalkSeam(const nav::Area& a,const nav::Area& b){
        constexpr float seam=4.f,step=18.f; // L4D2 NAV StepHeight
        constexpr unsigned jump=0x2;
        if(((a.flags|b.flags)&jump)||!guidance::Walkable(b))return false;
        const float ox=nav::Min(a.x2,b.x2)-nav::Max(a.x1,b.x1);
        const float oy=nav::Min(a.y2,b.y2)-nav::Max(a.y1,b.y1);
        if(!((nav::Abs(ox)<=seam&&oy>seam)||(nav::Abs(oy)<=seam&&ox>seam)))return false;
        const Vec p=guidance::Portal(a,b);
        return nav::Abs(nav::Height(b,p.x,p.y)-p.z)<=step;
    }
    unsigned walkBits[(nav::MaxAreas+31)/32]{};
    bool WalkConnected(unsigned index)const{
        return index<nav::MaxAreas&&(walkBits[index/32]&(1u<<(index%32)))!=0;
    }
    void FindWalkableFloor(const nav::Mesh& mesh,const View& v){
        memset(walkBits,0,((mesh.count+31)/32)*sizeof(unsigned));
        if(!v.layering||v.groundArea>=mesh.count||!guidance::Walkable(mesh.areas[v.groundArea]))return;
        unsigned queue[512],head=0,tail=0,budget=2048;
        auto add=[&](unsigned i){walkBits[i/32]|=1u<<(i%32);queue[tail++]=i;};
        add(v.groundArea);
        const float reach=v.range*1.5f;
        while(head<tail&&tail<_countof(queue)&&budget){
            const auto& a=mesh.areas[queue[head++]];
            for(unsigned e=0;e<a.edgeCount&&tail<_countof(queue)&&budget;++e){
                --budget;
                const unsigned to=mesh.edges[a.firstEdge+e];
                if(to>=mesh.count||WalkConnected(to))continue;
                const auto& b=mesh.areas[to];
                if(b.x2<v.player.x-reach||b.x1>v.player.x+reach||b.y2<v.player.y-reach||b.y1>v.player.y+reach)continue;
                if(WalkSeam(a,b))add(to);
            }
        }
    }
    void Area(const nav::Area& a,const View& v,bool connected=false){
        if(budgetExceeded)return;
        float reach=v.range*1.5f;
        if(a.x2<v.player.x-reach||a.x1>v.player.x+reach||a.y2<v.player.y-reach||a.y1>v.player.y+reach)return;
        float lo=nav::Min(nav::Min(a.z1,a.z2),nav::Min(a.zNE,a.zSW)),hi=nav::Max(nav::Max(a.z1,a.z2),nav::Max(a.zNE,a.zSW));
        if(v.layering&&!connected&&(hi<v.LayerZ()-v.band-500||lo>v.LayerZ()+v.band+500))return;
        if(a.x2-a.x1<=.01f||a.y2-a.y1<=.01f)return;
        const bool flat=hi-lo<.01f;float dz=a.z1-v.LayerZ();
        unsigned char flatLevel=(!v.layering||connected||nav::Abs(dz)<=v.band)?2:1;
        unsigned char flatTint=(unsigned char)Limit(int(128+dz*.18f),1,255);
        const float invX=1/(a.x2-a.x1),invY=1/(a.y2-a.y1);
        const float du=(v.rotate?v.s:1)*invX/(v.scale*Scale),dv=(v.rotate?-v.c:0)*invY/(v.scale*Scale);
        Point p[]={v.Project(a.x1,a.y1),v.Project(a.x2,a.y1),v.Project(a.x2,a.y2),v.Project(a.x1,a.y2)};
        for(auto& point:p)point=TexturePoint(point);
        float lowY=p[0].y,highY=lowY;for(int i=1;i<4;++i){lowY=nav::Min(lowY,p[i].y);highY=nav::Max(highY,p[i].y);}
        int first=Limit(int(lowY),2,Size-3),last=Limit(int(highY)+1,2,Size-3);bool counted=false;
        for(int y=first;y<=last;++y){float scan=y+.5f,left=1e20f,right=-1e20f;int hits=0;
            for(int edge=0;edge<4;++edge){Point u=p[edge],w=p[(edge+1)%4];if((u.y<=scan&&w.y>scan)||(w.y<=scan&&u.y>scan)){float x=u.x+(scan-u.y)*(w.x-u.x)/(w.y-u.y);left=nav::Min(left,x);right=nav::Max(right,x);++hits;}}
            if(hits<2||right<2||left>=Size-2)continue;
            int x0=Limit(int(left+.5f),2,Size-3),x1=Limit(int(right),2,Size-3);
            pixelWork+=unsigned(nav::Max(0.f,float(x1-x0+1)));
            if(pixelWork>TerrainPixelLimit){budgetExceeded=true;return;}
            if(flat){for(int x=x0;x<=x1;++x)Cover(y*Size+x,flatLevel,flatTint);if(flatLevel==2&&x1>=x0&&!counted){counted=true;++activeAreas;}continue;}
            Vec world=v.World((x0+.5f)/Scale,(y+.5f)/Scale);float u=(world.x-a.x1)*invX,w=(world.y-a.y1)*invY;
            for(int x=x0;x<=x1;++x,u+=du,w+=dv){float uu=Limit(u,0.f,1.f),ww=Limit(w,0.f,1.f);
                float z=(a.z1+(a.zNE-a.z1)*uu)*(1-ww)+(a.zSW+(a.z2-a.zSW)*uu)*ww,dz=z-v.LayerZ();
                unsigned char level=(!v.layering||connected||nav::Abs(dz)<=v.band)?2:1;
                Cover(y*Size+x,level,(unsigned char)Limit(int(128+dz*.18f),1,255));
                if(level==2&&!counted){counted=true;++activeAreas;}
            }
        }
    }
    static bool ClipHeight(Vec& a,Vec& b,float z,float band){
        float dz=b.z-a.z;if(nav::Abs(dz)<.001f)return nav::Abs(a.z-z)<=band;
        float lo=(z-band-a.z)/dz,hi=(z+band-a.z)/dz;if(lo>hi){float swap=lo;lo=hi;hi=swap;}
        lo=nav::Max(lo,0.f);hi=nav::Min(hi,1.f);if(lo>hi)return false;
        Vec start=a,delta=b-a;a=start+delta*lo;b=start+delta*hi;return true;
    }
    void ClassifyDetail(const View& v){
        softenedHoles=softenedIslands=0;for(auto& d:detail)d=0;
        const int holeSpan=int(Limit(int(20*v.markerScale+.5f),12,40)*Scale),islandSpan=int(Limit(int(10*v.markerScale+.5f),6,20)*Scale);
        const unsigned holeArea=unsigned(220*v.markerScale*v.markerScale*Scale*Scale),islandArea=unsigned(36*v.markerScale*v.markerScale*Scale*Scale);
        // Flood four-connected horizontal runs, not individual pixels. Large
        // open regions then enqueue one record per row instead of per pixel.
        static_assert(Size<=512, "minimap flood runs use nine-bit coordinates");
        constexpr int low=2,high=Size-3;
        constexpr int playerLow=Size/2-int(16*Scale),playerHigh=Size/2+int(16*Scale);
        for(int y=low;y<=high;++y)for(int x=low;x<=high;++x){
            const int start=y*Size+x;
            if(detail[start])continue;
            const bool floor=coverage[start]==2;
            bool border=false,player=false;
            unsigned head=0,tail=0,area=0;
            int minX=x,maxX=x,minY=y,maxY=y;
            auto open=[&](int at){return !detail[at]&&(coverage[at]==2)==floor;};
            auto addRun=[&](int row,int seed){
                const int at=row*Size;
                int left=seed,right=seed;
                while(left>low&&open(at+left-1))--left;
                while(right<high&&open(at+right+1))++right;
                const int width=right-left+1;
                memset(detail+at+left,1,width);
                area+=width;
                flood[tail++]=(unsigned(row)<<18)|(unsigned(left)<<9)|unsigned(right);
                if(left<minX)minX=left;
                if(right>maxX)maxX=right;
                if(row<minY)minY=row;
                if(row>maxY)maxY=row;
                border|=row==low||row==high||left==low||right==high;
                player|=row>=playerLow&&row<=playerHigh&&left<=playerHigh&&right>=playerLow;
                return right;
            };
            addRun(y,x);
            while(head<tail){
                const unsigned run=flood[head++];
                const int row=int(run>>18),left=int((run>>9)&511u),right=int(run&511u);
                for(int adjacent=row-1;adjacent<=row+1;adjacent+=2){
                    if(adjacent<low||adjacent>high)continue;
                    const int at=adjacent*Size;
                    for(int col=left;col<=right;++col)
                        if(open(at+col))col=addRun(adjacent,col);
                }
            }
            // Keep the identical outline policy: only enclosed small voids
            // and small islands that do not contain the view center are softened.
            unsigned char mode=1;
            if(!floor&&!border&&area<=holeArea&&maxX-minX<holeSpan&&maxY-minY<holeSpan){mode=2;++softenedHoles;}
            if(floor&&!border&&!player&&area<=islandArea&&maxX-minX<islandSpan&&maxY-minY<islandSpan){mode=3;++softenedIslands;}
            if(mode!=1)for(unsigned i=0;i<tail;++i){
                const unsigned run=flood[i];
                const int row=int(run>>18),left=int((run>>9)&511u),right=int(run&511u);
                memset(detail+row*Size+left,mode,right-left+1);
            }
        }
    }
    void BuildTerrain(const nav::Mesh& mesh,const View& v){
        ++terrainBuilds;
        const bool tactical=v.style==1,survey=v.style==SurveyStyle;
        const bool bloom=v.style==BloomStyle;
        const unsigned ground=bloom?Color(89,60,108):survey?Color(137,165,163):tactical?Color(14,24,24):Color(11,20,34);
        activeAreas=pixelWork=0;budgetExceeded=false;
        for(int i=0;i<Size*Size;++i){coverage[i]=0;heightColor[i]=0;rgba[i]=ground;}
        FindWalkableFloor(mesh,v);
        const float reach=v.range*1.5f;
        mesh.grid.Query(mesh.areas,mesh.count,v.player.x-reach,v.player.y-reach,v.player.x+reach,v.player.y+reach,
            [&](unsigned i){if(!budgetExceeded)Area(mesh.areas[i],v,WalkConnected(i));});
        ClassifyDetail(v);
        for(int y=2;y<Size-2;++y)for(int x=2;x<Size-2;++x){int at=y*Size+x;unsigned char level=coverage[at];
            if(level==2){bool edge=coverage[at-1]!=2||coverage[at+1]!=2||coverage[at-Size]!=2||coverage[at+Size]!=2;
                bool major=(coverage[at-1]!=2&&detail[at-1]!=2)||(coverage[at+1]!=2&&detail[at+1]!=2)||(coverage[at-Size]!=2&&detail[at-Size]!=2)||(coverage[at+Size]!=2&&detail[at+Size]!=2);
                unsigned h=heightColor[at];
                // Light the upper and left banks. Keep the contour on the floor side
                // so narrow passages and stacked floors retain their true footprint.
                const bool lit=coverage[at-Size]!=2||coverage[at-1]!=2;
                if(bloom){
                    // Rose in the upper streets fades into violet in the foreground.
                    const unsigned rose=((Size-y)*18+Size/2)/Size;
                    rgba[at]=detail[at]==3?Color(205,132,179):
                        edge?(major?(lit?Color(255,243,237):Color(255,198,235)):Color(247,177,214)):
                        Color(192+h/8+rose*2,112+h/6+rose,193+h/8-rose);
                    continue;
                }
                if(survey){
                    rgba[at]=detail[at]==3?Color(209,188,148):
                        edge?(major?(lit?Color(53,67,65):Color(33,49,50)):Color(161,143,105)):
                        Color(235+h/13,210+h/7,164+h/5);
                    continue;
                }
                rgba[at]=tactical
                    ? detail[at]==3?Color(64,81,65):edge?(major?(lit?Color(214,230,198):Color(139,175,147)):Color(106,128,99)):Color(39+h/9,76+h/7,71+h/9)
                    : detail[at]==3?Color(56,80,100):edge?(major?(lit?Color(207,233,248):Color(123,162,193)):Color(96,126,151)):Color(42+h/9,74+h/7,103+h/8);}
            else if(bloom){
                if(detail[at]==2)rgba[at]=Color(148,94,155);
                else if(coverage[at-Size]==2||coverage[at+Size]==2||coverage[at-1]==2||coverage[at+1]==2)
                    rgba[at]=Color(210,81,155);
                else if(level==1)rgba[at]=Color(126,83,143);
                else if(coverage[at-2*Size]==2||coverage[at+2*Size]==2||coverage[at-2]==2||coverage[at+2]==2)
                    rgba[at]=Color(148,66,133);
            }
            else if(survey){
                // Restrict engraving to negative space, leaving paths clean at small sizes.
                constexpr int spacing=int(8*Scale),grid=Size/8;
                if(detail[at]==2)rgba[at]=Color(182,182,150);
                else if(coverage[at-Size]==2||coverage[at-2*Size]==2)rgba[at]=Color(68,94,95);
                else if(level==1)rgba[at]=Color(166,184,168);
                else if(x%grid==0||y%grid==0)rgba[at]=Color(100,130,131);
                else if((x+y)%spacing<int(2*Scale))rgba[at]=Color(120,149,149);
            }
            else if(detail[at]==2)rgba[at]=tactical?Color(48,70,57):Color(48,69,84);
            else if(coverage[at-Size]==2||coverage[at-2*Size]==2)
                rgba[at]=tactical?Color(35,54,42):Color(26,49,71);
            else if(level==1)rgba[at]=tactical?Color(30,47,41):Color(27,45,65);
        }
        FilterTerrain();
        // Sparse registration marks stay behind the floor, route and actors.
        constexpr int pitch=Size/8;
        const unsigned grid=survey?Color(10,34,48):tactical?Color(165,178,133):Color(141,180,217);
        for(int y=pitch;y<Size;y+=pitch)for(int x=pitch;x<Size;x+=pitch){
            if(coverage[y*Size+x]||detail[y*Size+x]==2)continue;
            if(bloom){
                // Sparse, uneven starbursts in the voids only.
                const unsigned seed=(x/pitch*37+y/pitch*11)%7;
                const int radius=int((seed==0?4:seed<3?2:1)*Scale);
                const unsigned star=seed%2?Color(235,201,255):Color(255,208,230);
                for(int j=1;j<=radius;++j)for(int at:{y*Size+x+j,y*Size+x-j,(y+j)*Size+x,(y-j)*Size+x})
                    if(!coverage[at])terrain[at]=Mix(terrain[at],star,140*(radius-j+1)/radius);
                terrain[y*Size+x]=Mix(terrain[y*Size+x],star,seed<3?210:99);
                continue;
            }
            const int arm=int(2*Scale);
            for(int j=-arm;j<=arm;++j){
                if(!j)continue;
                const unsigned a=unsigned(48*(arm+1-std::abs(j))/arm);
                for(int i : {y*Size+x+j,(y+j)*Size+x}){
                    if(!coverage[i])terrain[i]=Mix(terrain[i],grid,a);
                }
            }
            terrain[y*Size+x]=Mix(terrain[y*Size+x],grid,58);
        }
    }
    // Filter the finished contour colors into the terrain cache. NAV coverage,
    // marker edges and the map silhouette have their own independent inputs.
    void FilterTerrain(){
        for(int i=0;i<Size*Size;++i)terrain[i]=rgba[i];
        constexpr unsigned rb=0x00ff00ffu,green=0x0000ff00u;
        for(int y=1;y<Size-1;++y)for(int x=1;x<Size-1;++x){
            const int i=y*Size+x;
            const unsigned c=rgba[i],l=rgba[i-1],r=rgba[i+1],u=rgba[i-Size],d=rgba[i+Size];
            if(c==l&&c==r&&c==u&&c==d)continue;
            const unsigned ul=rgba[i-Size-1],ur=rgba[i-Size+1],dl=rgba[i+Size-1],dr=rgba[i+Size+1];
            auto channel=[&](unsigned mask){
                // Retain the contour through the second, display-size sampling pass.
                const unsigned weighted=8*(c&mask)+(l&mask)+(r&mask)+(u&mask)+(d&mask)
                    +(ul&mask)+(ur&mask)+(dl&mask)+(dr&mask);
                return (weighted>>4)&mask;
            };
            terrain[i]=(c&0xff000000u)|channel(rb)|channel(green);
        }
    }
    void Heading(const View& v){
        const float dx=v.rotate?0:v.c,dy=v.rotate?-1:-v.s,k=v.markerScale;
        auto local=[&](float across,float forward){
            return Point{Center+k*(dx*forward-dy*across),Center+k*(dy*forward+dx*across)};
        };
        if(v.style==SurveyStyle){
            // The two colours share a spine. The pivot marks the exact player location.
            const unsigned ink=Color(43,39,38),paper=Color(255,246,214);
            const Point tip=local(0,19),tail=local(0,-13),left=local(-8,0),right=local(8,0);
            Triangle(tip,left,tail,ink);Triangle(tip,right,tail,ink);
            Line(tip,tail,ink,1);
            Triangle(local(0,15),local(-6,0),local(0,-9),Color(246,71,39));
            Triangle(local(0,15),local(6,0),local(0,-9),Color(177,31,28));
            Triangle(local(-6,0),local(6,0),local(0,-9),paper);
            Dot(local(0,0),ink,int(3*k+.5f));Dot(local(0,0),paper,int(1.5f*k+.5f));
            return;
        }
        if(v.style==BloomStyle){
            const unsigned ink=Color(39,8,56),light=Color(255,246,255),pink=Color(255,61,172);
            const Point top=local(0,18),heel=local(0,-5);
            Line(top,heel,ink,1);
            for(float side:{-1.f,1.f}){
                Triangle(top,local(side*12,-11),heel,ink);
                Triangle(local(0,14),local(side*9,-8),local(0,-3),light);
            }
            Line(local(0,13),local(0,-3),light,1);
            Triangle(local(0,9),local(-5,-5),local(5,-5),pink);
            const Point tail=local(0,-10);
            Dot(tail,ink,int(4*k));Dot(tail,pink,int(2*k+.5f));
            return;
        }
        // Feather out the heading fan in marker space, independent of the map range.
        const float unit=Scale*k;
        const Point a=TexturePoint(local(-24.6f,41)),b=TexturePoint(local(24.6f,41));
        const int x0=int(nav::Min(Size*.5f,nav::Min(a.x,b.x))),x1=int(nav::Max(Size*.5f,nav::Max(a.x,b.x)));
        const int y0=int(nav::Min(Size*.5f,nav::Min(a.y,b.y))),y1=int(nav::Max(Size*.5f,nav::Max(a.y,b.y)));
        for(int y=y0;y<=y1;++y)for(int x=x0;x<=x1;++x){
            const float u=x+.5f-Size/2,w=y+.5f-Size/2;
            const float along=u*dx+w*dy;
            if(along<=0||along>=41*unit)continue;
            const float edge=along*.6f-nav::Abs(w*dx-u*dy);
            if(edge>0){
                const float fade=1-along/(41*unit);
                const float glint=nav::Max(0.f,1-nav::Abs(edge-1.f));
                Blend(x,y,Color(255,235,157),unsigned((143+glint*110)*fade*nav::Min(edge,1.f)));
            }
        }
        // Two folded wings with a recessed heel. The world position stays
        // in the bright central facet, even with a route directly underneath.
        const unsigned ink=Color(4,13,25);
        const Point tip=local(0,16),left=local(-10,-10),right=local(10,-10),heel=local(0,-5);
        Triangle(tip,left,heel,ink);Triangle(tip,right,heel,ink);
        Line(tip,heel,ink,1);
        const Point nose=local(0,13),base=local(0,-2);
        Triangle(nose,local(-8,-7),base,Color(255,253,233));
        Triangle(nose,local(8,-7),base,Color(255,183,46));
        Triangle(nose,local(-2,-3),local(1,-2),Color(255,238,166));
    }
    void Cardinal(Point at,int bearing,float scale,const DiscPalette& palette){
        const float k=nav::Max(scale,.78f);
        const int badge=int(NorthBadge(scale));
        if(!bearing){
            Dot(at,palette.badge,badge+2);
            Dot(at,palette.northEdge,badge);
            Dot(at,palette.north,badge-2);
        }else Dot(at,palette.badge,badge);
        const int weight=k>=1.5f?1:0;
        auto pen=[&](float x,float y,float u,float w){
            Line({at.x+x*k,at.y+y*k},{at.x+u*k,at.y+w*k},bearing?palette.major:Color(255,255,244),weight);
        };
        switch(bearing){
        case 0: pen(-3,4,-3,-4);pen(-3,-4,3,4);pen(3,4,3,-4);break;
        case 1: pen(-2.5f,-4,-2.5f,4);pen(-2.5f,-4,3,-4);pen(-2.5f,0,2,0);pen(-2.5f,4,3,4);break;
        case 2: pen(3,-4,-3,-4);pen(-3,-4,-3,0);pen(-3,0,3,0);pen(3,0,3,4);pen(3,4,-3,4);break;
        case 3: pen(-5,-4,-3,4);pen(-3,4,0,-1);pen(0,-1,3,4);pen(3,4,5,-4);break;
        }
    }
    void Compose(const nav::Mesh& mesh,const View& v,const Vec* teammates=nullptr,int count=0,const guidance::Navigator* navigator=nullptr){
        for(int i=0;i<Size*Size;++i)rgba[i]=terrain[i];
        const float kMarker=v.markerScale;
        const DiscPalette palette=Palette(v.style);
        Point north=NorthPoint(v);
        if(!v.shape){
            // A graduated bezel rotates with north while the letter stays upright.
            const float r=TickOuter-NorthBadge(kMarker)-3;
            const float nx=(north.x-Center)/r,ny=(north.y-Center)/r;
            for(int i=1;i<36;++i){
                float s,c;SinCos(i*10.f,s,c);
                const float tx=nx*c-ny*s,ty=nx*s+ny*c;
                const float length=i%3?3.f:i%9?6.f:9.f;
                if(i%9==0&&v.markerScale<=1.15f){
                    Cardinal({Center+tx*(TickOuter-8),Center+ty*(TickOuter-8)},i/9,kMarker,palette);
                    continue;
                }
                if(v.style==BloomStyle&&i%3) {
                    Dot({Center+tx*(TickOuter-2),Center+ty*(TickOuter-2)},palette.minor,1);
                    continue;
                }
                Line({Center+tx*(TickOuter-length),Center+ty*(TickOuter-length)},
                     {Center+tx*TickOuter,Center+ty*TickOuter},i%3?palette.minor:palette.major,i%9?0:1);
            }
        }else{
            // Paired rails leave the rounded corners open for edge markers.
            for(int side=-1;side<=1;side+=2)for(int i=-4;i<=4;++i){
                const float t=Center+30*i,outer=Center+side*TickOuter;
                const float inner=outer-side*(i?4:8);
                const unsigned color=i?palette.minor:palette.major;
                Line({outer,t},{inner,t},color,i?0:1);
                Line({t,outer},{t,inner},color,i?0:1);
            }
        }
        if(navigator)Navigation(mesh,v,*navigator);
        for(int i=0;i<count;++i)Teammate(v,teammates[i]);
        Cardinal(north,0,kMarker,palette);
        Heading(v);
    }
    void Build(const nav::Mesh& mesh,const View& v,const Vec* teammates=nullptr,int count=0,const guidance::Navigator* navigator=nullptr){
        BuildTerrain(mesh,v);Compose(mesh,v,teammates,count,navigator);
    }
    void RouteSegment(const View& v,bool casing,Vec from,Vec to,unsigned color=Color(76,246,206),bool dashed=false,bool connected=false){
        if(v.layering&&!connected&&!ClipHeight(from,to,v.LayerZ(),v.band))return;
        Point a=v.Project(from.x,from.y),b=v.Project(to.x,to.y);if(!Clip(a,b))return;
        int stroke=Limit(int(v.markerScale+.5f),1,2);
        if(casing){Stroke(a,b,Color(6,22,29),stroke+1);return;}
        if(!dashed){Stroke(a,b,color,stroke);return;}
        const float dx=b.x-a.x,dy=b.y-a.y;
        const int steps=int(nav::Max(nav::Abs(dx),nav::Abs(dy)))+1;
        const int period=Limit(int(10*v.markerScale),6,20),dash=Limit(int(6*v.markerScale),4,12);
        auto at=[&](int i){const float t=float(i)/steps;return Point{a.x+dx*t,a.y+dy*t};};
        for(int i=0;i<=steps;i+=period)Stroke(at(i),at(Limit(i+dash-1,0,steps)),color,stroke);
    }
    void LadderMarker(const View& v,Vec at){
        if(v.layering&&nav::Abs(at.z-v.LayerZ())>v.band)return;Point p=v.Project(at.x,at.y);if(p.x<9||p.x>Pixels-10||p.y<9||p.y>Pixels-10)return;
        unsigned c=Color(130,201,255);Dot(p,Color(7,22,24),7);Line({p.x-3,p.y-5},{p.x-3,p.y+5},c);Line({p.x+3,p.y-5},{p.x+3,p.y+5},c);
        for(int y=-3;y<=3;y+=3)Line({p.x-3,p.y+y},{p.x+3,p.y+y},c);
    }
    void Navigation(const nav::Mesh& mesh,const View& v,const guidance::Navigator& n){
        if(n.selected<0||unsigned(n.selected)>=n.goalCount)return;
        // Complete the outline before coloring any segment. At short NAV portals
        // a per-segment outline otherwise cuts holes through the previous fill.
        if(n.state==guidance::State::Route){
            Route(mesh,v,n,true);
            Route(mesh,v,n,false);
        }
        DrawGoal(v,n);
    }
    void Route(const nav::Mesh& mesh,const View& v,const guidance::Navigator& n,bool casing){
        Vec entry=v.player;
        for(unsigned i=1;i<n.routeCount;++i){
            unsigned from=n.route[i-1],to=n.route[i];if(from>=mesh.count||to>=mesh.count)break;
            const auto& a=mesh.areas[from];const auto& b=mesh.areas[to];
            entry={Limit(entry.x,a.x1,a.x2),Limit(entry.y,a.y1,a.y2),0};entry.z=nav::Height(a,entry.x,entry.y);
            const unsigned edgeIndex=n.nodes[from].edge;if(edgeIndex>=n.linkCount)break;
            const auto& link=n.links[edgeIndex];
            if(link.ladder<mesh.ladderCount){
                const auto& l=mesh.ladders[link.ladder];Vec bottom=link.down?l.top:l.bottom,top=link.down?l.bottom:l.top;
                RouteSegment(v,casing,entry,bottom);RouteSegment(v,casing,bottom,top,Color(130,201,255));
                if(!casing){LadderMarker(v,bottom);LadderMarker(v,top);}entry=top;
            }else{
                Vec exit=guidance::Portal(a,b,link.direction);
                const bool connected=WalkConnected(from)&&WalkConnected(to)&&WalkSeam(a,b);
                RouteSegment(v,casing,entry,exit,Color(76,246,206),false,connected);
                entry={Limit(exit.x,b.x1,b.x2),Limit(exit.y,b.y1,b.y2),0};entry.z=nav::Height(b,entry.x,entry.y);
                if(link.unusual){Vec d=entry-exit;if(d.Dot(d)<1)entry=guidance::Center(b);RouteSegment(v,casing,exit,entry,Color(242,188,112),true); }
                else RouteSegment(v,casing,exit,entry,Color(76,246,206),false,connected);
            }
            if(i+1==n.routeCount)RouteSegment(v,casing,entry,n.Target(),Color(76,246,206),false,WalkConnected(to));
        }
    }
    void DrawGoal(const View& v,const guidance::Navigator& n){
        bool edge=false;Point at=TargetPoint(v,n,&edge);
        float dx=at.x-Center,dy=at.y-Center;
        float k=v.markerScale;auto point=[&](float x,float y){return Point{at.x+x*k,at.y+y*k};};
        unsigned color=(n.state==guidance::State::Route||n.state==guidance::State::AtGoal)?Color(76,246,206):n.state==guidance::State::Searching?Color(172,189,197):Color(242,188,112);
        const unsigned ink=Color(6,19,28);
        const int radius=Limit(int(10*k+.5f),7,20);
        Dot(at,ink,radius+2);
        if(edge){
            const float length=Root(dx*dx+dy*dy);dx/=length;dy/=length;
            auto pointer=[&](float tip,float half,unsigned tint){
                Triangle(point(dx*tip,dy*tip),point(dx*7-dy*half,dy*7+dx*half),
                         point(dx*7+dy*half,dy*7-dx*half),tint);
            };
            pointer(18,9,ink);pointer(16,7,color);
        }
        Dot(at,color,radius);
        Triangle(point(-7,0),point(0,-7),point(7,0),ink);
        const int wall=Limit(int(2*k+.5f),1,4);
        Line(point(-2,0),point(-2,3),ink,wall);
        Line(point(2,0),point(2,3),ink,wall);
        Line(point(0,0),point(0,2),ink,wall);
        Line(point(0,2),point(0,6),color,Limit(int(1.5f*k),1,3));
    }
    void Teammate(const View& v,Vec p){
        bool edge=false;const Point at=TeamPoint(v,p,&edge);const float k=v.markerScale;
        const unsigned ink=Color(5,16,35),blue=Color(66,157,255),ice=Color(197,235,255);
        if(edge){
            float dx=at.x-Center,dy=at.y-Center,len=Root(dx*dx+dy*dy);dx/=len;dy/=len;
            auto arrow=[&](float tip,float half,unsigned color){
                Triangle({at.x+dx*tip*k,at.y+dy*tip*k},
                         {at.x+(-dx-dy)*half*k,at.y+(-dy+dx)*half*k},
                         {at.x+(-dx+dy)*half*k,at.y+(-dy-dx)*half*k},color);
            };
            arrow(11,8,ink);arrow(7,5,blue);arrow(4,2,ice);
            return;
        }
        const int r=Limit(int(5*k+.5f),3,10);
        Dot(at,ink,r+2);Dot(at,ice,r);Dot(at,blue,r-1);
        float dz=p.z-v.player.z;
        if(nav::Abs(dz)>100){
            const float dir=dz>0?-1.f:1.f;
            const Point a{at.x-4*k,at.y+dir*9*k},b{at.x,at.y+dir*12*k},c{at.x+4*k,at.y+dir*9*k};
            Line(a,b,ink,2);Line(b,c,ink,2);
            Line(a,b,ice,1);Line(b,c,ice,1);
        }
    }
};
using Raster=RasterAt<Pixels>;
}
