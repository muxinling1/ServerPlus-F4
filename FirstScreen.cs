using System;
using System.IO;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text;

internal static partial class Probe {
    [DllImport(Api,CallingConvention=C)] static extern IntPtr SteamAPI_SteamUser_v021();
    [DllImport(Api,CallingConvention=C)] static extern ulong SteamAPI_ISteamUser_GetSteamID(IntPtr user);

    // Cache only rows that responded. The helper never seeds its live query set from disk.
    internal static class FirstScreen {
        const int Header=72, Row=556, Limit=1024;
        const uint Live=0x44505353, Cached=0x43505353;
        internal static byte[] Scope(string groups){
            try{
                var user=SteamAPI_SteamUser_v021();
                if(user==IntPtr.Zero)return null;
                ulong account=SteamAPI_ISteamUser_GetSteamID(user);
                if(account==0)return null;
                return Encoding.UTF8.GetBytes("ServerPlus17/"+account+"/"+groups);
            }catch(EntryPointNotFoundException){return null;}
        }
        internal static void Publish(string path,byte[] bytes){
            string tmp=path+"."+Guid.NewGuid().ToString("N")+".tmp";
            try{
                File.WriteAllBytes(tmp,bytes);
                if(File.Exists(path))File.Replace(tmp,path,null);else File.Move(tmp,path);
            }finally{if(File.Exists(tmp))File.Delete(tmp);}
        }
        internal static byte[] Encode(byte[] live,byte[] scope,DateTime now){
            if(scope==null || live.Length<Header || BitConverter.ToUInt32(live,0)!=Live)return null;
            int n=BitConverter.ToInt32(live,4);
            if(n<1 || n>Limit || live.Length!=Header+n*Row)return null;
            var compact=new byte[8+live.Length];
            Buffer.BlockCopy(BitConverter.GetBytes(now.Ticks),0,compact,0,8);
            Buffer.BlockCopy(BitConverter.GetBytes(Cached),0,compact,8,4);
            Buffer.BlockCopy(live,8,compact,16,Header-8);
            int count=0;
            for(int i=0;i<n;i++){
                int src=Header+i*Row,dst=8+Header+count*Row;
                if(live[src+454]!=1)continue;
                // UTF-16 name, map label, endpoint and raw map only. All volatile fields remain zero.
                Buffer.BlockCopy(live,src,compact,dst,384);
                Buffer.BlockCopy(live,src+448,compact,dst+448,6);
                Buffer.BlockCopy(live,src+456,compact,dst+456,96);
                count++;
            }
            if(count==0)return null;
            Buffer.BlockCopy(BitConverter.GetBytes(count),0,compact,12,4);
            Array.Resize(ref compact,8+Header+count*Row);
            return ProtectedData.Protect(compact,scope,DataProtectionScope.CurrentUser);
        }
        internal static byte[] Decode(byte[] bytes,byte[] scope,DateTime now){
            if(scope==null || bytes.Length>Header+Row*Limit+8192)return null;
            byte[] data;
            try{data=ProtectedData.Unprotect(bytes,scope,DataProtectionScope.CurrentUser);}
            catch(CryptographicException){return null;}
            if(data.Length<8+Header || BitConverter.ToUInt32(data,8)!=Cached)return null;
            long stamp=BitConverter.ToInt64(data,0);
            if(stamp>now.Ticks || stamp<now.AddDays(-1).Ticks)return null;
            int count=BitConverter.ToInt32(data,12);
            if(count<1 || count>Limit || data.Length!=8+Header+count*Row)return null;
            var sheet=new byte[data.Length-8];
            Buffer.BlockCopy(data,8,sheet,0,sheet.Length);
            return sheet;
        }
        internal static bool Restore(string path,byte[] scope){
            try{
                var file=new FileInfo(path+".cache");
                if(scope==null || !file.Exists || file.Length>Header+Row*Limit+8192)return false;
                var sheet=Decode(File.ReadAllBytes(file.FullName),scope,DateTime.UtcNow);
                if(sheet==null)return false;
                Publish(path,ProtectedData.Protect(sheet,null,DataProtectionScope.CurrentUser));
                return true;
            }catch(IOException){}catch(UnauthorizedAccessException){}catch(CryptographicException){}
            return false;
        }
        internal static void Save(string path,byte[] live,byte[] scope){
            try{
                var data=Encode(live,scope,DateTime.UtcNow);
                if(data!=null)Publish(path+".cache",data);
            }catch(IOException){}catch(UnauthorizedAccessException){}catch(CryptographicException){}
        }
    }
}
