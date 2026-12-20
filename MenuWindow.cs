using System;
using System.Diagnostics;
using System.Drawing;
using System.Runtime.InteropServices;
using System.Threading;
using System.Windows.Forms;

internal static partial class Probe {
    [DllImport("user32.dll")] static extern bool SetForegroundWindow(IntPtr hwnd);
    [DllImport("user32.dll")] static extern bool AllowSetForegroundWindow(int processId);
    [DllImport("user32.dll")] static extern bool IsIconic(IntPtr hwnd);
    [DllImport("user32.dll")] static extern bool ShowWindowAsync(IntPtr hwnd,int command);

    // A second click in Skeeto signals the session that already owns the server list.
    static int RunMenuBrowser(){
        bool first;
        using(var show=new EventWaitHandle(false,EventResetMode.AutoReset,@"Local\SkeetoServerPlus.Menu.Activate",out first)){
            if(!first){
                using(var current=Process.GetCurrentProcess()){
                    foreach(var other in Process.GetProcessesByName(current.ProcessName))using(other){
                        try{
                            if(other.Id!=current.Id && other.SessionId==current.SessionId &&
                                String.Equals(other.MainModule.FileName,Application.ExecutablePath,StringComparison.OrdinalIgnoreCase))
                                AllowSetForegroundWindow(other.Id);
                        }catch(InvalidOperationException){}catch(System.ComponentModel.Win32Exception){}
                    }
                }
                show.Set();return 0;
            }
            using(var w=new Browser())
            using(var check=new System.Windows.Forms.Timer{Interval=150}){
                check.Tick+=delegate{
                    if(!Stopping && show.WaitOne(0)){
                        if(w.WindowState==FormWindowState.Minimized)w.WindowState=FormWindowState.Normal;
                        w.Show();w.BringToFront();w.Activate();SetForegroundWindow(w.Handle);
                    }
                };
                check.Start();Application.Run(w);
            }
        }
        return 0;
    }
    sealed partial class Browser {
        static IntPtr GameWindow(){
            foreach(var game in Process.GetProcessesByName("left4dead2"))using(game){
                try{
                    IntPtr window=game.MainWindowHandle;
                    if(window!=IntPtr.Zero)return window;
                }catch(InvalidOperationException){}
            }
            return IntPtr.Zero;
        }
        void ConfigureGameReturn(Panel top){
            var back=new Button{Text="返回游戏  Esc",ForeColor=Color.White,BackColor=Ink,FlatStyle=FlatStyle.Flat,Cursor=Cursors.Hand};
            back.FlatAppearance.BorderColor=Muted;back.SetBounds(245,17,125,33);
            top.Controls.Add(back);
            back.Click+=delegate{ReturnToGame();};
            var handle=GameWindow();
            if(handle!=IntPtr.Zero){
                var bounds=Screen.FromHandle(handle).WorkingArea;
                StartPosition=FormStartPosition.Manual;
                Size=new Size(Math.Min(Width,bounds.Width),Math.Min(Height,bounds.Height));
                Location=new Point(bounds.Left+Math.Max(0,(bounds.Width-Width)/2),bounds.Top+Math.Max(0,(bounds.Height-Height)/2));
            }
        }
        void ReturnToGame(){
            if(testing)return;
            var handle=GameWindow();
            if(handle==IntPtr.Zero){status.Text="未找到运行中的求生之路 2。";return;}
            if(IsIconic(handle))ShowWindowAsync(handle,9);
            SetForegroundWindow(handle);
            WindowState=FormWindowState.Minimized;
        }
    }
}
