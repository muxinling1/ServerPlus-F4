#pragma once
// Included after the main-menu service and paint declarations.
namespace ServerPlus {
struct Input {
    MainUiTextRequest ticket=0;
    HHOOK listener=nullptr;
    inline static std::atomic<int> delta{0};
    inline static std::atomic<HWND> target{nullptr};
    static LRESULT CALLBACK wheelMessage(int code,WPARAM msg,LPARAM param){
        if(code==HC_ACTION && msg==WM_MOUSEWHEEL && param){
            const auto* mouse=reinterpret_cast<const MOUSEHOOKSTRUCTEX*>(param);
            HWND window=target.load();
            if(window && mouse->hwnd==window && GetForegroundWindow()==window)
                delta.fetch_add(static_cast<short>(HIWORD(mouse->mouseData)));
        }
        return CallNextHookEx(nullptr,code,msg,param);
    }
    void close(){
        if(ticket){MainUiServicesCancelText(ticket);ticket=0;}
        target=nullptr;
        if(listener){UnhookWindowsHookEx(listener);listener=nullptr;}
        delta=0;
    }
    void enter(){
        if(listener)return;
        HWND window=GetForegroundWindow();DWORD process=0;
        DWORD thread=GetWindowThreadProcessId(window,&process);
        if(!thread || process!=GetCurrentProcessId())return;
        target=window;delta=0;
        listener=SetWindowsHookExW(WH_MOUSE,wheelMessage,nullptr,thread);
    }
    bool pollSort(Panel& p){
        bool down=(GetAsyncKeyState(VK_RBUTTON)&0x8000)!=0;
        if(ticket || g_mainUiUnderlay || GetForegroundWindow()!=target.load() ||
           (GetAsyncKeyState(VK_LBUTTON)&0x8000)){
            p.rightPressed=0;p.rightDown=down;
            return false;
        }
        if(down==p.rightDown)return false;
        int x=0,y=0;
        return p.sortClick(down,MainUiMouse(&x,&y)?MainUiHit(x,y):-1);
    }
    bool poll(Panel& p){
        if(!listener)enter();
        bool changed=false;
        if(ticket){
            wchar_t value[64]{};
            auto result=MainUiServicesTakeText(ticket,value,64);
            if(result!=MainUiTextResult::None){
                ticket=0;
                if(result==MainUiTextResult::Accepted)p.setQuery(value);
                changed=true;
            }
        }
        int movement=delta.exchange(0);
        if(!ticket && movement && !(GetAsyncKeyState(VK_LBUTTON)&0x8000))changed|=p.wheel(movement);
        return changed;
    }
    bool action(Panel& p,int panel,int id,bool mouse){
        POINT pt{};GetCursorPos(&pt);
        if(!p.dispatch(panel,id,mouse,GetTickCount(),pt)){
            if(!p.active)close();
            return false;
        }
        if(!p.active)close();
        else if((id==addonId || id==part2Id || id==part3Id) && !p.serverInfo && p.hasDetails()){
            char url[256]{};
            unsigned part=id==part2Id?1:id==part3Id?2:0;
            if(preview.url(url,part))MainUiHubJob(MainUiServicesOpen(0,url));
        }
        else if(id==openId){enter();p.rightDown=(GetAsyncKeyState(VK_RBUTTON)&0x8000)!=0;}
        else if(id==searchId && !ticket)ticket=MainUiServicesText(p.query,"搜索名称、地图、模式或 IP 地址",63);
        return true;
    }
};
}
