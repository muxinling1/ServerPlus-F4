using System;
using System.IO;
using System.Windows.Forms;
using System.Drawing;
using System.Collections.Generic;
using System.Text;
using System.Threading;

internal static partial class Probe {
    sealed partial class Browser {
        readonly PictureBox art=new PictureBox{BackColor=Ink,SizeMode=PictureBoxSizeMode.Zoom};
        readonly Label placeholder=new Label{Text="暂无封面",TextAlign=ContentAlignment.MiddleCenter,ForeColor=Color.White,BackColor=Ink,Dock=DockStyle.Fill};
        readonly Label directory=new Label();
        readonly System.Windows.Forms.Timer delay=new System.Windows.Forms.Timer{Interval=350};
        readonly Dictionary<string,Image> images=new Dictionary<string,Image>();
        string activeCover;
        void LoadDirectory(){
            ThreadPool.QueueUserWorkItem(delegate{
                try{
                    var index=MapCatalog.ParseDirectory(Encoding.UTF8.GetString(MapCatalog.GetPublic(MapCatalog.Guide)));
                    if(index.Count<40)throw new InvalidDataException();
                    Post(delegate{
                        catalog.remote=index;
                        directory.Text="社区目录  ·  "+index.Count+" 个地图代码";
                        foreach(var p in rows)p.Value.Cells[1].Value=catalog.Lookup(rawMaps[p.Key]).Label;
                        ApplyFilters();
                    });
                }catch(Exception){Post(delegate{directory.Text="社区目录暂不可用 · 本地识别";});}
            });
        }
        void ShowCover(MapInfo map){
            string key=map.Code!=""?map.Code:map.Cover;
            if(key==activeCover)return;
            delay.Stop();activeCover=key;art.Image=null;placeholder.Visible=true;placeholder.Text="暂无封面";
            if(key=="")return;
            Image cached;
            if(images.TryGetValue(key,out cached)){art.Image=cached;placeholder.Visible=false;return;}
            if(map.Code!=""){
                byte[] bytes;
                if(catalog.textures.TryGetValue(map.Code,out bytes))SetCover(key,DecodeVtf(bytes));
            }else{placeholder.Text="正在读取封面…";delay.Start();}
        }
        void SetCover(string key,Image image){
            if(image!=null){
                if(images.Count>=40){
                    foreach(var old in images.Values)old.Dispose();
                    images.Clear();
                }
                images[key]=image;
            }
            art.Image=image;placeholder.Visible=image==null;placeholder.Text="暂无封面";
        }
        void FetchCover(){
            delay.Stop();
            string key=activeCover;
            ThreadPool.QueueUserWorkItem(delegate{
                Bitmap result=null;
                try{
                    using(var data=new MemoryStream(MapCatalog.GetPublic(key)))
                    using(var img=Image.FromStream(data,false,true)){
                        if(img.Width<=4096 && img.Height<=4096){
                            double scale=Math.Min(512.0/img.Width,256.0/img.Height);
                            result=new Bitmap(img,Math.Max(1,(int)(img.Width*scale)),Math.Max(1,(int)(img.Height*scale)));
                        }
                    }
                }catch(Exception){}
                Post(delegate{if(activeCover==key)SetCover(key,result);else if(result!=null)result.Dispose();});
            });
        }
        static Color RGB(int x){return Color.FromArgb((x>>11)*255/31,((x>>5)&63)*255/63,(x&31)*255/31);}
        static Color Mix(Color a,Color b,int x,int y){
            return Color.FromArgb((a.R*x+b.R*y)/(x+y),(a.G*x+b.G*y)/(x+y),(a.B*x+b.B*y)/(x+y));
        }
        // VTF 7.x single-frame map previews. Mip levels run from smallest to largest.
        internal static Bitmap DecodeVtf(byte[] b){
            if(b.Length<80 || BitConverter.ToUInt32(b,0)!=0x00465456 || BitConverter.ToUInt16(b,24)!=1)return null;
            int w=BitConverter.ToUInt16(b,16),h=BitConverter.ToUInt16(b,18),fmt=BitConverter.ToInt32(b,52);
            if(w<4||h<4||w>512||h>512||w%4!=0||h%4!=0||(fmt!=13&&fmt!=15&&fmt!=12))return null;
            int step=fmt==13?8:16;
            int pos=b.Length-(fmt==12?w*h*4:w*h/16*step);
            if(pos<64)return null;
            var bitmap=new Bitmap(w,h);
            if(fmt==12){
                for(int y=0;y<h;y++)for(int x=0;x<w;x++,pos+=4)bitmap.SetPixel(x,y,Color.FromArgb(b[pos+2],b[pos+1],b[pos]));
                return bitmap;
            }
            Color[] palette=new Color[4];
            for(int y=0;y<h;y+=4)for(int x=0;x<w;x+=4,pos+=step){
                int p=pos+step-8;
                int a=BitConverter.ToUInt16(b,p),c=BitConverter.ToUInt16(b,p+2);
                palette[0]=RGB(a);palette[1]=RGB(c);
                bool four=fmt==15||a>c;
                palette[2]=Mix(palette[0],palette[1],four?2:1,1);
                palette[3]=four?Mix(palette[0],palette[1],1,2):Color.Black;
                uint bits=BitConverter.ToUInt32(b,p+4);
                for(int i=0;i<16;i++,bits>>=2)bitmap.SetPixel(x+i%4,y+i/4,palette[bits&3]);
            }
            return bitmap;
        }
    }
}
