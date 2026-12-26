using System;
using System.Collections.Generic;
using System.IO;
using System.Net;
using System.Text;
using System.Text.RegularExpressions;

internal sealed partial class MapCatalog {
    internal const string Guide="https://steamcommunity.com/sharedfiles/filedetails/?id=2822676401&l=english";
    internal const string ChineseDirectory="https://zhrradiant.com/tools/map-list";
    internal const string CodeTable="https://gist.githubusercontent.com/zombie110year/18476a847f87b88b399756e75ca29d56/raw/mapnames.toml";
    internal readonly Dictionary<string,byte[]> textures=new Dictionary<string,byte[]>(StringComparer.OrdinalIgnoreCase);
    internal volatile Dictionary<string,MapInfo> remote=Fallback();
    static Dictionary<string,MapInfo> Fallback(){
        var index=new Dictionary<string,MapInfo>(StringComparer.OrdinalIgnoreCase);
        foreach(string code in "ps01_lowwater_hp19 ps02_underworks ps03_backwater lw04_lastcrossing".Split(' '))
            index[code]=new MapInfo{MapCode=code,Title="3 号泵站",Source="Steam 创意工坊",Url="https://steamcommunity.com/sharedfiles/filedetails/?id=3855526407"};
        for(int i=1;i<=4;i++){
            string code="bioshockrapturelevel"+i+"final";
            index[code]=new MapInfo{MapCode=code,Title="销魂城 Rapture",Source="Steam 创意工坊",Url="https://steamcommunity.com/sharedfiles/filedetails/?id=3802601062"};
        }
        return index;
    }
    internal static byte[] GetPublic(string url){
        if(url!=Guide && url!=ChineseDirectory && url!=CodeTable &&
           !Regex.IsMatch(url,@"^https://(?:images\.steamusercontent\.com/ugc/\d+/[a-fA-F0-9]+/|www\.gamemaps\.com/details/\d{1,20})$"))
            throw new InvalidDataException();
        // Only the fixed guide and validated HTTPS image paths reach this process.
        var start=new System.Diagnostics.ProcessStartInfo{
            FileName=Path.Combine(Environment.Is64BitOperatingSystem && !Environment.Is64BitProcess ? Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.Windows),"Sysnative") : Environment.SystemDirectory,"curl.exe"),
            Arguments="-q --silent --fail --proto =https --connect-timeout 7 --max-time 25 --max-filesize 8388608 --url \""+url+"\"",
            CreateNoWindow=true,UseShellExecute=false,RedirectStandardOutput=true
        };
        using(var process=System.Diagnostics.Process.Start(start))
        using(var stream=process.StandardOutput.BaseStream)
        using(var data=new MemoryStream()){
            byte[] buf=new byte[16384];int n;
            while((n=stream.Read(buf,0,buf.Length))>0){
                if(data.Length+n>8388608)throw new InvalidDataException();
                data.Write(buf,0,n);
            }
            if(!process.WaitForExit(2000) || process.ExitCode!=0)throw new IOException("Steam request failed");
            return data.ToArray();
        }
    }
    internal static Dictionary<string,MapInfo> ParseDirectory(string html){
        var index=Fallback();
        var conflicts=new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        var seen=new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        foreach(string section in html.Split(new[]{"<div class=\"bb_h1\">"},StringSplitOptions.None)){
            int end=section.IndexOf("</div>",StringComparison.Ordinal);
            if(end<1 || end>160)continue;
            string title=WebUtility.HtmlDecode(Regex.Replace(section.Substring(0,end),"<[^>]+>","")).Trim();
            if(title.Length==0 || title.Length>90)continue;
            Match block=Regex.Match(section,"<div class=\"bb_code\">(.*?)</div>",RegexOptions.Singleline);
            if(!block.Success || block.Index>18000)continue;
            string header=section.Substring(0,block.Index);
            Match gm=Regex.Match(header,@"www\.gamemaps\.com(?:%2F|/)details(?:%2F|/)(\d+)",RegexOptions.IgnoreCase);
            var steam=Regex.Matches(header,"href=\"https://steamcommunity.com/(?:workshop|sharedfiles)/filedetails/\\?id=(\\d+)\"");
            string image=Regex.Match(header,@"https://images\.steamusercontent\.com/ugc/\d+/[a-fA-F0-9]+/").Value;
            bool parts=Regex.IsMatch(header,@"subscribe to all|workshop part|workshop #",RegexOptions.IgnoreCase);
            string url="",source="社区目录 · 版本待确认";
            if(gm.Success){
                url="https://www.gamemaps.com/details/"+gm.Groups[1].Value;source="GameMaps · 社区目录";
            }else if(steam.Count==1 && !parts){
                url="https://steamcommunity.com/sharedfiles/filedetails/?id="+steam[0].Groups[1].Value;source="创意工坊 · 社区目录";
            }else if(steam.Count>0){
                url=Guide;source=parts?"多分包 · 请查看完整合集":"多个版本 · 请核对";
            }
            // Index artwork by links in the same section, never by a guessed title.
            if(image!=""){
                var links=new List<string>();
                if(gm.Success)links.Add(url);
                if(steam.Count>0)links.Add("https://steamcommunity.com/sharedfiles/filedetails/?id="+steam[0].Groups[1].Value);
                foreach(string link in links){
                    string key="@url:"+link;
                    MapInfo priorImage;
                    if(index.TryGetValue(key,out priorImage) && priorImage.Cover!=image)conflicts.Add(key);
                    else index[key]=new MapInfo{Url=link,Cover=image};
                }
            }
            var ordered=new List<string>();
            foreach(string line in Regex.Split(block.Groups[1].Value,@"\r?\n|<br\s*/?>")){
                string code=WebUtility.HtmlDecode(line).Trim();
                if(!Regex.IsMatch(code,@"^[a-zA-Z0-9_][a-zA-Z0-9_.\- ]{2,90}$"))continue;
                ordered.Add(code);
                MapInfo prior;
                if(!seen.Add(code)){
                    if(!index.TryGetValue(code,out prior)||prior.Url!=url || prior.Cover!=image)conflicts.Add(code);
                    continue;
                }
                string display=title;
                string target=url,origin=source;
                if(index.TryGetValue(code,out prior)){display=prior.Title;target=prior.Url;origin=prior.Source;}
                index[code]=new MapInfo{MapCode=code,Title=display,EnglishName=prior==null?"":prior.EnglishName,Url=target,Source=origin,Cover=image};
            }
            if(ordered.Count>=2 && ordered.Count<=32 && url!="" && url!=Guide){
                for(int i=0;i<ordered.Count;i++){
                    string key="@chapter:"+Alias(title)+"["+(i+1)+"/"+ordered.Count+"]";
                    MapInfo prior;
                    if(index.TryGetValue(key,out prior) && (prior.MapCode!=ordered[i] || prior.Url!=url))
                        conflicts.Add(key);
                    else index[key]=new MapInfo{Title=title+" ["+(i+1)+"/"+ordered.Count+"]",MapCode=ordered[i],Url=url,Source=source,Cover=image};
                }
            }
        }
        foreach(var code in conflicts)index.Remove(code);
        foreach(string key in new List<string>(index.Keys)){
            var item=index[key];
            if(key.StartsWith("@chapter:") && (!index.ContainsKey(item.MapCode) || library.ContainsKey(item.MapCode)))index.Remove(key);
        }
        return index;
    }
}
