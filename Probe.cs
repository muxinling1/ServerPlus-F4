using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.IO;

internal static partial class Probe {
    const string Api = "steam_api.dll";
    const CallingConvention C = CallingConvention.Cdecl;
    [DllImport("kernel32.dll", CharSet=CharSet.Unicode, SetLastError=true)]
    static extern IntPtr LoadLibraryEx(string path, IntPtr file, uint flags);
    [DllImport(Api, CallingConvention=C)] [return: MarshalAs(UnmanagedType.I1)]
    static extern bool SteamAPI_Init();
    [DllImport(Api, CallingConvention=C)] static extern void SteamAPI_Shutdown();
    [DllImport(Api, CallingConvention=C)] static extern IntPtr SteamAPI_SteamFriends_v017();
    [DllImport(Api, CallingConvention=C)] static extern IntPtr SteamAPI_SteamUtils_v010();
    [DllImport(Api, CallingConvention=C)] static extern uint SteamAPI_ISteamUtils_GetAppID(IntPtr utils);
    [DllImport(Api, CallingConvention=C)] static extern int SteamAPI_ISteamFriends_GetClanCount(IntPtr friends);
    [DllImport(Api, CallingConvention=C)] static extern ulong SteamAPI_ISteamFriends_GetClanByIndex(IntPtr friends,int i);
#if !BROWSER
    static int Main(string[] args) { return Execute(args); }
#endif
    static int Execute(string[] args) {
        if(IntPtr.Size != 4) return 1;
        var path = Path.GetFullPath(@"bin\steam_api.dll");
        if(LoadLibraryEx(path,IntPtr.Zero,0x900)==IntPtr.Zero) {
            Console.Error.WriteLine("Load error " + Marshal.GetLastWin32Error()); return 2;
        }
        if(!SteamAPI_Init()) { Console.Error.WriteLine("Steam init failed"); return 3; }
        try {
            var utils=SteamAPI_SteamUtils_v010();
            if(utils==IntPtr.Zero || SteamAPI_ISteamUtils_GetAppID(utils)!=550) return 4;
            var friends=SteamAPI_SteamFriends_v017();
            if(friends==IntPtr.Zero) return 5;
            var groups=new List<uint>();
            int count=SteamAPI_ISteamFriends_GetClanCount(friends);
            for(int i=0;i<count;i++){
                ulong id=SteamAPI_ISteamFriends_GetClanByIndex(friends,i);
                uint number=(uint)id;
                if(((id>>52)&15)==7 && number!=0 && !groups.Contains(number)) groups.Add(number);
            }
            Console.WriteLine("AppID=550 groups={0} valid_unique={1}",count,groups.Count);
            if(count<0 || groups.Count!=count) return 6;
            if(args.Length==0) return 0;
            if(args[0]!="list" || groups.Count==0) return 7;
            return CheckLists(groups,Array.IndexOf(args,"names")>=0,Array.IndexOf(args,"verify")>=0);
        } finally { SteamAPI_Shutdown(); }
    }
}
