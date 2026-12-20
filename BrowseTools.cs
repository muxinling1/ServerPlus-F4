using System;
using System.Collections;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.Linq;
using System.Security.Cryptography;
using System.Windows.Forms;

internal static partial class Probe {
    sealed partial class Browser {
        readonly TextBox search=new TextBox();
        readonly CheckBox onlyStars=new CheckBox(),available=new CheckBox(),occupied=new CheckBox(),live=new CheckBox();
        readonly Label matches=new Label();
        readonly Button join=new Button();
        readonly HashSet<ulong> stars=new HashSet<ulong>();
        static readonly string starsFile=Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"favorites.cache");
        bool changing,descending;
        int sortColumn=-1;
        string testTarget="";
        bool TestTools(){
            seen.Clear();
            var a=new Entry{Key=0xC0000201UL<<16|27015UL,Name="测试 Alpha",Map="c1m1_hotel",Address="192.0.2.1:27015",Players="2 / 4",Ping="120 ms"};
            var b=new Entry{Key=0xC0000202UL<<16|27016UL,Name="测试 Beta",Map="c2m1_highway",Address="192.0.2.2:27016",Players="8 / 8",Ping="20 ms"};
            var c=new Entry{Key=0xC0000203UL<<16|27017UL,Name="测试 Gamma",Map="c2m1_highway",Address="192.0.2.3:27017",Players="0 / 8",Ping="9 ms"};
            UpdateRows(new List<Entry>{a,b,c},3,3,0);Finish(0);
            live.Checked=true;available.Checked=true;occupied.Checked=true;
            if(table.Rows.GetRowCount(DataGridViewElementStates.Visible)!=1 || Key(table.CurrentRow)!=a.Key)return false;
            available.Checked=occupied.Checked=false;
            search.Text="黑色狂欢节";if(table.Rows.GetRowCount(DataGridViewElementStates.Visible)!=2)return false;
            search.Text="192.0.2.1:";if(Key(table.CurrentRow)!=a.Key)return false;
            search.Text="不存在的地图";if(table.CurrentRow!=null || join.Enabled)return false;
            search.Text="aLpHa";JoinRow(table.CurrentRow);if(testTarget!="steam://connect/192.0.2.1:27015")return false;
            search.Clear();SortOnce(3);if(Key(table.Rows[0])!=c.Key || Key(table.Rows[2])!=a.Key)return false;
            Toggle(rows[a.Key]);onlyStars.Checked=true;
            if(Key(table.Rows[0])!=a.Key || !UnpackStars(PackStars(stars)).Contains(a.Key))return false;
            Toggle(rows[a.Key]);if(table.CurrentRow!=null || UnpackStars(PackStars(stars)).Any())return false;
            onlyStars.Checked=false;SortOnce(2);if(Key(table.Rows[0])!=b.Key)return false;
            table.CurrentCell=rows[a.Key].Cells[0];MoveSelected(-1);
            if(Key(table.Rows[0])!=a.Key || Key(table.CurrentRow)!=a.Key)return false;
            JoinRow(rows[40]);return testTarget=="";
        }
        Panel BrowseBar(){
            table.Columns.Add(new DataGridViewTextBoxColumn{HeaderText="收藏",Width=53,AutoSizeMode=DataGridViewAutoSizeColumnMode.None,
                SortMode=DataGridViewColumnSortMode.NotSortable,Resizable=DataGridViewTriState.False});
            table.Columns[5].DisplayIndex=0;
            table.Columns[5].DefaultCellStyle.Font=new Font(Font.FontFamily,14);
            table.Columns[5].DefaultCellStyle.Alignment=DataGridViewContentAlignment.MiddleCenter;
            table.Columns[5].DefaultCellStyle.Padding=Padding.Empty;
            table.Columns[5].HeaderCell.ToolTipText="点击星标置顶，取消后移到收藏区下方";
            for(int i=0;i<4;i++){
                table.Columns[i].SortMode=DataGridViewColumnSortMode.Programmatic;
                table.Columns[i].HeaderCell.ToolTipText="点击排序，再次点击反向。刷新时不自动重排";
            }
            var panel=new Panel{Height=53,Dock=DockStyle.Top,Width=ClientSize.Width-298,BackColor=Color.White};
            var caption=new Label{Text="搜索",AutoSize=true,Location=new Point(14,16),ForeColor=Muted};
            search.SetBounds(55,13,225,27);search.AccessibleName="搜索服务器、地图或 IP";
            search.TextChanged+=delegate{ApplyFilters();};
            var clear=new Button{Text="清空",ForeColor=Teal,FlatStyle=FlatStyle.Flat,Cursor=Cursors.Hand};
            clear.FlatAppearance.BorderSize=0;clear.SetBounds(282,10,54,32);
            clear.Click+=delegate{search.Clear();onlyStars.Checked=available.Checked=occupied.Checked=live.Checked=false;};
            panel.Controls.AddRange(new Control[]{caption,search,clear});
            int x=342;
            foreach(var box in new[]{onlyStars,available,occupied,live}){
                box.Text=box==onlyStars?"仅收藏":box==available?"隐藏满服":box==occupied?"隐藏空服":"已响应";
                box.SetBounds(x,12,90,28);box.CheckedChanged+=delegate{ApplyFilters();};panel.Controls.Add(box);x+=90;
            }
            matches.SetBounds(panel.Width-110,12,98,28);matches.Anchor=AnchorStyles.Top|AnchorStyles.Right;
            matches.ForeColor=Muted;matches.TextAlign=ContentAlignment.MiddleRight;panel.Controls.Add(matches);
            table.ColumnHeaderMouseClick+=delegate(object s,DataGridViewCellMouseEventArgs e){
                if(e.Button==MouseButtons.Left && e.ColumnIndex>=0 && e.ColumnIndex<4)SortOnce(e.ColumnIndex);
            };
            table.CellMouseClick+=delegate(object s,DataGridViewCellMouseEventArgs e){
                if(e.Button==MouseButtons.Left && e.ColumnIndex==5 && e.RowIndex>=0 && e.Clicks==1)Toggle(table.Rows[e.RowIndex]);
            };
            table.CellMouseDoubleClick+=delegate(object s,DataGridViewCellMouseEventArgs e){
                if(e.Button==MouseButtons.Left && e.RowIndex>=0 && e.ColumnIndex>=0 && e.ColumnIndex<5)JoinRow(table.Rows[e.RowIndex]);
            };
            KeyDown+=delegate(object s,KeyEventArgs e){
                if(e.Control && e.KeyCode==Keys.F){search.Focus();search.SelectAll();e.SuppressKeyPress=true;}
                else if(e.KeyCode==Keys.Escape && !interval.DroppedDown){
                    if(search.Focused && search.Text.Length!=0)search.Clear();
                    else ReturnToGame();
                    e.SuppressKeyPress=true;
                }
                else if(table.Focused && e.KeyCode==Keys.Enter){e.SuppressKeyPress=true;JoinRow(table.CurrentRow);}
                else if(table.Focused && e.KeyCode==Keys.Space && table.CurrentRow!=null){e.SuppressKeyPress=true;Toggle(table.CurrentRow);}
                else if(table.Focused && e.Alt && (e.KeyCode==Keys.Up || e.KeyCode==Keys.Down)){
                    e.SuppressKeyPress=true;MoveSelected(e.KeyCode==Keys.Up?-1:1);
                }
            };
            return panel;
        }
        static ulong Key(DataGridViewRow r){return (ulong)r.Tag;}
        bool Star(DataGridViewRow r){return stars.Contains(Key(r));}
        void DrawStar(DataGridViewRow r){
            bool yes=Star(r);
            var cell=r.Cells[5];cell.Value=yes?"★":"☆";cell.ToolTipText=yes?"取消收藏":"收藏并置顶";
            cell.Style.ForeColor=cell.Style.SelectionForeColor=yes?Color.FromArgb(183,114,0):Muted;
        }
        static byte[] PackStars(IEnumerable<ulong> set){
            return ProtectedData.Protect(set.SelectMany(x=>BitConverter.GetBytes(x)).ToArray(),null,DataProtectionScope.CurrentUser);
        }
        static IEnumerable<ulong> UnpackStars(byte[] data){
            var plain=ProtectedData.Unprotect(data,null,DataProtectionScope.CurrentUser);
            if(plain.Length%8!=0)throw new InvalidDataException();
            for(int i=0;i<plain.Length;i+=8)yield return BitConverter.ToUInt64(plain,i);
        }
        void ReadStars(){
            try{if(File.Exists(starsFile))stars.UnionWith(UnpackStars(File.ReadAllBytes(starsFile)));}
            catch(Exception){MessageBox.Show("收藏文件无法读取。请先备份 favorites.cache 再修改收藏。");}
        }
        void Toggle(DataGridViewRow r){
            ulong id=Key(r);
            if(!stars.Add(id))stars.Remove(id);
            if(!testing)try{
                string temp=starsFile+"."+Guid.NewGuid().ToString("N")+".tmp";
                File.WriteAllBytes(temp,PackStars(stars));
                if(File.Exists(starsFile))File.Replace(temp,starsFile,null);else File.Move(temp,starsFile);
            }catch(Exception){if(!stars.Add(id))stars.Remove(id);MessageBox.Show("无法保存收藏，本次更改已撤销。");return;}
            DrawStar(r);PinIfNeeded();ApplyFilters();SaveSnapshot();
        }
        static int Numeric(DataGridViewRow row,int col){
            int n;return Int32.TryParse(Convert.ToString(row.Cells[col].Value).Split(' ')[0],out n)?n:-1;
        }
        bool Match(DataGridViewRow r,string query){
            if(onlyStars.Checked && !Star(r))return false;
            if(live.Checked && (string)r.Cells[4].Value!="已响应")return false;
            if(occupied.Checked || available.Checked){
                string[] parts=Convert.ToString(r.Cells[2].Value).Split('/');
                int count,max;
                if(parts.Length!=2 || !Int32.TryParse(parts[0],out count) || !Int32.TryParse(parts[1],out max))return false;
                if((occupied.Checked && count<=0) || (available.Checked && (max<=0 || count>=max)))return false;
            }
            if(query=="")return true;
            var entry=entries[Key(r)];
            return (entry.Name+"\n"+entry.Map+"\n"+r.Cells[1].Value+"\n"+entry.Address).IndexOf(query,StringComparison.OrdinalIgnoreCase)>=0;
        }
        void ApplyFilters(){
            if(changing)return;
            string q=search.Text.Trim();int count=0;
            changing=true;
            try{
                DataGridViewRow first=null;
                foreach(DataGridViewRow r in table.Rows){
                    bool show=Match(r,q);
                    if(r.Visible!=show)r.Visible=show;
                    if(show){count++;if(first==null)first=r;}
                }
                if(first==null)table.CurrentCell=null;
                else if(table.CurrentRow==null || !table.CurrentRow.Visible)table.CurrentCell=first.Cells[0];
                matches.Text=count==0?"无匹配":count+" / "+rows.Count;
            }finally{changing=false;}
            ShowDetails();
        }
        class Rank:IComparer {
            readonly Dictionary<ulong,int> positions=new Dictionary<ulong,int>();
            public Rank(IEnumerable<DataGridViewRow> ordered){
                foreach(var r in ordered)positions[Key(r)]=positions.Count;
            }
            public int Compare(object a,object b){return positions[Key((DataGridViewRow)a)].CompareTo(positions[Key((DataGridViewRow)b)]);}
        }
        IEnumerable<DataGridViewRow> CurrentOrder(){return table.Rows.Cast<DataGridViewRow>();}
        void Reorder(IEnumerable<DataGridViewRow> ordered,bool follow){
            var selected=table.CurrentRow;
            var comparer=new Rank(ordered);
            int top=table.FirstDisplayedScrollingRowIndex;
            changing=true;
            try{
                table.Sort(comparer);
                if(selected!=null && selected.Visible)table.CurrentCell=selected.Cells[0];
                if(!follow && top>=0 && table.Rows[top].Visible)table.FirstDisplayedScrollingRowIndex=top;
                if(!follow && top<0 && table.Rows.Count>0 && table.Rows[0].Visible)table.FirstDisplayedScrollingRowIndex=0;
            }finally{changing=false;}
            ApplyFilters();
        }
        void PinIfNeeded(){
            bool past=false;
            foreach(var row in CurrentOrder()){
                if(!Star(row))past=true;
                else if(past){Reorder(CurrentOrder().OrderByDescending(Star),false);return;}
            }
        }
        void SortOnce(int col){
            descending=sortColumn==col?!descending:col==2;
            sortColumn=col;
            for(int i=0;i<4;i++)table.Columns[i].HeaderCell.SortGlyphDirection=i!=col?SortOrder.None:descending?SortOrder.Descending:SortOrder.Ascending;
            var order=CurrentOrder().OrderByDescending(Star);
            if(col>=2)Reorder(order.ThenBy(r=>Numeric(r,col)<0).ThenBy(r=>Numeric(r,col)*(descending?-1:1)),false);
            else{
                Func<DataGridViewRow,string> field=r=>Convert.ToString(r.Cells[col].Value);
                Reorder(descending?order.ThenByDescending(field,StringComparer.CurrentCultureIgnoreCase):order.ThenBy(field,StringComparer.CurrentCultureIgnoreCase),false);
            }
            SaveSnapshot();
        }
        void MoveSelected(int step){
            var selected=table.CurrentRow;if(selected==null)return;
            var list=CurrentOrder().ToList();int current=selected.Index,i=current+step;
            while(i>=0 && i<list.Count && !list[i].Visible)i+=step;
            if(i<0 || i>=list.Count || Star(list[i])!=Star(selected))return;
            list[current]=list[i];list[i]=selected;
            if(sortColumn>=0)table.Columns[sortColumn].HeaderCell.SortGlyphDirection=SortOrder.None;
            sortColumn=-1;Reorder(list,true);SaveSnapshot();
        }
        static string ConnectTarget(DataGridViewRow r){
            if(r==null || r.Tag==null || !r.Visible || (string)r.Cells[4].Value!="已响应")return "";
            ulong key=Key(r);uint ip=(uint)(key>>16);int port=(int)(key&65535);
            if(ip==0 || port==0 || key>>48!=0)return "";
            return String.Format(System.Globalization.CultureInfo.InvariantCulture,
                "steam://connect/{0}.{1}.{2}.{3}:{4}",ip>>24,(ip>>16)&255,(ip>>8)&255,ip&255,port);
        }
        void JoinRow(DataGridViewRow row){
            string target=ConnectTarget(row);
            if(testing){testTarget=target;return;}
            if(target==""){status.Text="这台服务器尚未响应，请刷新状态后重试。";return;}
            try{
                Process.Start(new ProcessStartInfo(target){UseShellExecute=true});
                status.Text="已向 Steam 发送加入请求，连接结果请在游戏中查看。";
            }catch(System.ComponentModel.Win32Exception){status.Text="无法调用 Steam，请确认 Steam 已安装并登录。";}
        }
    }
}
