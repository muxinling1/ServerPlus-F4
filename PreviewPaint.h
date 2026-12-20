#pragma once
namespace ServerPlus {
inline bool paintCover(int x,int y,int w,int h){
    static int id=-1;
    static unsigned uploaded=0;
    static void* previous=nullptr;
    if(!preview.shown)return false;
    __try {
        auto factory=SurfFindRgbaTextureFactory();
        if(!factory.create)return false;
        if(previous!=factory.surface){previous=factory.surface;id=-1;uploaded=0;}
        if(id<0)id=factory.create(factory.surface,true);
        if(id<0)return false;
        if(uploaded!=preview.serial){
            SurfSetTextureRGBA(id,preview.pixels,256,128,1);
            int width=0,height=0;
            if(!SurfTryTextureSize(id,&width,&height)||width!=256||height!=128)return false;
            uploaded=preview.serial;
        }
        SurfFillFlush();SurfColor(255,255,255,255);
        bool ok=SurfDrawTexturedUv(x,y,x+w,y+h,id,0,0,1,1);
        SurfClearTexture();
        return ok;
    }__except(EXCEPTION_EXECUTE_HANDLER){id=-1;uploaded=0;return false;}
}
}
