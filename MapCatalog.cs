using System;
using System.IO;
using System.Text;
using System.Text.RegularExpressions;
using System.Collections.Generic;

internal sealed class MapInfo {
    public bool ConflictingVersion;
    public string MapCode="", Title, Chapter="", Author="", Source="", Url="", Cover="", Code="";
    public string EnglishName="";
    public MapInfo Copy(){return (MapInfo)MemberwiseClone();}
    public string Label { get { return Title+(Chapter==""?"":" · "+Chapter); } }
}
internal enum MapAvailability { Unknown, Installed, Missing }
internal sealed partial class MapCatalog {
    sealed class MapFile {
        public FileInfo Source;
        public long Length;
    }
    readonly Dictionary<string,MapFile> installed=new Dictionary<string,MapFile>(StringComparer.OrdinalIgnoreCase);
    // On Windows, a linked VPK may have a zero-length directory entry.
    static long FileLength(FileInfo file){
        if((file.Attributes & FileAttributes.ReparsePoint)==0)return file.Length;
        using(var stream=File.OpenRead(file.FullName))return stream.Length;
    }
    readonly Dictionary<string,DateTime> directories=new Dictionary<string,DateTime>();
    readonly HashSet<string> ambiguousTitles=new HashSet<string>(StringComparer.OrdinalIgnoreCase);
    static string MapCode(string raw){
        return Regex.Replace((raw??"").Trim(),@"^maps[\\/]|\.bsp$","",RegexOptions.IgnoreCase);
    }
    public MapAvailability Availability(string raw,MapInfo item){
        string input=MapCode(raw);
        if(input=="" || input.Contains("\uFFFD") || item.ConflictingVersion || ambiguousTitles.Contains(Alias(input)))
            return MapAvailability.Unknown;
        string code=item.MapCode;
        if(code=="" && installed.ContainsKey(input))code=input;
        if(code=="" || ambiguous.Contains(code) || (item.MapCode=="" && Encoding.UTF8.GetByteCount(input)>=31))
            return MapAvailability.Unknown;
        MapFile source;
        if(installed.TryGetValue(code,out source)){
            try{
                var current=new FileInfo(source.Source.FullName);
                if(!current.Exists)return MapAvailability.Missing;
                if(current.LastWriteTimeUtc!=source.Source.LastWriteTimeUtc || FileLength(current)!=source.Length)
                    return MapAvailability.Unknown;
                return MapAvailability.Installed;
            }catch(IOException){return MapAvailability.Unknown;}
            catch(UnauthorizedAccessException){return MapAvailability.Unknown;}
        }
        return Skipped==0?MapAvailability.Missing:MapAvailability.Unknown;
    }
    internal static string InstallLabel(MapAvailability status,MapInfo item){
        if(status==MapAvailability.Installed)return item.Source=="游戏自带"?"游戏自带":"本地已找到地图";
        return status==MapAvailability.Missing?"本地未找到地图":"安装状态未知";
    }
    readonly Dictionary<string,MapInfo> maps=new Dictionary<string,MapInfo>(StringComparer.OrdinalIgnoreCase);
    readonly Dictionary<string,string> words=new Dictionary<string,string>(StringComparer.OrdinalIgnoreCase);
    readonly Dictionary<string,string> englishWords=new Dictionary<string,string>(StringComparer.OrdinalIgnoreCase);
    readonly Dictionary<string,KeyValuePair<string,string>> officialNames=new Dictionary<string,KeyValuePair<string,string>>(StringComparer.OrdinalIgnoreCase);
    readonly HashSet<string> ambiguous=new HashSet<string>(StringComparer.OrdinalIgnoreCase);
    readonly Dictionary<string,MapInfo> numbered=new Dictionary<string,MapInfo>(StringComparer.OrdinalIgnoreCase);
    public int OfficialCount, LocalCount, Skipped;
    public bool FilesChanged(){
        foreach(var dir in directories)if(Directory.GetLastWriteTimeUtc(dir.Key)!=dir.Value)return true;
        return false;
    }
    public MapCatalog(string game){
        string root=Path.Combine(game,"left4dead2");
        foreach(string folder in new[]{"left4dead2","left4dead2_dlc1","left4dead2_dlc2","left4dead2_dlc3","update"}){
            string loose=Path.Combine(game,folder,"maps");
            directories[loose]=Directory.GetLastWriteTimeUtc(loose);
            try{
                if(Directory.Exists(loose))foreach(string f in Directory.GetFiles(loose,"*.bsp")){
                    var file=new FileInfo(f);
                    long length=FileLength(file);
                    if(length>0)installed[Path.GetFileNameWithoutExtension(f)]=new MapFile{Source=file,Length=length};
                }
            }catch(IOException){Skipped++;}catch(UnauthorizedAccessException){Skipped++;}
        }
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
        foreach(string dir in new[]{Path.Combine(root,"addons"),Path.Combine(root,@"addons\workshop")}){
            directories[dir]=Directory.GetLastWriteTimeUtc(dir);
            if(!Directory.Exists(dir))continue;
            try {foreach(string file in Directory.GetFiles(dir,"*.vpk"))ReadPack(file,false);}
            catch(IOException){Skipped++;}catch(UnauthorizedAccessException){Skipped++;}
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
            var keys=officialNames[item.Key];
            string english=Translate(keys.Key,englishWords);
            string chapter=ChapterName(Translate(keys.Value,englishWords));
            if(part.Success){
                string suffix="["+part.Groups[1].Value+"/"+totals[m.Title]+"]";
                AddChapter(m.Title+suffix,m);
                if(english!="")AddChapter(english+suffix,m);
            }
            if(m.Chapter!="")AddChapter(m.Title+"["+m.Chapter+"]",m);
            if(english!="" && chapter!="")AddChapter(english+"["+chapter+"]",m);
        }
        officialNames.Clear();
    }
    void AddChapter(string label,MapInfo item){
        string key=Alias(label);
        MapInfo previous;
        if(numbered.TryGetValue(key,out previous) && previous.MapCode!=item.MapCode)ambiguousTitles.Add(key);
        else numbered[key]=item;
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
            if(!official && title=="洞穴之旅7下" && author=="牛肉饭")
                maps[code].EnglishName="Cave Journey 7 (Part 2) - Heavenly Tomb";
            if(official)officialNames[code]=new KeyValuePair<string,string>(titleKey,chapterKey);
        }
        if(!official)IndexLocalChapters(text,title);
    }
    void IndexLocalChapters(string text,string title){
        // Coop chapter numbers can differ from the suffix of the BSP filename.
        var coop=Regex.Match(text,@"(?i)""coop""\s*\{((?:[^{}]|\{[^{}]*\})*)\}");
        if(!coop.Success)return;
        var chapters=Regex.Matches(coop.Groups[1].Value, @"""(\d+)""\s*\{([^{}]*)\}");
        var ordered=new List<MapInfo>();
        foreach(Match chapter in chapters){
            MapInfo item;
            string code=Field(chapter.Groups[2].Value,"Map");
            if(chapter.Groups[1].Value!=(ordered.Count+1).ToString() || !maps.TryGetValue(code,out item) ||
                item.Title!=title || ordered.Contains(item))return;
            ordered.Add(item);
        }
        for(int i=0;i<ordered.Count;i++){
            var item=ordered[i];
            AddChapter(title+"["+(i+1)+"/"+ordered.Count+"]",item);
            if(item.Chapter!="")AddChapter(title+"["+item.Chapter+"]",item);
        }
    }
    public MapInfo LookupGroup(string raw,string campaign,string title,int chapter){
        var map=Lookup(raw);
        if(String.IsNullOrWhiteSpace(campaign) || String.IsNullOrWhiteSpace(title) ||
           title.StartsWith("#") || title=="[redacted]" || chapter<0 || chapter>999 || map.ConflictingVersion ||
           map.Source=="游戏自带" || map.Source.Contains("重名"))return map;
        var input=MapCode(raw);
        var progress=Regex.Match(Alias(input),@"\[(\d{1,3})/(\d{1,3})\]$");
        if(progress.Success){
            int part=int.Parse(progress.Groups[1].Value),total=int.Parse(progress.Groups[2].Value);
            if(part<1 || part>total || chapter>0 && part!=chapter)return map;
        }
        var version=Regex.Match(input,@"\d+\.\d+");
        var nativeVersion=Regex.Match(title,@"\d+\.\d+");
        if(version.Success && nativeVersion.Success && version.Value!=nativeVersion.Value)return map;
        if(input.Contains("\uFFFD")){
            var prefix=input.Split('[','\uFFFD')[0].TrimEnd();
            if(prefix=="" || !title.StartsWith(prefix,StringComparison.OrdinalIgnoreCase))return map;
        }
        // The two Zengcheng releases share the same chapter count. Require the
        // live mission identifier and version as well as the exact chapter.
        if(campaign.Equals("Zengchengre",StringComparison.OrdinalIgnoreCase) &&
           Alias(title)=="广州增城Lv8.06" && chapter>=1 && chapter<=5 &&
           Alias(input)=="广州增城重置版["+chapter+"/5]")
            map=Lookup("zc1_m"+chapter);
        MapInfo groupMatch;
        if(map.Source=="未找到对应附件" && chapter>0 &&
           online.TryGetValue("@group:"+campaign+":"+chapter,out groupMatch) &&
           (!progress.Success || groupMatch.Title.EndsWith("["+chapter+"/"+progress.Groups[2].Value+"]")) &&
           SameVersion(title,groupMatch.Title) && !ambiguous.Contains(groupMatch.MapCode)){
            if(input=="" || input.Contains("\uFFFD") || input.Contains("[") ||
               input.Equals(groupMatch.MapCode,StringComparison.OrdinalIgnoreCase))map=groupMatch;
        }
        if(map.Source!="未找到对应附件"){
            if(map.Chapter!="" || chapter==0 || map.Title.EndsWith("]"))return map;
            map=map.Copy();
            map.Chapter="第 "+chapter+" 章";
            return map;
        }
        string name=title.Trim(),english="";
        string display=input.Split('[','\uFFFD')[0].Trim();
        if(Regex.IsMatch(display,@"[\u4e00-\u9fff]") && Regex.IsMatch(name,@"^[\x20-\x7e]+$")){
            english=name;
            name=display;
        }
        if(campaign.Equals("CityOfSkyCC34",StringComparison.OrdinalIgnoreCase) && title=="City of Sky"){
            name="天空之城";
            english=title;
        }
        return new MapInfo{Title=name,EnglishName=english,Chapter=chapter>0?"第 "+chapter+" 章":"",
            Source="原版组服缓存"};
    }
    public MapInfo Lookup(string raw){
        string code=MapCode(raw);
        MapInfo info;
        if(ambiguous.Contains(code))return new MapInfo{Title=code,Source="本地多个附件重名，来源待确认"};
        var progress=Alias(code).Replace("寂静时分[","静寂时分[");
        if(ambiguousTitles.Contains(progress))return new MapInfo{Title=code,Source="多个章节重名，来源待确认"};
        MapInfo localChapter;
        if(numbered.TryGetValue(progress,out localChapter) && ambiguous.Contains(localChapter.MapCode))
            return new MapInfo{Title=code,Source="本地多个附件重名，来源待确认"};
        info=LibraryLookup(code,progress);
        if(localChapter!=null && info!=null && !String.Equals(info.MapCode,localChapter.MapCode,StringComparison.OrdinalIgnoreCase))
            return new MapInfo{Title=code,Source="多个章节重名，来源待确认",ConflictingVersion=true};
        if(info!=null)return info;
        if(localChapter!=null)return localChapter;
        if(maps.TryGetValue(code,out info))return info;
        info=TitleOnly(code,progress);
        if(info!=null)return info;
        // The 32-byte Steam map field can hold only 31 UTF-8 bytes before its terminator.
        if(code=="异世界之旅 mysterious worl" || Regex.IsMatch(code,@"^(异世界之旅( mysterious world tour)?|mysterious world tour)(\s*\[\d+/\d+\])?$",RegexOptions.IgnoreCase))
            return new MapInfo{Title="异世界之旅",EnglishName="Mysterious World Tour",Author="牛肉面、烈锋",Source="创意工坊 · 按标题匹配",Url="https://steamcommunity.com/sharedfiles/filedetails/?id=2627011708"};
        // Keep the built-in, reviewed release page ahead of unverified
        // directory entries, including entries which only supply a title.
        if(!code.StartsWith("@") && remote.TryGetValue(code,out info))return info;
        var current=online;
        if(!code.StartsWith("@") && current.TryGetValue(code,out info))return info;
        if(progress.EndsWith("]") && current.TryGetValue("@chapter:"+progress,out info)){
            if(ambiguous.Contains(info.MapCode))return new MapInfo{Title=code,Source="本地多个附件重名，来源待确认"};
            MapInfo local;
            return maps.TryGetValue(info.MapCode,out local)?local:info;
        }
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
                if(input.ReadUInt32()!=0x55aa1234){Skipped++;return;}
                uint version=input.ReadUInt32(),size=input.ReadUInt32();
                if((version!=1 && version!=2)||size>32*1024*1024){Skipped++;return;}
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
                        if(dir.Equals("maps",StringComparison.OrdinalIgnoreCase) && ext.Equals("bsp",StringComparison.OrdinalIgnoreCase)){
                            if(!official && installed.ContainsKey(name))ambiguous.Add(name);
                            if(length+pre>0){
                                string src=index==32767?file:Regex.Replace(file,@"_dir\.vpk$","_"+index.ToString("000")+".vpk",RegexOptions.IgnoreCase);
                                var pack=new FileInfo(src);
                                long sizeOnDisk=index==32767?input.BaseStream.Length:pack.Exists?FileLength(pack):0;
                                if(sizeOnDisk>=offset+length+(index==32767?dataStart:0))
                                    installed[name]=new MapFile{Source=pack,Length=sizeOnDisk};
                                else ambiguous.Add(name);
                            }
                        }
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
