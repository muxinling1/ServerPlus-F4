using System;
using System.Collections.Generic;
using System.Text;
using System.Text.RegularExpressions;

internal sealed partial class MapCatalog {
    const string CityOfSkyCampaign="CityOfSkyCC34", CityOfSkyTitle="City of Sky", CityOfSkyAlias="天空之城";
    sealed class LocalCampaign {
        public string Title;
        public string[] Codes;
    }
    readonly Dictionary<string,LocalCampaign> localCampaigns=new Dictionary<string,LocalCampaign>(StringComparer.OrdinalIgnoreCase);
    readonly Dictionary<string,string> localCampaignByCode=new Dictionary<string,string>(StringComparer.OrdinalIgnoreCase);
    static readonly Regex missionToken=new Regex(@"//[^\r\n]*|""(?:\\.|[^""\\\r\n])*""|[{}]|[^\s{}""]+");

    static Match NextMissionField(Match token){
        while(token.Success && token.Value.StartsWith("//",StringComparison.Ordinal))token=token.NextMatch();
        return token;
    }
    static Dictionary<string,Match> MissionFields(Match block){
        if(block==null || block.Value!="{")return null;
        var fields=new Dictionary<string,Match>(StringComparer.OrdinalIgnoreCase);
        Match key=NextMissionField(block.NextMatch());
        while(key.Value!="}"){
            if(!key.Success || key.Value=="{")return null;
            var value=NextMissionField(key.NextMatch());
            if(!value.Success || value.Value=="}")return null;
            string name=key.Value.Trim('"');
            fields[name]=fields.ContainsKey(name)?null:value;
            key=NextMissionField(value.NextMatch());
            if(value.Value!="{")continue;
            int depth=1;
            while(key.Success && depth>0){
                if(key.Value=="{")depth++;
                if(key.Value=="}")depth--;
                key=NextMissionField(key.NextMatch());
            }
            if(depth!=0)return null;
        }
        return fields;
    }
    static Match MissionField(Dictionary<string,Match> fields,string name){
        Match value;
        return fields!=null && fields.TryGetValue(name,out value)?value:null;
    }
    static string MissionValue(Dictionary<string,Match> fields,string name){
        var value=MissionField(fields,name);
        return value==null || value.Value=="{"?"":value.Value.Trim('"');
    }
    void IndexLocalCampaign(string text,string title){
        var header=NextMissionField(missionToken.Match(text));
        if(!header.Success || !header.Value.Trim('"').Equals("mission",StringComparison.OrdinalIgnoreCase))return;
        var mission=MissionFields(NextMissionField(header.NextMatch()));
        string campaign=MissionValue(mission,"Name");
        if(campaign=="" || campaign.StartsWith("#",StringComparison.Ordinal) || campaign.Contains("\uFFFD"))return;
        // A repeated ID is ambiguous even when the two releases share some BSP names.
        bool duplicate=localCampaigns.ContainsKey(campaign);
        localCampaigns[campaign]=null;
        var modes=MissionFields(MissionField(mission,"modes"));
        var coop=MissionFields(MissionField(modes,"coop"));
        if(coop==null || coop.Count==0 || coop.Count>999)return;
        var codes=new string[coop.Count];
        var seen=new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        foreach(var field in coop){
            int number;
            string code=MapCode(MissionValue(MissionFields(field.Value),"Map"));
            if(!Int32.TryParse(field.Key,out number) || number<1 || number>codes.Length ||
               field.Key!=number.ToString() || code=="" || code.Contains("\uFFFD") || !seen.Add(code))return;
            codes[number-1]=code;
        }
        if(!duplicate)localCampaigns[campaign]=new LocalCampaign{Title=title,Codes=codes};
        foreach(string code in codes){
            string previous;
            if(!localCampaignByCode.TryGetValue(code,out previous))localCampaignByCode[code]=campaign;
            else if(!String.Equals(previous,campaign,StringComparison.OrdinalIgnoreCase))localCampaignByCode[code]=null;
        }
    }

    MapInfo WithVerifiedLocalAlias(string input,MapInfo map){
        if(!input.StartsWith(CityOfSkyAlias,StringComparison.Ordinal) || map.ConflictingVersion || map.Source.Contains("重名"))
            return map;
        LocalCampaign local;
        if(!localCampaigns.TryGetValue(CityOfSkyCampaign,out local) || local==null ||
           !String.Equals(local.Title,CityOfSkyTitle,StringComparison.OrdinalIgnoreCase))return map;
        var chapter=Regex.Match(Alias(input),@"^"+CityOfSkyAlias+@"\[(\d+)/(\d+)\]$");
        if(!chapter.Success)return map;
        int number,total;
        if(!ValidGroupProgress(chapter,out number,out total) || total!=local.Codes.Length)return map;
        string code=local.Codes[number-1],owner;
        if(!localCampaignByCode.TryGetValue(code,out owner) ||
           !String.Equals(owner,CityOfSkyCampaign,StringComparison.OrdinalIgnoreCase) ||
           (map.MapCode!="" && !String.Equals(map.MapCode,code,StringComparison.OrdinalIgnoreCase)))
            return UncertainGroupChapter(map);
        var resolved=map.Copy();
        resolved.MapCode=code;
        if(resolved.Source=="未找到对应附件"){
            resolved.Source="本地 VPK";
            resolved.EnglishName=CityOfSkyTitle;
        }
        return resolved;
    }

    static bool UsableGroupField(string value){
        return value!="" && value[0]!='#' && !value.Equals("[redacted]",StringComparison.OrdinalIgnoreCase) &&
            !Regex.IsMatch(value,@"[\x00-\x1f\x7f\uFFFD]");
    }
    static bool ValidGroupProgress(Match progress,out int number,out int total){
        bool validNumber=Int32.TryParse(progress.Groups[1].Value,out number);
        bool validTotal=Int32.TryParse(progress.Groups[2].Value,out total);
        return validNumber && validTotal && number>=1 && number<=total && total<=999;
    }
    public MapInfo LookupGroup(string raw,string campaign,string title,int chapter,string website="",string version=""){
        var map=LookupGroupMap(raw,campaign,title,chapter);
        if(String.IsNullOrEmpty(website) || website!=SafeUrl(website) ||
           (map.Url!="" && map.Url!=website) || map.ConflictingVersion ||
           map.ConflictingGroupChapter || map.Source=="游戏自带" || map.Source.Contains("重名"))return map;
        var code=MapCode(raw);
        if(ambiguous.Contains(code) || !UsableGroupField(title??"") || !UsableGroupField(campaign??""))return map;
        // Only the reviewed page, campaign and ordered chapter may authorize a download.
        string[] codes;
        string name,english,source;
        string[] parts=null;
        if(website=="https://www.gamemaps.com/details/2700" &&
           campaign.Equals("Dniepr",StringComparison.OrdinalIgnoreCase) &&
           (title=="第聂伯河 Dniepr" || title.Equals("Dniepr",StringComparison.OrdinalIgnoreCase))){
            codes=new[]{"mall_of_ukraine","waters_of_the_dniepr","warm_welcoming","the_end"};
            name="第聂伯河";english="Dniepr";source="组服 · GameMaps 2.0.1";
            if(!SameVersion(version??"","2.0.1"))return map;
        }else if(website=="https://steamcommunity.com/sharedfiles/filedetails/?id=3864388307" &&
                 campaign.Equals("jugu6test",StringComparison.OrdinalIgnoreCase) && title=="巨谷：隐秘设施"){
            codes=new[]{"jugu_m1_1","jugu_m1_2","jugu_m2_1","jugu_m2_2","jugu_m2_3","jugu_finale"};
            name=title;english="Grand Valley: The Hidden Facility";source="组服 · 工坊三分包";
            MapInfo release;
            if(!online.TryGetValue(code,out release))return map;
            parts=release.Parts;
            if(parts==null || parts.Length!=3 || parts[0]!=website ||
               !parts[1].EndsWith("=3864369748",StringComparison.Ordinal) ||
               !parts[2].EndsWith("=3864395881",StringComparison.Ordinal) ||
               !SameVersion(version??"",release.Title))return map;
        }else return map;
        if(chapter<1 || chapter>codes.Length || !code.Equals(codes[chapter-1],StringComparison.OrdinalIgnoreCase) ||
           (map.MapCode!="" && !map.MapCode.Equals(code,StringComparison.OrdinalIgnoreCase)))return map;
        var resolved=map.Copy();
        resolved.MapCode=code;
        resolved.Title=name+" ["+chapter+"/"+codes.Length+"]";
        resolved.EnglishName=english;
        resolved.Source=source;
        resolved.Url=website;
        resolved.Parts=parts;
        return resolved;
    }
    MapInfo LookupGroupMap(string raw,string campaign,string title,int chapter){
        string input=MapCode(raw);
        campaign=(campaign??"").Trim();
        title=(title??"").Trim();
        var direct=LookupMap(input);
        if(!UsableGroupField(campaign) || !UsableGroupField(title) || chapter<0 || chapter>999)
            return WithVerifiedLocalAlias(input,direct);
        var progress=Regex.Match(Alias(input),@"\[(\d+)/(\d+)\]$");
        var map=LookupGroupDetails(input,campaign,title,chapter,progress,direct);
        if(chapter==0)return WithVerifiedLocalAlias(input,map);

        LocalCampaign local;
        if(!localCampaigns.TryGetValue(campaign,out local)){
            string owner;
            string code=direct.MapCode==""?input:direct.MapCode;
            if(localCampaignByCode.TryGetValue(code,out owner) &&
               !String.Equals(owner,campaign,StringComparison.OrdinalIgnoreCase))return UncertainGroupChapter(map);
            return map;
        }
        if(local==null || chapter>local.Codes.Length || map.ConflictingVersion || map.Source.Contains("重名") ||
           !SameVersion(input,title) || !SameVersion(input,local.Title) || !SameVersion(title,local.Title))
            return UncertainGroupChapter(map);
        if(input.Contains("\uFFFD") && !HasGroupTitlePrefix(input,title))return UncertainGroupChapter(map);

        if(progress.Success){
            int number,total;
            if(!ValidGroupProgress(progress,out number,out total) || number!=chapter || total!=local.Codes.Length)
                return UncertainGroupChapter(map);
        }else{
            // Preserve the chapter and any visible digits of the total when the suffix is cut off.
            var cut=Regex.Match(Alias(input),@"\[(\d+)/(\d*)(?:\uFFFD.*)?$");
            int number;
            if(cut.Success && (!Int32.TryParse(cut.Groups[1].Value,out number) || number!=chapter ||
               !local.Codes.Length.ToString().StartsWith(cut.Groups[2].Value,StringComparison.Ordinal)))
                return UncertainGroupChapter(map);
        }

        string expected=local.Codes[chapter-1];
        var comparison=StringComparison.OrdinalIgnoreCase;
        string expectedOwner;
        if(!localCampaignByCode.TryGetValue(expected,out expectedOwner) || !String.Equals(expectedOwner,campaign,comparison) ||
           (direct.MapCode!="" && !direct.MapCode.Equals(expected,comparison)) ||
           (map.MapCode!="" && !map.MapCode.Equals(expected,comparison)) ||
           (!input.Equals(expected,comparison) && (installed.ContainsKey(input) || maps.ContainsKey(input) || ambiguous.Contains(input))))
            return UncertainGroupChapter(map);

        // A code-shaped value can contradict the hint without identifying a different known map.
        if(direct.MapCode=="" && Regex.IsMatch(input,@"^[A-Za-z0-9_.-]+$") &&
           !input.Equals(expected,comparison) && !input.Equals(title,comparison) && !input.Equals(local.Title,comparison) &&
           !(Encoding.UTF8.GetByteCount(input)>=31 && expected.StartsWith(input,comparison)))
            return UncertainGroupChapter(map);

        var resolved=map.Copy();
        resolved.MapCode=expected;
        resolved.LocalGroupChapter=true;
        return resolved;
    }
    static MapInfo UncertainGroupChapter(MapInfo map){
        var unresolved=map.Copy();
        unresolved.ConflictingGroupChapter=true;
        return unresolved;
    }
    MapInfo LookupGroupDetails(string input,string campaign,string title,int chapter,Match progress,MapInfo map){
        if(map.ConflictingVersion || map.Source=="游戏自带" || map.Source.Contains("重名"))return map;
        if(progress.Success){
            int part,total;
            if(!ValidGroupProgress(progress,out part,out total) || chapter>0 && part!=chapter)return map;
        }
        var version=Regex.Match(input,@"\d+\.\d+");
        var nativeVersion=Regex.Match(title,@"\d+\.\d+");
        if(version.Success && nativeVersion.Success && version.Value!=nativeVersion.Value)return map;
        if(input.Contains("\uFFFD") && !HasGroupTitlePrefix(input,title))return map;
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
        if(campaign.Equals(CityOfSkyCampaign,StringComparison.OrdinalIgnoreCase) && title==CityOfSkyTitle){
            name=CityOfSkyAlias;
            english=title;
        }
        return new MapInfo{Title=name,EnglishName=english,Chapter=chapter>0?"第 "+chapter+" 章":"",
            Source="原版组服缓存"};
    }
    static bool HasGroupTitlePrefix(string input,string title){
        string prefix=input.Split('[','\uFFFD')[0].TrimEnd();
        return prefix!="" && title.StartsWith(prefix,StringComparison.OrdinalIgnoreCase);
    }
}
