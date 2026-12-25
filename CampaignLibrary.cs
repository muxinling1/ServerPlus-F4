using System;
using System.Collections.Generic;
using System.Text.RegularExpressions;

internal sealed partial class MapCatalog {
    // One record per release. Only explicitly listed aliases and exact chapter counts match.
    sealed class Release {
        public readonly string[] Names,Codes;
        public readonly string Author,Url,Source;
        public Release(string names,string author,string id,string codes){
            Names=names.Split('|');Codes=codes.Split(' ');Author=author;
            bool steam=id.StartsWith("s",StringComparison.Ordinal);
            Source=steam?"Steam 创意工坊":"GameMaps";
            Url=(steam?"https://steamcommunity.com/sharedfiles/filedetails/?id=":"https://www.gamemaps.com/details/")+id.Substring(1);
        }
    }
    static readonly Release[] releases={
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
        new Release("彼得罗扎沃茨克|Z-PTZ|Z-PTZ v2","DarthDed","g21496","appartments district deepforest powerplant centr coast"),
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
    sealed class ChapterRecord {
        internal Release Book;
        internal string Code,Progress;
    }
    static readonly Dictionary<string,ChapterRecord> library=BuildLibrary();
    static Dictionary<string,ChapterRecord> BuildLibrary(){
        var result=new Dictionary<string,ChapterRecord>(StringComparer.OrdinalIgnoreCase);
        foreach(var book in releases){
            for(int i=0;i<book.Codes.Length;i++){
                var item=new ChapterRecord{Book=book,Code=book.Codes[i],Progress="["+(i+1)+"/"+book.Codes.Length+"]"};
                // Generic BSP names such as "coast" cannot identify a campaign alone.
                if(book.Url!="https://www.gamemaps.com/details/21496")result.Add(item.Code,item);
                foreach(string name in book.Names){
                    string alias=Alias(name)+item.Progress;
                    ChapterRecord existing;
                    if(result.TryGetValue(alias,out existing) && existing!=item)throw new InvalidOperationException("Duplicate campaign alias: "+alias);
                    result[alias]=item;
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
        if(normalized.EndsWith("]") && Regex.IsMatch(raw,@"[\u4e00-\u9fff]"))title=raw;
        string english=same && Regex.IsMatch(book.Names[0],@"[\u4e00-\u9fff]")
            ?Array.Find(book.Names,name=>Regex.IsMatch(name,@"^[\x20-\x7e]+$") && Regex.IsMatch(name,@"[A-Za-z]")):null;
        return new MapInfo{Title=title,MapCode=id,
            ConflictingVersion=!same,
            EnglishName=english??"",
            Chapter=local==null?"":local.Chapter,
            Author=local!=null && local.Author!=""?local.Author:same?book.Author:"",
            Url=linked?local.Url:book.Url,Source=linked?local.Source:book.Source,
            Code=local==null?"":local.Code,
            Cover=same?cover:""};
    }
}
