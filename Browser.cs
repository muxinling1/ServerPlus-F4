using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.Runtime.InteropServices;
using System.Threading;
using System.Windows.Forms;

internal static partial class Probe {
    internal sealed class Entry {
        public ulong Key;
        public long Updated;
        public string Name,Map,Players,Ping,Address,Tags;
        public int Bots;
        public ushort QueryPort;
        public int ListedDifficulty;
        public bool Password;
    }
    static volatile bool Stopping;
    static Action<List<Entry>,int,int,int> Publish;
    // Windows x86 gameserveritem_t, matchmakingtypes.h. Validate app ID before reading player data.
    static Entry ReadEntry(IntPtr row){
        uint ip=SteamAPI_servernetadr_t_GetIP(row);
        ushort port=SteamAPI_servernetadr_t_GetConnectionPort(row);
        if(Marshal.ReadInt32(row,144)!=550 || ip==0 || port==0)throw new InvalidDataException("服务器数据格式不匹配");
        int ping=Marshal.ReadInt32(row,8);
        return new Entry {Key=((ulong)ip<<16)|port,Name=ServerName(row),Map=CleanText(IntPtr.Add(row,46),32),
            Players=Marshal.ReadInt32(row,148)+" / "+Marshal.ReadInt32(row,152),
            Bots=Marshal.ReadInt32(row,156),Password=Marshal.ReadByte(row,160)!=0,Tags=CleanText(IntPtr.Add(row,236),128),
            QueryPort=SteamAPI_servernetadr_t_GetQueryPort(row),
            ListedDifficulty=DescriptionDifficulty(CleanText(IntPtr.Add(row,78),64)),
            Ping=ping<0?"—":ping+" ms",Address=String.Format("{0}.{1}.{2}.{3}:{4}",ip>>24,(ip>>16)&255,(ip>>8)&255,ip&255,port)};
    }
    [DllImport("user32.dll")] static extern bool SetProcessDPIAware();
    [STAThread] static int Main(string[] args){
        if(args.Length==2 && args[0]=="--live"){
#if F4_PACKAGE
            if(!File.Exists(@"bin\steam_api.dll"))return 2;
            Environment.SetEnvironmentVariable("SteamAppId","550");
#else
            Directory.SetCurrentDirectory(@"D:\steam\steamapps\common\Left 4 Dead 2");
#endif
            return LiveNative(args[1]);
        }
#if F4_PACKAGE
        return 1;
#else
        if(args.Length==1 && args[0]=="--snapshot"){
            Directory.SetCurrentDirectory(@"D:\steam\steamapps\common\Left 4 Dead 2");
            return CaptureNative();
        }
        SetProcessDPIAware();
        Application.EnableVisualStyles();
        Application.SetCompatibleTextRenderingDefault(false);
        string game=@"D:\steam\steamapps\common\Left 4 Dead 2";
        if(!File.Exists(Path.Combine(game,@"bin\steam_api.dll")) || !File.Exists(Path.Combine(game,"steam_appid.txt"))){
            MessageBox.Show("找不到求生之路 2 或 Steam AppID 文件。","Server Plus");return 1;
        }
        Directory.SetCurrentDirectory(game);
        if(args.Length>0 && args[0]=="--test")using(var test=new Browser())return test.Test();
        return RunMenuBrowser();
#endif
    }
    sealed class Grid:DataGridView { public Grid(){DoubleBuffered=true;} }
    sealed partial class Browser:Form {
        static readonly Color Ink=Color.FromArgb(24,36,53), Muted=Color.FromArgb(91,108,128), Teal=Color.FromArgb(0,111,100);
        readonly Grid table=new Grid();
        readonly Button refresh=new Button();
        readonly Label summary=new Label(),status=new Label(),clock=new Label();
        readonly ProgressBar bar=new ProgressBar();
        readonly Dictionary<ulong,DataGridViewRow> rows=new Dictionary<ulong,DataGridViewRow>();
        readonly HashSet<ulong> seen=new HashSet<ulong>();
        readonly Stopwatch watch=new Stopwatch();
        readonly System.Windows.Forms.Timer tick=new System.Windows.Forms.Timer{Interval=100};
        int total,replied,failed;
        bool testing;
        public Browser(){
            Text="Skeeto Server Plus   /   V0.07";
            Font=new Font("Microsoft YaHei UI",10);
            BackColor=Color.White; ForeColor=Ink;
            ClientSize=new Size(1250,755); MinimumSize=new Size(1080,680);
            StartPosition=FormStartPosition.CenterScreen;
            var top=new Panel{Dock=DockStyle.Top,Height=100,BackColor=Ink};
            var title=new Label{Text="Steam 组服务器",Font=new Font(Font.FontFamily,18,FontStyle.Bold),ForeColor=Color.White,AutoSize=true,Location=new Point(22,15)};
            summary.SetBounds(25,60,700,28);summary.ForeColor=Color.FromArgb(190,213,229);
            summary.Anchor=AnchorStyles.Top|AnchorStyles.Left|AnchorStyles.Right;
            refresh.Text="刷新状态  F5";refresh.FlatStyle=FlatStyle.Flat;refresh.FlatAppearance.BorderSize=0;
            refresh.BackColor=Color.FromArgb(106,231,202);refresh.ForeColor=Ink;
            refresh.Font=new Font(Font,FontStyle.Bold);
            top.Width=ClientSize.Width; refresh.SetBounds(top.Width-164,28,138,42);
            refresh.Anchor=AnchorStyles.Right|AnchorStyles.Top; refresh.Cursor=Cursors.Hand;
            top.Controls.AddRange(new Control[]{title,summary,refresh});
            ConfigureRefresh(top);
            ConfigureGameReturn(top);
            var bottom=new Panel{Dock=DockStyle.Bottom,Height=48,Width=ClientSize.Width,BackColor=Color.FromArgb(240,244,248)};
            status.SetBounds(19,13,bottom.Width-180,28);status.Anchor=AnchorStyles.Left|AnchorStyles.Right|AnchorStyles.Top;
            clock.SetBounds(bottom.Width-160,13,140,25);clock.TextAlign=ContentAlignment.TopRight;clock.ForeColor=Muted;
            clock.Anchor=AnchorStyles.Top|AnchorStyles.Right;
            bar.Dock=DockStyle.Top;bar.Height=4;bottom.Controls.AddRange(new Control[]{status,clock,bar});
            table.Dock=DockStyle.Fill;table.BackgroundColor=Color.White;table.BorderStyle=BorderStyle.None;
            table.AllowUserToAddRows=table.AllowUserToDeleteRows=table.AllowUserToResizeRows=table.RowHeadersVisible=false;
            table.ReadOnly=true;table.MultiSelect=false;table.SelectionMode=DataGridViewSelectionMode.FullRowSelect;
            table.AutoSizeColumnsMode=DataGridViewAutoSizeColumnsMode.Fill; table.RowTemplate.Height=37;
            table.EnableHeadersVisualStyles=false;table.ColumnHeadersHeightSizeMode=DataGridViewColumnHeadersHeightSizeMode.DisableResizing;
            table.ColumnHeadersHeight=39;table.CellBorderStyle=DataGridViewCellBorderStyle.SingleHorizontal;
            table.ColumnHeadersBorderStyle=DataGridViewHeaderBorderStyle.None;table.GridColor=Color.FromArgb(232,238,243);
            table.ColumnHeadersDefaultCellStyle.BackColor=Color.FromArgb(240,244,248);
            table.ColumnHeadersDefaultCellStyle.ForeColor=Muted;
            table.ColumnHeadersDefaultCellStyle.SelectionBackColor=table.ColumnHeadersDefaultCellStyle.BackColor;
            table.ColumnHeadersDefaultCellStyle.Padding=table.DefaultCellStyle.Padding=new Padding(9,0,0,0);
            table.DefaultCellStyle.SelectionBackColor=Color.FromArgb(206,245,237);table.DefaultCellStyle.SelectionForeColor=Ink;
            string[] labels={"服务器名称","战役 / 章节","人数","延迟","状态"};int[] weights={38,29,10,11,12};
            for(int i=0;i<labels.Length;i++)table.Columns.Add(new DataGridViewTextBoxColumn{HeaderText=labels[i],FillWeight=weights[i],MinimumWidth=i==0?185:i==1?130:92,SortMode=DataGridViewColumnSortMode.NotSortable});
            Controls.Add(table);Controls.Add(BrowseBar());Controls.Add(Details());Controls.Add(bottom);Controls.Add(top);
            refresh.Click+=delegate{StartQuery(false);};KeyPreview=true;
            KeyDown+=delegate(object s,KeyEventArgs e){if(e.KeyCode==Keys.F5){e.Handled=true;StartQuery(e.Control);}};
            tick.Tick+=delegate{clock.Text=watch.Elapsed.TotalSeconds.ToString("0.0")+" 秒";};
            Shown+=delegate{if(!testing){ReadStars();StartQuery(true);LoadDirectory();}};
            FormClosing+=delegate(object s,FormClosingEventArgs e){Stopping=true;wake.Set();if(workerRunning){e.Cancel=true;Hide();}};
            FormClosed+=delegate{tick.Dispose();};
        }
        void Post(Action a){
            try{if(!IsDisposed && IsHandleCreated)BeginInvoke(a);}
            catch(InvalidOperationException){if(!IsDisposed && !Disposing)throw;}
        }
        void UpdateRows(List<Entry> batch,int n,int r,int f){
            total=n;replied=r;failed=f;
            foreach(Entry item in batch){
                seen.Add(item.Key);
                item.Updated=DateTime.UtcNow.Ticks;
                PutRow(item,false);
            }
            ApplyFilters();
            bar.Style=ProgressBarStyle.Continuous;bar.Value=n>0?Math.Min(100,(r+f)*100/n):0;
            summary.Text=String.Format("已响应 {0} 台    ·    候选 {1} 条    ·    查询失败 {2} 条",seen.Count,n,f);
            status.Text=String.Format("已处理 {0} / {1} 条    ·    顺序已锁定",r+f,n);
        }
        void Finish(int code){
            watch.Stop();tick.Stop();if(Stopping){Close();return;}
            clock.Text=watch.Elapsed.TotalSeconds.ToString("0.00")+" 秒";
            bar.Style=ProgressBarStyle.Continuous;bar.Value=code==0?100:0;
            refresh.Enabled=session || testing;refresh.Text="刷新状态  F5";
            discover.Enabled=true;discover.Text="重查名单  Ctrl+F5";
            Schedule();
            foreach(var pair in rows)if(!seen.Contains(pair.Key)){
                var row=pair.Value;row.DefaultCellStyle.ForeColor=Muted;row.Cells[4].Style.ForeColor=Muted;
                row.Cells[4].Value=code==0?"未更新":"上次结果";
                row.Cells[2].Value=row.Cells[3].Value="—";
            }
            PinIfNeeded();
            ApplyFilters();
            if(code==0)SaveSnapshot();
            int missing=Math.Max(0,total-replied-failed);
            summary.Text=String.Format("响应 {0} 台   ·   候选 {1}   ·   失败 {2}{3}   ·   保留旧行 {4} 台",
                seen.Count,total,failed,missing>0?"   ·   未回报 "+missing:"",rows.Count-seen.Count);
            status.ForeColor=code==0?Teal:Color.Firebrick;
            status.Text=code==0?DateTime.Now.ToString("HH:mm:ss")+(full?"  名单更新完成":"  状态刷新完成")+"    ·    顺序已锁定"+(cacheNote==""?"":"    ·    "+cacheNote):
                code==14?"Steam 返回状态 4，请稍后再试。已保留列表。":
                code==3?"无法连接 Steam，请确认已登录并重试。":
                code==7?"当前没有可查询的 Steam 组。":"查询未完成（"+code+"），请稍后重试。";
        }
        public int Test(){
            testing=true;ShowInTaskbar=false;Opacity=0;Show();Application.DoEvents();
            var sample=new List<Entry>();
            for(int i=1;i<=80;i++)sample.Add(new Entry{Key=(ulong)i,Name="测试服 "+i,Map="c1m1_hotel",Players="1 / 4",Ping="45 ms",Address="test"});
            UpdateRows(sample,80,80,0);Finish(0);
            table.CurrentCell=table.Rows[39].Cells[0];table.FirstDisplayedScrollingRowIndex=33;
            seen.Clear();sample.RemoveAt(2);sample.Reverse();sample[0].Players="3 / 4";
            sample.Add(new Entry{Key=81,Name="新增",Map="c2m1",Players="1 / 4",Ping="10 ms"});
            UpdateRows(sample,80,80,0);Finish(0);Application.DoEvents();
            bool pass=table.FirstDisplayedScrollingRowIndex==33 && (ulong)table.CurrentRow.Tag==40 && table.Rows.Count==81 &&
                (ulong)table.Rows[80].Tag==81 && (string)table.Rows[2].Cells[4].Value=="未更新" && (string)table.Rows[79].Cells[2].Value=="3 / 4";
            seen.Clear();Finish(14);pass=pass && table.Rows.Count==81 && refresh.Enabled;
            pass=pass && TestMaps() && TestCache() && TestTools();
            Close();return pass?0:21;
        }
    }
}
