using System;
using System.Collections.Generic;
using System.Text.RegularExpressions;

internal sealed partial class MapCatalog {
    // A release matches known map codes or a listed title with an exact chapter reference.
    sealed class Release {
        public readonly string[] Names,Codes;
        public readonly string[] Chapters;
        public readonly string Author,Url,Source;
        public readonly bool MatchCodes;
        public Release(string names,string author,string id,string codes,bool matchCodes=true,string chapters=null){
            MatchCodes=matchCodes;
            Names=names.Split('|');Codes=codes.Split(' ');Author=author;
            Chapters=chapters==null?null:chapters.Split('|');
            if(Chapters!=null && Chapters.Length!=Codes.Length)throw new ArgumentException(names);
            bool steam=id.StartsWith("s",StringComparison.Ordinal);
            Source=steam?"Steam 创意工坊":"GameMaps";
            Url=(steam?"https://steamcommunity.com/sharedfiles/filedetails/?id=":"https://www.gamemaps.com/details/")+id.Substring(1);
        }
    }
    static readonly Release[] releases={
        new Release("拜山2|Bai Mountain 2|拜山2（bai mountain2）","晨晨","s2810350716",
            "bs2_1 bs2_2 bs2_3 bs2_4 bs2_5 bs2_6 bs2_7 bs2_8 bs2_9 bs2_10 bs2_11 bs2_12"),
        new Release("超级杰克龙|Gex Enter the Gecko","SpikerSaS! / Salakirby","s2891967336",
            "gex2-a gex2-b gex2-c"),
        new Release("Time to Die","Kyle H. McCloud","s2257961887",
            "l4d2_timemachine_01 l4d2_timemachine_02 l4d2_timemachine_03 l4d2_timemachine_04"),
        new Release("忧郁2|Glubtastic 2","Dr. Face","g22804",
            "Glubtastic2_1 Glubtastic2_2 Glubtastic2_3 Glubtastic2_4 Glubtastic2_5 Glubtastic2_6"),
        new Release("忧郁3|Glubtastic 3","Dr. Face","g24878",
            "Glubtastic3_1 Glubtastic3_2 Glubtastic3_3 Glubtastic3_vince Glubtastic3_4 Glubtastic3_5",
            chapters:"Glubs on Ice|Pimp my Glub|Glub Forest|The Sis Fragments|The Glubtastic Express|The Master Sis"),
        new Release("教区万圣节版|The Parish Spooktober Halloween Edition|The Parish - Halloween Edition","deathbydolls","g36763",
            "waterfront_halloween_f park_halloween_f cemetary_halloween_f quarter_halloween_f bridge_halloween_f"),
        new Release("冠军梦|Champion Dream","阿澤","g27725","karting dead_by_daylight seal maple lol",false),
        new Release("迷失与诅咒|Lost and Damned","7empest","g30560","lost_map1 lost_map2 lost_map3 lost_map4"),
        new Release("宜昌市2|YiChang City 2","鸡儿 / Johnny R","g34697","yichang02_1 yichang02_2 yichang02_3 yichang02_4"),
        new Release("太原迎泽|Taiyuan-Yingze|Yingze District","aace666","g36613","sxu_st sxu_subway sxu_3 sxu_4_t"),
        new Release("极简主义|Minimalism","","g36791","min_m1 min_m2 min_m3 min_m4"),
        new Release("洞穴之旅6-碎尸还魂|Cave Tour 6","Mgcs.Yang","s3373206135",
            "cave6down1 cave6down2 cave6down3 cave6down4 cave6down5 cave6down6 "+
            "cave6down7 cave6down8 cave6down9 cave6down10 cave6down11 cave6down12"),
        new Release("冰与火|Freezer Burn","RyOK、Trunten","g2456","l4d2_win1 l4d2_win2 l4d2_win3 l4d2_win4 l4d2_win5 l4d2_win6"),
        new Release("热带惊雷|Tropical Thunder","7empest","g32109","tropic_01 tropic_02 tropic_03 tropic_04"),
        new Release("地狱迷宫|Labirinferno","K_vo75","g15286","labirinferno_parte1 labirinferno_parte2"),
        new Release("死亡街区13|Dead Street 13|死街13号","2049*、ALX","g22298","shopcenter streets centralsquare urban school",false),
        new Release("忧郁1|Glubtastic|忧郁","Dr. Face","g22803","Glubtastic Glubtastic_2 Glubtastic_3 Glubtastic_4 Glubtastic_5"),
        new Release("呵呵20|hehe20","晨晨","g22780",
            "hehe20_1 hehe20_2 hehe20_3 hehe20_4 hehe20_5 hehe20_6 hehe20_7 hehe20_8 hehe20_9 hehe20_10 "+
            "hehe20_11 hehe20_12 hehe20_13 hehe20_14 hehe20_15 hehe20_16 hehe20_17 hehe20_18 hehe20_19 hehe20_20"),
        new Release("天梯2|Ladder to Heaven 2","HLS","g35918","hls_10 hls_11 hls_12 hls_13 hls_14"),
        new Release("天梯2重制版|Ladder to Heaven 2 Remake","HLS","s3849046472","hls_10_R hls_11_R hls_12_R hls_13_R hls_14_R"),
        new Release("回到学校|Back to School|重返校园|返校","100_o/o_f@ke、romasm","g6691",
            "l4d2_bts01_forest l4d2_bts02_station l4d2_bts03_town l4d2_bts04_cinema l4d2_bts05_church l4d2_bts06_school"),
        new Release("伦理问题重制版|Questionable Ethics Remake","clipclop","g30453",
            "quethics_1 quethics_2 quethics_3 quethics_4 quethics_5 quethics_6"),
        new Release("阴暗森林|Dark Wood (Extended)|黑暗森林","Phaeton","g14120",
            "dw_woods dw_underground dw_complex dw_otherworld dw_final"),
        new Release("虚幻现实|Fictional Reality","Margevonn","g36793",
            "fictionalreality-01 fictionalreality-02 fictionalreality-03 fictionalreality-04 fictionalreality-05 fictionalreality-06 fictionalreality-07"),
        new Release("生还之锋重制版|Front of Survivors Remake|FOS Remake","烈锋","g25796",
            "fosre01_maomaohill fosre02_fftown fosre03_factory fosre04_moors fosre05_92farm"),
        new Release("佩萨罗2|Pesaro 2a Ondata","SimoFY","g26737",
            "m1_trieste m2_centro m3_stazione m4_torraccia m5_iper_conad m6_adriatic_arena"),
        new Release("逸层之外|Beyond the Exosphere","","s3833705669",
            "bte1_housing bte2_aviation bte3_under bte4_outskirts bte5_escape"),
        new Release("17号城|City 17","Mixmedia","g2506","l4d2_city17_01 l4d2_city17_02 l4d2_city17_03 l4d2_city17_04 l4d2_city17_05"),
        new Release("天梯3|Ladder to Heaven 3","HLS","s3776054654","hls_15 hls_16 hls_17 hls_18 hls_19 hls_20"),
        new Release("白森林|White Forest","Missed（移植）","g16814","wfp1_track wfp2_horn wfp3_mill wfp4_commstation"),
        new Release("广西南宁|广西-南宁|Nanning City|广西-南宁 V1.16.1","HerobrineAce","g30514",
            "nanningcity_departure_m1 nanningcity_chaoyang_square_m2 nanningcity_main_street_m3 nanningcity_main_road_m4 nanningcity_workzone_m5 nanningcity_bridge_m6"),
        new Release("广州增城 Lv7.3|广州增城 v7.3|Zeng Cheng 7.3","长远的梦","s3732094355","zc_m1 zc_m2 zc_m3 zc_m4 zc_m5"),
        new Release("广州增城 v8.06|广州增城 Lv8.06|广州增城8.06|Zeng Cheng 8.06|广州增城重制版","长远的梦","s2396847377","zc1_m1 zc1_m2 zc1_m3 zc1_m4 zc1_m5"),
        new Release("血战太平洋|Bloody Pacific","bliss、Gemini 4 Hydrogen","s3823565800","blp_m1 blp_m2a blp_m3 blp_m4"),
        new Release("深埋|Buried Deep|Burried Deep","Zanieon","g23930","bdp_bunker01 bdp_bunker02 bdp_bunker03 bdp_bunker04 bdp_bunker05a"),
        new Release("末日天堂|毁灭天堂|Paradise of Doom","Okay_","g36117","resort_map0 resort_map1 resort_map2 resort_map3 resort_map4"),
        new Release("广西灵山 V3.1|广西灵山 V3|Lingshan County 3.1","核动力方脑阔长滩酱","s3583374422",
            "m1_ls_fsl_lfswj m2_ls_fjl_lfswj m3_ls_zslyey_lfswj m4_ls_xml_lfswj m6_ls_rmgc_lfswj m7_ls_hxq_lfswj m8_ls_lfsjq_lfswj m9_ls_lfsjq_cxf_lfswj"),
        new Release("忧郁5|Glubtastic 5","Reliantlers、Dovy、Fug","s3366491323",
            "glubtastic5_1 glubtastic5_2 glubtastic5_3 glubtastic5_4 glubtastic5_5 glubtastic5_6 glubtastic5_bigtesco"),
        new Release("Baka|Baka1","BestCookBoi","g31662","baka_1 baka_2 baka_3 baka_4 baka_5 baka_6"),
        new Release("彼得罗扎沃茨克|Z-PTZ|Z-PTZ v2","DarthDed","g21496","appartments district deepforest powerplant centr coast",false),
        new Release("洞穴之旅7 花海市|洞穴之旅7上-花海市","The flower sea、Mgcs.Yang","s3556891086",
            "cave7m1 cave7m2 cave7m3 cave7m4 cave7m5 cave7m6 cave7m7 cave7m9 cave7m10 cave7m11 cave7m12"),
        new Release("我的世界2|Deathcraft II|我的世界","ReZ（2026 修复版）","s3748554320",
            "l4d2_deathcraft_01_town l4d2_deathcraft_02_ravine l4d2_deathcraft_03_stronghold l4d2_deathcraft_04_nether l4d2_deathcraft_05_lighthouse l4d2_minecraft_evolution")
    };
    // Steam Workshop previews, used only when the directory has no matching artwork.
    static string PreviewFor(string url){
        const string cdn="https://images.steamusercontent.com/ugc/";
        switch(url){
            case "https://steamcommunity.com/sharedfiles/filedetails/?id=3366491323":return cdn+"58078322430988070/A060D1A0BFA228116D7A7E099E94951F1D13608B/";
            case "https://www.gamemaps.com/details/31662":return cdn+"16281283491968119982/F4B37222BA2EC3E3461B73BBCDD3E663004E345E/";
            case "https://steamcommunity.com/sharedfiles/filedetails/?id=3748554320":return cdn+"12429354379685919713/628D3EB126BEF971190E7DC9514E6A3B930B000E/";
            case "https://steamcommunity.com/sharedfiles/filedetails/?id=3556891086":return cdn+"14131898676045280544/AE62C9837453C2E8513EB2B84396D172D5BE4434/";
            default:return "";
        }
    }
    static string Alias(string value){
        return Regex.Replace(value,@"\s+","").Replace("【","[").Replace("】","]").Replace("／","/");
    }
    // Keep title recognition separate from a confirmed chapter code or download.
    static MapInfo TitleOnly(string raw,string normalized){
        var sky=Regex.Match(normalized,@"^(天空之城|CityofSky)\[(01TheGallery|02TheSkyBridge|03TheAtrium)\]$",RegexOptions.IgnoreCase);
        if(sky.Success)
            return new MapInfo{Title="天空之城",Chapter=raw.Substring(raw.IndexOfAny(new[]{'[','【'})+1).TrimEnd(']','】'),EnglishName="City of Sky",Author="西红柿炒番茄",
                Source="创意工坊 · 按标题匹配",Url="https://steamcommunity.com/sharedfiles/filedetails/?id=3861564008"};
        if(normalized.Equals("DEAD_BY_DAYLIGHT",StringComparison.OrdinalIgnoreCase))
            return new MapInfo{Title="冠军梦",EnglishName="Champion Dream",Author="阿澤",MapCode=raw,
                Source="GameMaps",Url="https://www.gamemaps.com/details/27725"};
        if(normalized.Equals("dxyl4_f",StringComparison.OrdinalIgnoreCase))
            return new MapInfo{Title="地心引力",EnglishName="The Gravitation",Author="bliss233",MapCode=raw,
                Source="GameMaps",Url="https://www.gamemaps.com/details/34457"};
        if(normalized.Equals("sihangcangku",StringComparison.OrdinalIgnoreCase))
            return new MapInfo{Title="四行仓库",EnglishName="Sihang Warehouse",Source="多个版本 · 待确认"};
        if(Regex.IsMatch(normalized,@"^洞穴之旅6下\[cave6down_m\d+\]$",RegexOptions.IgnoreCase))
            return new MapInfo{Title=raw,EnglishName="Cave Tour 6 (Part 2)",Source="社区目录 · 版本待确认"};
        if(normalized=="洞穴之旅整合修复版[mi")
            return new MapInfo{Title="洞穴之旅整合修复版",EnglishName="Cave Tour Mix",Source="社区目录 · 版本待确认"};
        if(Regex.IsMatch(normalized,@"^(魂斗罗|魂斗罗Z|ContraZ)\[[1-7]/7\]$",RegexOptions.IgnoreCase))
            return new MapInfo{Title=raw,EnglishName="ContraZ V0.7",Author="月兔鸽",
                Source="创意工坊 · 两个分包",Url="https://steamcommunity.com/sharedfiles/filedetails/?id=2846346720"};
        if(normalized=="英尼斯路事件圣诞版[Pi" || normalized=="英尼斯路事件圣诞版[Th")
            return new MapInfo{Title="英尼斯路事件圣诞版",EnglishName="Innes Road Rash Christmas Edition",
                Source="GameMaps · 按标题匹配",Url="https://www.gamemaps.com/details/30389"};
        if(normalized=="斯兰特死亡工厂[Warehous")
            return new MapInfo{Title="斯兰特死亡工厂",EnglishName="Condition StranDead Mashup (Tank Factory Edit)",
                Source="GameMaps · 按标题匹配",Url="https://www.gamemaps.com/details/19869"};
        if(normalized=="极简主义[4：黯域_大厦")
            return new MapInfo{Title="极简主义",Chapter="黯域_大厦",EnglishName="Minimalism",MapCode="min_m4",
                Source="GameMaps",Url="https://www.gamemaps.com/details/36791"};
        if(Regex.IsMatch(normalized,@"^蓝色天堂加长版\[[1-8]/8\]$"))
            return new MapInfo{Title=raw,EnglishName="Blue Heaven Long Version",Source="社区目录 · 版本待确认"};
        if(Regex.IsMatch(normalized,@"^(诺兰传奇|AttackofNolan)\[[1-7]/7\]$",RegexOptions.IgnoreCase))
            return new MapInfo{Title=raw,EnglishName="Attack of Nolan",Author="Familycreature4",
                Source="社区目录 · 按标题匹配"};
        if(Regex.IsMatch(normalized,@"^江门职院正式版\[[1-6]/6\]$"))
            return new MapInfo{Title=raw,EnglishName="Jiangmen Polytechnic",Source="分包 · 版本待确认"};
        return null;
    }
    sealed class ChapterRecord {
        internal Release Book;
        internal string Code,Progress,Chapter;
    }
    static readonly Dictionary<string,ChapterRecord> library=BuildLibrary();
    static Dictionary<string,ChapterRecord> BuildLibrary(){
        var result=new Dictionary<string,ChapterRecord>(StringComparer.OrdinalIgnoreCase);
        foreach(var book in releases){
            for(int i=0;i<book.Codes.Length;i++){
                var item=new ChapterRecord{Book=book,Code=book.Codes[i],Progress="["+(i+1)+"/"+book.Codes.Length+"]",
                    Chapter=book.Chapters==null?"":book.Chapters[i]};
                // Generic BSP names such as "coast" cannot identify a campaign alone.
                if(book.MatchCodes)result.Add(item.Code,item);
                foreach(string name in book.Names){
                    string alias=Alias(name)+item.Progress;
                    ChapterRecord existing;
                    if(result.TryGetValue(alias,out existing) && existing!=item)throw new InvalidOperationException("Duplicate campaign alias: "+alias);
                    result[alias]=item;
                    if(book.MatchCodes)result[Alias(name)+"["+item.Code+"]"]=item;
                    if(item.Chapter!="")result.Add(Alias(name+"["+item.Chapter+"]"),item);
                }
            }
        }
        return result;
    }
    MapInfo LibraryLookup(string raw,string normalized){
        ChapterRecord item;
        if(!library.TryGetValue(raw,out item) && !(normalized.EndsWith("]") && library.TryGetValue(normalized,out item)))return null;
        string id=item.Code;
        if(ambiguous.Contains(id))return new MapInfo{Title=raw,MapCode=id,Source="本地多个附件重名，来源待确认"};
        MapInfo local,online;
        maps.TryGetValue(id,out local);
        var index=remote;
        index.TryGetValue(id,out online);
        var book=item.Book;
        // Some releases share a display title. Artwork follows the verified release link.
        MapInfo byLink;
        if(index.TryGetValue("@url:"+book.Url,out byLink))online=byLink;
        bool linked=local!=null && local.Url!="";
        bool same=!linked || local.Url==book.Url;
        string title=book.Names[0]+" "+item.Progress;
        string cover=online!=null && online.Url==book.Url?online.Cover:"";
        if(cover=="")cover=PreviewFor(book.Url);
        if(item.Chapter!="" && normalized.EndsWith("["+Alias(item.Chapter)+"]",StringComparison.OrdinalIgnoreCase))
            title=book.Names[0];
        else if(normalized.EndsWith("]") && Regex.IsMatch(raw,@"[\u4e00-\u9fff]"))title=raw;
        string english=same && Regex.IsMatch(book.Names[0],@"[\u4e00-\u9fff]")
            ?Array.Find(book.Names,name=>Regex.IsMatch(name,@"^[\x20-\x7e]+$") && Regex.IsMatch(name,@"[A-Za-z]")):null;
        return new MapInfo{Title=title,MapCode=id,
            ConflictingVersion=!same,
            EnglishName=english??"",
            Chapter=local!=null && local.Chapter!=""?local.Chapter:item.Chapter,
            Author=local!=null && local.Author!=""?local.Author:same?book.Author:"",
            Url=linked?local.Url:book.Url,Source=linked?local.Source:book.Source,
            Code=local==null?"":local.Code,
            Cover=same?cover:""};
    }
}
