using System;
using System.Collections.Generic;
using System.IO.MemoryMappedFiles;
using System.Runtime.InteropServices;
using System.Threading;

internal static partial class Probe {
    [DllImport(Api,CallingConvention=C)] static extern ushort SteamAPI_servernetadr_t_GetQueryPort(IntPtr addr);
    [DllImport(Api,CallingConvention=C)] static extern int SteamAPI_ISteamMatchmakingServers_ServerRules(IntPtr api,uint ip,ushort port,IntPtr receiver);
    [DllImport(Api,CallingConvention=C)] static extern void SteamAPI_ISteamMatchmakingServers_CancelServerQuery(IntPtr api,int handle);
    [UnmanagedFunctionPointer(CallingConvention.ThisCall)] delegate void RuleItem(IntPtr self,IntPtr name,IntPtr value);
    [UnmanagedFunctionPointer(CallingConvention.ThisCall)] delegate void RuleEnd(IntPtr self);
    static int Mode(string value){
        switch(value.Trim().ToLowerInvariant()){
            case "coop":case "campaign":return 1;
            case "versus":return 2;
            case "realism":return 3;
            case "survival":return 4;
            case "scavenge":return 5;
            case "mutation12":return 6;
            default:return value.StartsWith("mutation",StringComparison.OrdinalIgnoreCase)?7:0;
        }
    }
    static int Difficulty(string value){
        switch(value.Trim().ToLowerInvariant()){
            case "easy":return 1;
            case "normal":return 2;
            case "hard":case "advanced":return 3;
            case "impossible":case "expert":return 4;
            default:return 0;
        }
    }
    static int DescriptionDifficulty(string description){
        int result=0;
        foreach(string field in description.Split('|','｜')){
            string word=field.Trim();
            if(word.StartsWith("<") && word.EndsWith(">"))word=word.Substring(1,word.Length-2).Trim();
            int level;
            switch(word){
                case "简单":level=1;break;
                case "普通":case "中等":level=2;break;
                case "困难":case "高级":level=3;break;
                case "专家":level=4;break;
                default:level=Difficulty(word);break;
            }
            if(level==0)continue;
            if(result!=0 && result!=level)return 0;
            result=level;
        }
        return result;
    }
    static int TagsMode(string tags){
        int mode=0;
        foreach(string tag in tags.Split(',')){
            int v=Mode(tag);
            if(v==0)continue;
            if(mode!=0 && mode!=v)return 0;
            mode=v;
        }
        return mode;
    }
    // One selected, responsive server at a time. All callbacks run on the Steam thread.
    sealed class RuleReader:IDisposable {
        readonly MemoryMappedFile file;
        readonly MemoryMappedViewAccessor view;
        readonly IntPtr api,receiver;
        readonly RuleItem pair;
        readonly RuleEnd fail,end;
        int handle=-1,sequence,mode,difficulty,start,requested;
        bool finished;
        public static RuleReader TryOpen(string prefix){
            try{return new RuleReader(prefix);}
            catch(System.IO.IOException){return null;}
            catch(UnauthorizedAccessException){return null;}
        }
        RuleReader(string prefix){
            file=MemoryMappedFile.OpenExisting(prefix+"preview");
            view=file.CreateViewAccessor(0,128);
            api=SteamAPI_SteamMatchmakingServers_v002();
            pair=delegate(IntPtr self,IntPtr key,IntPtr value){
                if(key==IntPtr.Zero||value==IntPtr.Zero)return;
                string name=CleanText(key,64).ToLowerInvariant();
                if(name=="mp_gamemode")mode=Mode(CleanText(value,64));
                if(name=="z_difficulty")difficulty=Difficulty(CleanText(value,48));
            };
            fail=delegate{finished=true;};end=delegate{finished=true;};
            receiver=Marshal.AllocHGlobal(16);
            Marshal.WriteIntPtr(receiver,IntPtr.Add(receiver,4));
            Marshal.WriteIntPtr(receiver,4,Marshal.GetFunctionPointerForDelegate(pair));
            Marshal.WriteIntPtr(receiver,8,Marshal.GetFunctionPointerForDelegate(fail));
            Marshal.WriteIntPtr(receiver,12,Marshal.GetFunctionPointerForDelegate(end));
        }
        void Cancel(){
            if(handle!=-1 && !finished)SteamAPI_ISteamMatchmakingServers_CancelServerQuery(api,handle);
            handle=-1;
        }
        public void Pump(Dictionary<ulong,Entry> items){
            int seq=view.ReadInt32(104);
            if(seq!=sequence){
                Cancel();sequence=seq;start=Environment.TickCount;requested=0;
                mode=difficulty=0;finished=false;return;
            }
            if(seq==0 || requested==2 || unchecked(Environment.TickCount-start)<300)return;
            if(requested==0){
                uint ip=view.ReadUInt32(108),port=view.ReadUInt32(112);
                Entry entry;
                if(seq!=view.ReadInt32(104))return;
                if(ip!=0 && port>0 && port<=65535 && items.TryGetValue(((ulong)ip<<16)|port,out entry)){
                    int tag=TagsMode(entry.Tags);
                    if(tag==1 || tag==3)difficulty=entry.ListedDifficulty;
                    if(difficulty==0 && api!=IntPtr.Zero && entry.QueryPort!=0)
                        handle=SteamAPI_ISteamMatchmakingServers_ServerRules(api,ip,entry.QueryPort,receiver);
                }
                requested=1;
            }
            if(handle!=-1 && !finished && unchecked(Environment.TickCount-start)<3800)return;
            Cancel();requested=2;
            view.Write(116,0);view.Write(120,mode);view.Write(124,difficulty);
            Thread.MemoryBarrier();view.Write(116,seq);
        }
        public void Dispose(){
            Cancel();Marshal.FreeHGlobal(receiver);view.Dispose();file.Dispose();GC.KeepAlive(this);
        }
    }
}
