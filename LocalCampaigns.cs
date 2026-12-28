using System;
using System.Collections.Generic;
using System.Text;
using System.Linq;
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
    // The two reviewed releases remain usable offline. A group URL never updates
    // the shared map database. Every match is checked against the selected row.
    static readonly CatalogEntry[] reviewedReleases={
        new CatalogEntry{Campaign="Dniepr",Title="第聂伯河",English="Dniepr",Version="2.0.1",
            Url="https://www.gamemaps.com/details/2700",PageVerified=true,
            Codes=new[]{"mall_of_ukraine","waters_of_the_dniepr","warm_welcoming","the_end"}},
        new CatalogEntry{Campaign="jugu6test",Title="巨谷：隐秘设施",English="Grand Valley: The Hidden Facility",
            Url="https://steamcommunity.com/sharedfiles/filedetails/?id=3864388307",PageVerified=true,
            Codes=new[]{"jugu_m1_1","jugu_m1_2","jugu_m2_1","jugu_m2_2","jugu_m2_3","jugu_finale"},
            Parts=new[]{"https://steamcommunity.com/sharedfiles/filedetails/?id=3864388307",
                "https://steamcommunity.com/sharedfiles/filedetails/?id=3864369748",
                "https://steamcommunity.com/sharedfiles/filedetails/?id=3864395881"}}
    };
    internal volatile Dictionary<string,CatalogEntry> groupPages=new Dictionary<string,CatalogEntry>();
    static string GroupName(string name){
        return Regex.Replace(Alias(name??""),@"(?i)(?:v(?:er(?:sion)?)?)?\d+\.\d+(?:\.\d+)*|[^\p{L}\p{N}]","").ToLowerInvariant();
    }
    static bool SameGroupName(string value,CatalogEntry page){
        string actual=GroupName(value),cn=GroupName(page.Title),en=GroupName(page.English);
        if(actual=="")return false;
        if(actual==cn || actual==en || actual==cn+en || actual==en+cn)return true;
        return page.Title.Split('|').Any(x=>GroupName(x)==actual);
    }
    static MapInfo PendingPage(MapInfo map,string reason,bool allowOriginal=false){
        if(map.Url!="" || map.Source=="游戏自带")return map;
        var copy=map.Copy();
        copy.Source=reason;
        copy.AllowNativePage=allowOriginal;
        return copy;
    }
    public MapInfo LookupGroup(string raw,string campaign,string title,int chapter,string website="",string version="",string author=""){
        var map=ResolveGroup(raw,campaign,title,chapter,website,version,author);
        if(map.Url!="" || String.IsNullOrEmpty(website) || website!=SafeUrl(website) ||
           map.ConflictingVersion || map.ConflictingGroupChapter ||
           (!UsableGroupField(campaign??"") && !UsableGroupField(title??"")))return map;
        if(!map.AllowNativePage)return map;
        // A native page is a navigation hint, not evidence of an installed BSP.
        // Never turn a later package into a standalone download.
        CatalogEntry release;
        if(groupPages.TryGetValue(website,out release) && release.Parts!=null)return map;
        MapInfo known;
        if(online.TryGetValue(MapCode(raw),out known) && known.Parts!=null)return map;
        var result=map.Copy();
        result.Url=website;
        result.Source="组服提供 · 版本待确认";
        return result;
    }
    MapInfo ResolveGroup(string raw,string campaign,string title,int chapter,string website,string version,string author){
        var map=LookupGroupMap(raw,campaign,title,chapter);
        if(map.Source=="游戏自带")return map;
        if(UsableGroupField(author??"") && map.Author==""){
            map=map.Copy();
            map.Author=author;
        }
        string code=MapCode(raw);
        if(String.IsNullOrEmpty(website)){
            // A reviewed campaign can fill a truncated label even without a
            // server URL, provided the title prefix and chapter agree.
            if(!UsableGroupField(campaign??"") || !UsableGroupField(title??""))return map;
            var known=reviewedReleases.FirstOrDefault(x=>x.Campaign.Equals(campaign,StringComparison.OrdinalIgnoreCase));
            if(known==null || !SameGroupName(title,known))return map;
            website=known.Url;
        }
        if(website!=SafeUrl(website))return map;
        if(map.ConflictingVersion || map.ConflictingGroupChapter || map.Source.Contains("重名") || ambiguous.Contains(code))
            return PendingPage(map,"版本或章节冲突");
        if(!UsableGroupField(title??"") || !UsableGroupField(campaign??""))return PendingPage(map,"缺少战役信息",true);
        CatalogEntry page=reviewedReleases.FirstOrDefault(x=>x.Url==website);
        CatalogEntry details;
        groupPages.TryGetValue(website,out details);
        if(page==null)page=details;
        if(page==null)return PendingPage(map,"链接待核对",true);
        if(!page.PageVerified)return PendingPage(map,page.Reason,page.AllowNativePage);
        if(page.Campaign!="" && !page.Campaign.Equals(campaign,StringComparison.OrdinalIgnoreCase))
            return PendingPage(map,"战役标识不符");
        if(!SameGroupName(title,page) && (page.Campaign=="" || !SameGroupName(title,details??page)))
            return PendingPage(map,"战役名称不符");
        if(chapter<1 || chapter>page.Codes.Length)return PendingPage(map,"章节待确认",chapter==0);
        if(!SameVersion(version??"",page.Version) || !SameVersion(title,page.Title) ||
           !SameVersion(title,page.Version) || !SameVersion(version??"",page.Title))
            return PendingPage(map,"版本冲突");
        string expected=page.Codes[chapter-1];
        if(ambiguous.Contains(expected) || (map.MapCode!="" && !map.MapCode.Equals(expected,StringComparison.OrdinalIgnoreCase)))
            return PendingPage(map,"地图代码冲突");
        var progress=Regex.Match(Alias(code),@"\[(\d+)/(\d+)\]$");
        bool codeMatch=code.Equals(expected,StringComparison.OrdinalIgnoreCase);
        if(!codeMatch && progress.Success){
            int number,total;
            codeMatch=ValidGroupProgress(progress,out number,out total) && number==chapter &&
                total==page.Codes.Length && SameGroupName(code.Substring(0,code.IndexOf('[')),page);
        }
        if(!codeMatch && !progress.Success && page.Campaign!="" && (code.Contains("\uFFFD") || Encoding.UTF8.GetByteCount(code)>=31)){
            var prefix=GroupName(code.Split('[','\uFFFD')[0]);
            codeMatch=prefix.Length>=4 && (GroupName(title).StartsWith(prefix,StringComparison.Ordinal) ||
                (GroupName(page.Title)+GroupName(page.English)).StartsWith(prefix,StringComparison.Ordinal));
        }
        if(!codeMatch)return PendingPage(map,"章节代码待核对",code=="" || code.Contains("\uFFFD"));
        if(page.Parts!=null){
            MapInfo release;
            var actual=details!=null && details.PageVerified?details.Parts:
                online.TryGetValue(expected,out release)?release.Parts:null;
            if(actual==null || !actual.SequenceEqual(page.Parts) || (details!=null && !details.PageVerified) ||
               (details!=null && !details.Codes.SequenceEqual(page.Codes,StringComparer.OrdinalIgnoreCase)))
                return PendingPage(map,"分包待确认");
        }
        if(map.Url!="" && map.Url!=website)return map;
        var resolved=map.Copy();
        resolved.MapCode=expected;
        resolved.Title=page.Title+" ["+chapter+"/"+page.Codes.Length+"]";
        resolved.EnglishName=page.English;
        resolved.Source=page.Collection?"组服 · 工坊合集":page.Parts!=null?"组服 · "+page.Parts.Length+" 分包":
            page.Id==0?"组服 · GameMaps":"组服 · 创意工坊";
        string releaseVersion=page.Version!=""?page.Version:Regex.Match(page.Title,@"\d+(?:\.\d+)+").Value;
        if(releaseVersion!="")resolved.Source+=" "+releaseVersion;
        resolved.Url=website;
        resolved.Parts=page.Parts;
        return resolved;
    }
    internal MapInfo LookupGroupMap(string raw,string campaign,string title,int chapter){
        string input=MapCode(raw);
        campaign=(campaign??"").Trim();
        title=(title??"").Trim();
        var direct=LookupMap(input);
        if(title=="" && UsableGroupField(campaign)){
            LocalCampaign owned;
            if(localCampaigns.TryGetValue(campaign,out owned) && owned!=null && UsableGroupField(owned.Title))
                title=owned.Title;
        }
        if(!UsableGroupField(campaign) && UsableGroupField(title) && direct.Source=="未找到对应附件" &&
           chapter>=0 && chapter<=999 && !input.Contains("\uFFFD")){
            var visible=Regex.Match(Alias(input),@"\[(\d+)/(\d+)\]$");
            int part,total;
            if(visible.Success && (!ValidGroupProgress(visible,out part,out total) || (chapter>0 && part!=chapter)))
                return UncertainGroupChapter(direct);
            return LookupGroupDetails(input,"",title,chapter,visible,direct);
        }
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
