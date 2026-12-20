#pragma once
#include <windows.h>
#include <wincrypt.h>
#include <cstdio>
#include <atomic>
#include <cstring>
#include <algorithm>
namespace ServerPlus {
using Endpoint=unsigned long long;
struct Favorites {
    Endpoint keys[4096]{};
    unsigned count=0;
    bool contains(Endpoint k)const{return std::binary_search(keys,keys+count,k);}
    bool toggle(Endpoint k){
        auto at=std::lower_bound(keys,keys+count,k);
        if(at<keys+count && *at==k){std::move(at+1,keys+count,at);--count;return true;}
        if(count>=4096)return false;
        std::move_backward(at,keys+count,keys+count+1);*at=k;++count;return true;
    }
};
struct FavoriteStore {
    SRWLOCK lock=SRWLOCK_INIT;
    Favorites state{};
    std::atomic<unsigned> changed{0},saved{0};
    std::atomic<bool> loaded{false},failed{false};
    bool load(const wchar_t* path){
        FILE* f=nullptr;
        if(_wfopen_s(&f,path,L"rb"))return GetFileAttributesW(path)==INVALID_FILE_ATTRIBUTES && GetLastError()==ERROR_FILE_NOT_FOUND;
        BYTE buf[40000];auto n=fread(buf,1,sizeof(buf),f);fclose(f);
        DATA_BLOB in{DWORD(n),buf},out{};
        if(!n || !CryptUnprotectData(&in,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&out))return false;
        bool ok=out.cbData<=sizeof(state.keys) && out.cbData%8==0;
        if(ok){
            state.count=out.cbData/8;
            if(out.cbData)memcpy(state.keys,out.pbData,out.cbData);
            std::sort(state.keys,state.keys+state.count);
        }
        LocalFree(out.pbData);return ok;
    }
    bool write(const wchar_t* path){
        Favorites snapshot;
        AcquireSRWLockShared(&lock);snapshot=state;ReleaseSRWLockShared(&lock);
        DATA_BLOB in{DWORD(snapshot.count*8),reinterpret_cast<BYTE*>(snapshot.keys)},out{};
        if(!CryptProtectData(&in,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&out))return false;
        wchar_t tmp[1024];swprintf_s(tmp,L"%s.%lu.tmp",path,GetCurrentProcessId());
        FILE* f=nullptr;bool ok=false;
        if(!_wfopen_s(&f,tmp,L"wb")){
            bool complete=fwrite(out.pbData,1,out.cbData,f)==out.cbData;
            ok=fclose(f)==0 && complete && MoveFileExW(tmp,path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
        }
        LocalFree(out.pbData);return ok;
    }
    void pump(){
        if(!loaded && !failed){
            if(load(serverPlusStars))loaded=true;else failed=true;
        }
        unsigned current=changed;
        if(loaded && saved!=current){failed=!write(serverPlusStars);saved=current;}
    }
    bool update(const Favorites& next){
        if(!loaded || !TryAcquireSRWLockExclusive(&lock))return false;
        state=next;++changed;ReleaseSRWLockExclusive(&lock);return true;
    }
};
inline FavoriteStore favorites;
}
