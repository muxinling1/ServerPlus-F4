using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Windows.Forms;

internal static partial class Probe {
    sealed partial class Browser {
        readonly MapCatalog catalog=new MapCatalog(Environment.CurrentDirectory);
        readonly Dictionary<ulong,string> rawMaps=new Dictionary<ulong,string>();
        readonly Label mapTitle=new Label(),chapter=new Label(),host=new Label(),raw=new Label(),
            author=new Label(),source=new Label(),population=new Label();
        readonly Button link=new Button();
        string url="";
        Panel Details(){
            var panel=new Panel{Dock=DockStyle.Right,Width=298,BackColor=Color.FromArgb(242,247,249),AutoScroll=true};
            Action<Label,string,int,int,float,Color,bool> place=(label,text,y,h,size,color,bold)=>{
                label.SetBounds(20,y,254,h);label.ForeColor=color;label.Text=text;label.AutoEllipsis=true;label.UseMnemonic=false;
                label.Font=new Font(Font.FontFamily,size,bold?FontStyle.Bold:FontStyle.Regular);
                panel.Controls.Add(label);
            };
            place(directory,"正在读取社区目录…",10,22,9,Teal,true);
            art.SetBounds(20,36,256,128);art.Controls.Add(placeholder);panel.Controls.Add(art);
            delay.Tick+=delegate{FetchCover();};
            FormClosed+=delegate{delay.Dispose();foreach(var img in images.Values)img.Dispose();};
            place(mapTitle,"请选择服务器",173,50,14,Ink,true);
            place(chapter,"",224,23,10,Teal,true);
            place(raw,"",248,39,9,Muted,false);
            place(author,"",289,37,9,Muted,false);
            place(new Label(),"附件来源",329,21,9,Muted,false);
            place(source,"",350,29,10,Ink,true);
            link.SetBounds(20,382,256,34);link.FlatStyle=FlatStyle.Flat;link.FlatAppearance.BorderSize=0;
            link.BackColor=Teal;link.ForeColor=Color.White;link.Cursor=Cursors.Hand;link.Visible=false;
            link.Click+=delegate{
                if(url=="")return;
                try { Process.Start(new ProcessStartInfo(url){UseShellExecute=true}); }
                catch(System.ComponentModel.Win32Exception){MessageBox.Show("浏览器未能打开，请手动访问 "+url);}
            };
            panel.Controls.Add(link);
            place(new Label(),"所选服务器",429,22,9,Muted,false);
            place(host,"",453,46,10,Ink,true);
            place(population,"",503,29,10,Teal,false);
            join.SetBounds(20,539,256,40);join.FlatStyle=FlatStyle.Flat;join.FlatAppearance.BorderSize=0;
            join.BackColor=Ink;join.ForeColor=Color.White;join.Cursor=Cursors.Hand;join.Enabled=false;
            join.Text="加入服务器";join.Click+=delegate{JoinRow(table.CurrentRow);};
            panel.Controls.Add(join);
            table.CurrentCellChanged+=delegate{if(!changing)ShowDetails();};
            return panel;
        }
        void ClearDetails(){
            mapTitle.Text="请选择服务器";chapter.Text=raw.Text=author.Text=source.Text=host.Text=population.Text=url="";
            link.Visible=false;join.Enabled=false;join.Text="加入服务器";ShowCover(new MapInfo());
        }
        void ShowDetails(){
            var row=table.CurrentRow;
            string original;
            if(row==null || row.Tag==null || !rawMaps.TryGetValue((ulong)row.Tag,out original)){ClearDetails();return;}
            join.Enabled=ConnectTarget(row)!="";
            join.Text=join.Enabled?"加入服务器    Enter":"等待服务器响应";
            var map=catalog.Lookup(original);
            mapTitle.Text=map.Title;chapter.Text=map.Chapter;
            ShowCover(map);
            raw.Text="原名  "+original;author.Text="制作  "+(map.Author==""?"未提供":map.Author);
            source.Text=map.Source;url=map.Url;
            link.Visible=url!="";
            link.Text=url==MapCatalog.Guide?"查看战役目录与分包  ↗":url.Contains("steamcommunity")?"查看创意工坊附件  ↗":"查看 GameMaps 附件  ↗";
            host.Text=Convert.ToString(row.Cells[0].Value);
            population.Text=row.Cells[4].Value+"    ·    "+row.Cells[2].Value+"    ·    "+row.Cells[3].Value;
        }
        bool TestMaps(){
            if(catalog.OfficialCount!=57 || catalog.Lookup("maps/C1M1_hotel.bsp").Label!="死亡中心 · 旅馆"
                || catalog.Lookup("c13m2_southpinestream").Chapter!="松木之河"
                || catalog.Lookup("c14m2_lighthouse").Title!="临死一搏")return false;
            var key=(ulong)table.CurrentRow.Tag;
            if(catalog.Lookup("死亡中心 [2/4]").Chapter!="街道" || catalog.Lookup("死亡中心 [2/5]").Url!="")return false;
            rawMaps[key]="c1m1_hotel";ShowDetails();
            if(art.Image==null || art.Image.Width!=256)return false;
            rawMaps[key]="c8m1_apartment";ShowDetails();
            if(art.Image==null)return false;
            rawMaps[key]="l4d2_bts02_station";ShowDetails();
            if(!url.EndsWith("/6691") || art.Image!=null)return false;
            rawMaps[key]="异世界之旅 mysterious worl";ShowDetails();
            if(!link.Visible || !url.EndsWith("2627011708"))return false;
            rawMaps[key]="unknown_xyz";ShowDetails();
            return !link.Visible && mapTitle.Text=="unknown_xyz" && url=="";
        }
    }
}
