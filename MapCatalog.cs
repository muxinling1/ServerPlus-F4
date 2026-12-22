using System;
using System.IO;
using System.Text;
using System.Text.RegularExpressions;
using System.Collections.Generic;

internal sealed class MapInfo {
    public string MapCode="", Title, Chapter="", Author="", Source="", Url="", Cover="", Code="";
    public string EnglishName="";
    public string Label { get { return Title+(Chapter==""?"":" · "+Chapter); } }
}
internal sealed partial class MapCatalog {
    readonly HashSet<string> installed=new HashSet<string>(StringComparer.OrdinalIgnoreCase);
    public string InstallLabel(string raw,MapInfo item){
        if(item.Source=="游戏自带")return "游戏自带";
        var code=Regex.Replace(raw.Trim(),@"^maps[\\/]|\.bsp$","",RegexOptions.IgnoreCase);
        if(item.MapCode!="")code=item.MapCode;
        if(installed.Contains(code))return "本地已找到地图";
        if(item.Code!="")return "有战役文件 · 地图未确认";
        return Regex.IsMatch(code,@"^[a-zA-Z0-9_\-]+$")?"本地未找到地图":"安装状态未知";
    }
    readonly Dictionary<string,MapInfo> maps=new Dictionary<string,MapInfo>(StringComparer.OrdinalIgnoreCase);
    readonly Dictionary<string,string> words=new Dictionary<string,string>(StringComparer.OrdinalIgnoreCase);
    readonly Dictionary<string,string> englishWords=new Dictionary<string,string>(StringComparer.OrdinalIgnoreCase);
    readonly Dictionary<string,KeyValuePair<string,string>> officialNames=new Dictionary<string,KeyValuePair<string,string>>(StringComparer.OrdinalIgnoreCase);
    readonly HashSet<string> ambiguous=new HashSet<string>(StringComparer.OrdinalIgnoreCase);
    readonly Dictionary<string,MapInfo> numbered=new Dictionary<string,MapInfo>(StringComparer.OrdinalIgnoreCase);
    public int OfficialCount, LocalCount, Skipped;
    public MapCatalog(string game){
        string root=Path.Combine(game,"left4dead2");
        string loose=Path.Combine(root,"maps");
        if(Directory.Exists(loose))foreach(string f in Directory.GetFiles(loose,"*.bsp"))installed.Add(Path.GetFileNameWithoutExtension(f));
        ReadPack(Path.Combine(root,"pak01_dir.vpk"),true);
        foreach(string dlc in new[]{"left4dead2_dlc1","left4dead2_dlc2","left4dead2_dlc3"})
            ReadPack(Path.Combine(game,dlc,"pak01_dir.vpk"),true);
        try { Localize(File.ReadAllText(Path.Combine(game,@"update\resource\l4d360ui_tu_schinese.txt")),words); }
        catch(IOException){ Skipped++; }
        ReadPack(Path.Combine(game,@"update\pak01_dir.vpk"),true);
        try { Localize(File.ReadAllText(Path.Combine(game,@"update\resource\l4d360ui_tu_english.txt")),englishWords); }
        catch(IOException){}
        foreach(var entry in officialNames){
            string title=Translate(entry.Value.Key,englishWords);
            string chapter=ChapterName(Translate(entry.Value.Value,englishWords));
            maps[entry.Key].EnglishName=title==""?chapter:chapter=="" || String.Equals(title,chapter,StringComparison.OrdinalIgnoreCase)?title:title+" - "+chapter;
        }
        officialNames.Clear();
        foreach(string dir in new[]{Path.Combine(root,"addons"),Path.Combine(root,@"addons\workshop")}){
            if(!Directory.Exists(dir))continue;
            try {foreach(string file in Directory.GetFiles(dir,"*.vpk"))ReadPack(file,false);}
            catch(UnauthorizedAccessException){Skipped++;}
        }
        var totals=new Dictionary<string,int>();
        foreach(var m in maps.Values)if(m.Source=="游戏自带"){
            OfficialCount++;
            int count;totals.TryGetValue(m.Title,out count);totals[m.Title]=count+1;
        }else LocalCount++;
        foreach(var item in maps){
            var m=item.Value;
            if(m.Source!="游戏自带")continue;
            var part=Regex.Match(item.Key,@"^c\d+m(\d+)_",RegexOptions.IgnoreCase);
            if(part.Success)numbered[m.Title+"["+part.Groups[1].Value+"/"+totals[m.Title]+"]"]=m;
            if(m.Chapter!="")numbered[m.Title+"["+m.Chapter+"]"]=m;
        }
    }
    static void Localize(string text,Dictionary<string,string> locale){
        foreach(Match m in Regex.Matches(text,"\"(L4D360UI_(?:CampaignName|LevelName_COOP)_C[0-9M]+)\"\\s*\"([^\"]+)\"",RegexOptions.IgnoreCase))
            locale["#"+m.Groups[1].Value]=m.Groups[2].Value;
    }
    static string Field(string text,string key){
        return Regex.Match(text,"\""+key+"\"\\s*\"([^\"\\r\\n]*)\"",RegexOptions.IgnoreCase).Groups[1].Value.Trim();
    }
    static string Translate(string key,Dictionary<string,string> locale){
        string value;
        return locale.TryGetValue(key,out value)?value:(key.StartsWith("#")?"":key);
    }
    static string ChapterName(string name){return Regex.Replace(name,@"^\d+\s*[:：]\s*","");}
    static string SafeUrl(string url){
        Match m=Regex.Match(url,@"^https?://steamcommunity\.com/(?:sharedfiles|workshop)/filedetails/?\?id=([0-9]{1,20})$",RegexOptions.IgnoreCase);
        if(m.Success)return "https://steamcommunity.com/sharedfiles/filedetails/?id="+m.Groups[1].Value;
        m=Regex.Match(url,@"^https?://(?:www\.)?gamemaps\.com/details/([0-9]{1,12})/?$",RegexOptions.IgnoreCase);
        return m.Success?"https://www.gamemaps.com/details/"+m.Groups[1].Value:"";
    }
    void Mission(string text,bool official){
        text=Regex.Replace(text,@"(?m)^[ \t]*//[^\r\n]*","");
        string titleKey=Field(text,"DisplayTitle"),title=Translate(titleKey,words),author=Field(text,"Author");
        if(title=="")return;
        string url=official?"":SafeUrl(Field(text,"Website"));
        var visited=new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        foreach(Match block in Regex.Matches(text,@"\{([^{}]+)\}")){
            string body=block.Groups[1].Value, code=Field(body,"Map");
            if(code=="" || !visited.Add(code))continue;
            string chapterKey=Field(body,"DisplayName"),chapter=ChapterName(Translate(chapterKey,words));
            MapInfo old;
            if(!official && maps.TryGetValue(code,out old)){
                if(old.Source=="游戏自带")continue;
                if(old.Title!=title || old.Url!=url)ambiguous.Add(code);
                continue;
            }
            string image=Regex.Replace(Field(body,"Image"),@"^maps[\\/]","",RegexOptions.IgnoreCase);
            maps[code]=new MapInfo{MapCode=code,Title=title,Chapter=chapter,Author=author,Url=url,Code=image==""?code:image,
                Source=official?"游戏自带":url==""?"本地 VPK · 未提供可用链接":url.Contains("steamcommunity")?"Steam 创意工坊":"GameMaps"};
            if(official)officialNames[code]=new KeyValuePair<string,string>(titleKey,chapterKey);
        }
    }
    public MapInfo Lookup(string raw){
        string code=Regex.Replace((raw??"").Trim(),@"^maps[\\/]|\.bsp$","",RegexOptions.IgnoreCase);
        MapInfo info;
        if(ambiguous.Contains(code))return new MapInfo{Title=code,Source="本地多个附件重名，来源待确认"};
        var progress=Alias(code).Replace("寂静时分[","静寂时分[");
        if(numbered.TryGetValue(progress,out info))return info;
        info=LibraryLookup(code,progress);
        if(info!=null)return info;
        if(maps.TryGetValue(code,out info))return info;
        // The 32-byte Steam map field can hold only 31 UTF-8 bytes before its terminator.
        if(code=="异世界之旅 mysterious worl" || Regex.IsMatch(code,@"^(异世界之旅( mysterious world tour)?|mysterious world tour)(\s*\[\d+/\d+\])?$",RegexOptions.IgnoreCase))
            return new MapInfo{Title="异世界之旅",EnglishName="Mysterious World Tour",Author="牛肉面、烈锋",Source="创意工坊 · 按标题匹配",Url="https://steamcommunity.com/sharedfiles/filedetails/?id=2627011708"};
        if(!code.StartsWith("@") && remote.TryGetValue(code,out info))return info;
        if(progress.EndsWith("]") && remote.TryGetValue("@chapter:"+progress,out info)){
            if(ambiguous.Contains(info.MapCode))return new MapInfo{Title=code,Source="本地多个附件重名，来源待确认"};
            MapInfo local;
            return maps.TryGetValue(info.MapCode,out local)?local:info;
        }
        return new MapInfo{Title=code==""?"未知地图":code,Source="未找到对应附件"};
    }
    static string Token(BinaryReader reader){
        var bytes=new List<byte>();
        byte b;
        while((b=reader.ReadByte())!=0){if(bytes.Count>=1024)throw new InvalidDataException();bytes.Add(b);}
        return Encoding.UTF8.GetString(bytes.ToArray());
    }
    // Read only the VPK directory and matching mission/localization text, never extract assets.
    void ReadPack(string file,bool official){
        try {
            using(var input=new BinaryReader(File.Open(file,FileMode.Open,FileAccess.Read,FileShare.ReadWrite))){
                if(input.ReadUInt32()!=0x55aa1234)return;
                uint version=input.ReadUInt32(),size=input.ReadUInt32();
                if((version!=1 && version!=2)||size>32*1024*1024)return;
                if(version==2)input.BaseStream.Position=28;
                long dataStart=input.BaseStream.Position+size;
                using(var tree=new BinaryReader(new MemoryStream(input.ReadBytes((int)size)))){
                    string ext,dir,name;
                    while((ext=Token(tree))!="")while((dir=Token(tree))!="")while((name=Token(tree))!=""){
                        tree.ReadUInt32();
                        int pre=tree.ReadUInt16(),index=tree.ReadUInt16();
                        long offset=tree.ReadUInt32(),length=tree.ReadUInt32();
                        if(tree.ReadUInt16()!=65535)throw new InvalidDataException();
                        string path=(dir+"/"+name+"."+ext).ToLowerInvariant();
                        if(path.StartsWith("maps/") && path.EndsWith(".bsp"))installed.Add(name);
                        var locale=!official?null:path=="resource/l4d360ui_schinese.txt"?words:path=="resource/l4d360ui_english.txt"?englishWords:null;
                        bool cover=path.StartsWith("materials/vgui/maps/") && path.EndsWith(".vtf") && length<=524288;
                        if(!cover && locale==null && !(official?Regex.IsMatch(path,@"^missions/campaign\d+\.txt$"):dir.Equals("missions",StringComparison.OrdinalIgnoreCase)&&ext.Equals("txt",StringComparison.OrdinalIgnoreCase))){
                            tree.BaseStream.Position+=pre;continue;
                        }
                        if(length>2097152)throw new InvalidDataException();
                        var bytes=new byte[pre+(int)length];
                        if(tree.Read(bytes,0,pre)!=pre)throw new EndOfStreamException();
                        if(length>0){
                            string src=index==32767?file:Regex.Replace(file,@"_dir\.vpk$","_"+index.ToString("000")+".vpk",RegexOptions.IgnoreCase);
                            using(var part=new BinaryReader(File.Open(src,FileMode.Open,FileAccess.Read,FileShare.ReadWrite))){
                                part.BaseStream.Position=offset+(index==32767?dataStart:0);
                                if(part.Read(bytes,pre,(int)length)!=length)throw new EndOfStreamException();
                            }
                        }
                        if(cover){
                            if(official || !textures.ContainsKey(name))textures[name]=bytes;
                            continue;
                        }
                        using(var reader=new StreamReader(new MemoryStream(bytes),Encoding.UTF8,true)){
                            if(locale!=null)Localize(reader.ReadToEnd(),locale);else Mission(reader.ReadToEnd(),official);
                        }
                    }
                }
            }
        }catch(IOException){Skipped++;}catch(InvalidDataException){Skipped++;}catch(UnauthorizedAccessException){Skipped++;}
    }
}
