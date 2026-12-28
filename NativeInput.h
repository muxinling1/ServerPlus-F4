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
    static bool copyLink(const wchar_t* link){
        if(!validLink(link))return false;
        size_t bytes=(wcslen(link)+1)*sizeof(wchar_t);
        HGLOBAL memory=GlobalAlloc(GMEM_MOVEABLE,bytes);
        if(!memory)return false;
        void* buffer=GlobalLock(memory);
        if(buffer){
            memcpy(buffer,link,bytes);
            GlobalUnlock(memory);
            if(OpenClipboard(g_gameHwnd)){
                bool ok=EmptyClipboard() && SetClipboardData(CF_UNICODETEXT,memory)!=nullptr;
                CloseClipboard();
                if(ok)return true;
            }
        }
        GlobalFree(memory);
        return false;
    }
    bool action(Panel& p,int panel,int id,bool mouse){
        POINT pt{};GetCursorPos(&pt);
        if(!p.dispatch(panel,id,mouse,GetTickCount(),pt)){
            if(!p.active)close();
            return false;
        }
        if(!p.active)close();
        else if(id==copyId && !p.serverInfo && p.hasDetails()){
            p.copied=copyLink(preview.info.url);
            p.copiedSerial=preview.serial;
            p.copiedAt=GetTickCount();
        }
        else if(id==addonId && !p.serverInfo && p.hasDetails()){
            char url[256]{};
            if(preview.url(url))MainUiHubJob(MainUiServicesOpen(0,url));
        }
        else if(id==openId){enter();p.rightDown=(GetAsyncKeyState(VK_RBUTTON)&0x8000)!=0;}
        else if(id==searchId && !ticket)ticket=MainUiServicesText(p.query,"搜索名称、地图、模式或 IP 地址",63);
        return true;
    }
};
}
