using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Threading;
using System.Runtime.InteropServices;
using System.Windows.Forms;

internal static partial class Probe {
    [DllImport(Api,CallingConvention=C)]
    static extern void SteamAPI_ISteamMatchmakingServers_RefreshQuery(IntPtr api,IntPtr request);
    static readonly AutoResetEvent wake=new AutoResetEvent(false);
    static volatile bool rediscover;
    static Action<int> RoundComplete;
    static Action<List<uint>> OnGroups;

    // Keep the request and callbacks on their original Steam thread until a new list is requested.
    static int LiveSession(IntPtr api,IntPtr req,HashSet<int> ok,HashSet<int> failed,ref int result){
        var delivered=new HashSet<int>();
        while(!Stopping){
            var elapsed=Stopwatch.StartNew();
            int previousFailures=-1;
            while(result<0 && elapsed.ElapsedMilliseconds<25000){
                SteamAPI_RunCallbacks();
                if(Stopping)return 15;
                if(delivered.Count!=ok.Count || result>=0 || failed.Count!=previousFailures){
                    var batch=new List<Entry>();
                    foreach(int index in ok)if(delivered.Add(index)){
                        var ptr=SteamAPI_ISteamMatchmakingServers_GetServerDetails(api,req,index);
                        if(ptr!=IntPtr.Zero)batch.Add(ReadEntry(ptr));
                    }
                    previousFailures=failed.Count;
                    Publish(batch,SteamAPI_ISteamMatchmakingServers_GetServerCount(api,req),ok.Count,failed.Count);
                }
                if(result<0)Thread.Sleep(25);
            }
            if(result==4)return 14;
            if(result!=0)return result==2?0:9;
            RoundComplete(ok.Count>0?0:11);
            while(!Stopping && !wake.WaitOne(200)) SteamAPI_RunCallbacks();
            if(Stopping)return 15;
            if(rediscover)return -2;
            ok.Clear();failed.Clear();delivered.Clear();result=-1;
            SteamAPI_ISteamMatchmakingServers_RefreshQuery(api,req);
        }
        return 15;
    }
    sealed partial class Browser {
        readonly Button discover=new Button();
        readonly ComboBox interval=new ComboBox();
        readonly System.Windows.Forms.Timer auto=new System.Windows.Forms.Timer();
        bool session,workerRunning,full;
        string cacheNote="";
        void ConfigureRefresh(Panel top){
            summary.Width=top.Width-505;
            discover.SetBounds(top.Width-322,28,146,42);
            discover.Text="重查名单  Ctrl+F5";discover.ForeColor=Color.White;
            discover.BackColor=Ink;discover.FlatStyle=FlatStyle.Flat;
            discover.FlatAppearance.BorderColor=Muted;discover.Cursor=Cursors.Hand;
            discover.Anchor=AnchorStyles.Top|AnchorStyles.Right;
            discover.Click+=delegate{StartQuery(true);};
            interval.SetBounds(top.Width-470,36,132,30);
            interval.DropDownStyle=ComboBoxStyle.DropDownList;
            interval.Anchor=AnchorStyles.Top|AnchorStyles.Right;
            interval.Items.AddRange(new object[]{"仅手动刷新","每 30 秒","每 60 秒","每 120 秒"});
            interval.SelectedIndex=0;
            interval.SelectedIndexChanged+=delegate{Schedule();};
            auto.Tick+=delegate{
                if(WindowState!=FormWindowState.Minimized && session && !watch.IsRunning)StartQuery(false);
            };
            top.Controls.AddRange(new Control[]{discover,interval});
            FormClosed+=delegate{auto.Dispose();};
            OnGroups=groups=>{
                string scope=Snapshot.Scope(groups);
                Post(()=>Restore(scope));
            };
            RoundComplete=code=>Post(()=>{if(!Stopping){session=true;Finish(code);}});
        }
        void Schedule(){
            auto.Stop();
            if(interval.SelectedIndex<=0 || !session || watch.IsRunning || Stopping)return;
            auto.Interval=30000<<(interval.SelectedIndex-1);auto.Start();
        }
        void StartQuery(bool newList){
            if(watch.IsRunning || Stopping)return;
            auto.Stop();full=newList || !session;
            seen.Clear();total=replied=failed=0;
            refresh.Enabled=discover.Enabled=false;
            if(full)discover.Text="查找中…";else refresh.Text="刷新中…";
            watch.Restart();tick.Start();
            bar.Style=ProgressBarStyle.Marquee;bar.Value=0;
            status.Text=full?"正在向 Steam 获取服务器名单":"正在刷新现有服务器状态";
            status.ForeColor=Muted;
            summary.Text="保留 "+rows.Count+" 台    ·    顺序已锁定";
            if(workerRunning){rediscover=full;wake.Set();return;}
            workerRunning=true;
            Publish=(batch,n,r,f)=>Post(()=>UpdateRows(batch,n,r,f));
            var worker=new Thread(delegate(){
                int code;
                try{
                    do {code=Execute(new[]{"list"});}while(code==-2 && !Stopping);
                }catch(Exception){code=16;}
                Post(()=>{workerRunning=session=false;Finish(code);});
            });
            worker.IsBackground=true;worker.Start();
        }
    }
}
