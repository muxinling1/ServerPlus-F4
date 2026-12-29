using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Net;
using System.Text;
using System.Text.RegularExpressions;
using System.Web.Script.Serialization;

internal sealed class WorkshopItem {
    public ulong Id;
    public int Type;
    public uint Created,Updated;
    public string Title,Body,Tags;
    public ulong[] Children;
}

internal sealed class CatalogEntry {
    public string Campaign,Title,English,Url;
    public string[] Codes;
    public ulong Id;
    public bool PageVerified,NeedsCodes,Priority;
    internal string[] Parts;
    internal string[] Chapters;
    internal bool PartsReviewed;
    internal string Version="",Reason="";
    internal bool AllowNativePage;
    internal bool Collection;
}

internal sealed partial class MapCatalog {
    // The online index is published as one reference after all validation.
    internal volatile Dictionary<string,MapInfo> online=new Dictionary<string,MapInfo>(StringComparer.OrdinalIgnoreCase);
    static readonly Regex ValidCode=new Regex(@"^[a-zA-Z0-9_][a-zA-Z0-9_.-]{2,90}$");
    static readonly Regex GenericCode=new Regex(@"^(?:lvl|level|map|chapter|m|stage|part|test)[_-]?\d+$",RegexOptions.IgnoreCase);
    static bool GoodCodes(string[] codes){
        return codes!=null && codes.Length>0 && codes.Length<=64 &&
            codes.All(x=>x!=null && ValidCode.IsMatch(x) && !GenericCode.IsMatch(x)) &&
            codes.Distinct(StringComparer.OrdinalIgnoreCase).Count()==codes.Length;
    }
    static string Plain(string value){
        return Regex.Replace(value??"",@"[\p{C}]+","").Trim();
    }
    static bool HasChinese(string value){return Regex.IsMatch(value??"",@"[\u4e00-\u9fff]");}
    static string[] CodesFromDescription(string text){
        // A console command or an explicitly identified map list is evidence.
        // A filename in a changelog, an image URL or a script setting is not.
        string body=Regex.Replace(text??"", @"\[/?(?:b|i|u|h[1-6]|code|list|\*)\]"," ",RegexOptions.IgnoreCase);
        var commands=Regex.Matches(body,@"(?i)(?:^|\s)map\s+([a-z0-9_][a-z0-9_.-]{2,90})(?=\s|$)")
            .Cast<Match>().Select(m=>m.Groups[1].Value).Where(c=>Regex.IsMatch(c,@"[_-]|\d"))
            .Distinct(StringComparer.OrdinalIgnoreCase).ToArray();
        if(GoodCodes(commands))return commands;
        var list=Regex.Match(body,@"(?i)(?:建图代码|地图代码|关卡代码|map\s*(?:codes?|names?)(?:\s+in\s+the\s+console)?|console\s+names?|map launch commands)\s*[:：]?\s*([a-z0-9_.,，\s-]{3,6000})");
        if(!list.Success)return new string[0];
        var codes=Regex.Split(list.Groups[1].Value.Trim(),@"[\s,，]+")
            .TakeWhile(c=>ValidCode.IsMatch(c) && Regex.IsMatch(c,@"[_-]|\d")).ToArray();
        if(!GoodCodes(codes))return new string[0];
        return codes;
    }
    static string[] SplitCodes(string csv){
        return Regex.Split((csv??"").Trim(),@"[,，\s]+").Where(x=>x!="").ToArray();
    }
    static string Key(string[] codes){return String.Join("|",codes);}
    static IEnumerable<string> CodeTableOrders(string toml){
        foreach(string part in Regex.Split(toml,@"\[\[mapnames\]\]")){
            var list=Regex.Match(part,@"(?s)\bmaps\s*=\s*\[(.*?)\]");
            var codes=Regex.Matches(list.Groups[1].Value,"\"([^\"]+)\"").Cast<Match>()
                .Select(m=>m.Groups[1].Value).ToArray();
            if(GoodCodes(codes))yield return Key(codes);
        }
    }
    internal static List<CatalogEntry> ReadDirectories(string chinese,string guide,string toml){
        var catalog=new List<CatalogEntry>();
        var orders=new HashSet<string>(CodeTableOrders(toml),StringComparer.OrdinalIgnoreCase);
        var steam=ParseDirectory(guide);
        var parser=new JavaScriptSerializer();
        foreach(Match card in Regex.Matches(chinese,"<div class=\"l4d2-map-card\"[^>]*?data-map=\"([^\"]+)\"")){
            Dictionary<string,object> fields;
            try{fields=parser.Deserialize<Dictionary<string,object>>(WebUtility.HtmlDecode(card.Groups[1].Value));}
            catch(ArgumentException){continue;}
            if(fields==null || !new[]{"id","codes","title","subtitle","download"}.All(fields.ContainsKey))continue;
            var codes=SplitCodes(fields["codes"] as string);
            var campaign=Plain(fields["id"] as string);
            if(!GoodCodes(codes) || campaign=="" || campaign.Length>127 || campaign.StartsWith("L4D2C",StringComparison.OrdinalIgnoreCase))continue;
            string name=Plain(fields["title"] as string),cn=Plain(fields["subtitle"] as string);
            if(name=="" || name.Length>120 || cn.Length>120)continue;
            var pages=Regex.Split((fields["download"] as string??"").Trim(),@"[,，\s]+").Select(SafeUrl).Where(s=>s!="").Distinct().ToArray();
            var matching=pages.Where(page=>codes.All(code=>steam.ContainsKey(code) && steam[code].Url==page)).ToArray();
            bool sameOrder=orders.Contains(Key(codes));
            bool sameGuide=matching.Any(page=>codes.Length==1 ||
                Enumerable.Range(0,codes.Length).All(i=>{
                    var alias="@chapter:"+Alias(steam[codes[i]].Title)+"["+(i+1)+"/"+codes.Length+"]";
                    return steam.ContainsKey(alias) && steam[alias].MapCode.Equals(codes[i],StringComparison.OrdinalIgnoreCase);
                }));
            var workshopPages=pages.Where(x=>x.Contains("steamcommunity.com")).ToArray();
            string url=workshopPages.Length==1?workshopPages[0]:matching.FirstOrDefault()??"";
            if(url=="" && pages.Length==1 && sameOrder)url=pages[0];
            if(!sameOrder && !sameGuide && !url.Contains("steamcommunity.com"))continue;
            ulong id=0;
            if(url.Contains("steamcommunity.com"))ulong.TryParse(url.Substring(url.IndexOf('=')+1),out id);
            catalog.Add(new CatalogEntry{Campaign=campaign,Title=HasChinese(cn)?cn.Split('/')[0].Trim():name,
                English=HasChinese(cn) && !HasChinese(name)?name:"",Codes=codes,Id=id,Url=url,
                Priority=sameOrder && sameGuide,NeedsCodes=!sameOrder && !sameGuide});
        }
        if(catalog.Count<40 || orders.Count<40 || steam.Count<100)throw new InvalidDataException("Incomplete map directories");
        // Retain the previous guide's map-code coverage even for releases
        // that don't have a Chinese directory entry. Never guess an order.
        var covered=new HashSet<string>(catalog.Where(x=>!x.NeedsCodes).SelectMany(x=>x.Codes),StringComparer.OrdinalIgnoreCase);
        foreach(var record in steam.Where(x=>!x.Key.StartsWith("@") && !covered.Contains(x.Key))){
            var map=record.Value;
            if(!GoodCodes(new[]{record.Key}) || map.Title=="" || map.Url==Guide || map.Url!=SafeUrl(map.Url))continue;
            // Without a second source, the guide contributes a name only.
            catalog.Add(new CatalogEntry{Campaign="",Title=map.Title,English="",Codes=new[]{record.Key},Url=""});
        }
        return catalog;
    }
    internal static bool VerifyWebsite(CatalogEntry entry,string page){
        if(!entry.Url.StartsWith("https://www.gamemaps.com/details/",StringComparison.Ordinal))return false;
        var title=Regex.Match(page,@"(?is)<title>(.*?)</title>");
        var label=WebUtility.HtmlDecode(title.Groups[1].Value);
        var name=entry.English==""?entry.Title:entry.English;
        return name.Length>=4 && label.IndexOf(name,StringComparison.OrdinalIgnoreCase)>=0 &&
            entry.Codes.All(code=>Regex.IsMatch(page,@"(?<![a-zA-Z0-9_])"+Regex.Escape(code)+@"(?![a-zA-Z0-9_])",RegexOptions.IgnoreCase));
    }
    static bool Complete(WorkshopItem item,Dictionary<ulong,WorkshopItem> items){
        if(item==null || item.Type!=0 || item.Title=="" || item.Body=="" || !item.Tags.Split(',').Contains("Campaigns"))return false;
        if(Regex.IsMatch(item.Title,@"(?i)(?:\bpart\s*[2-9]|\[[2-9]/\d+\]|材质包|素材包|资源包|模型包|脚本包)"))return false;
        var parts=Regex.Match(item.Title,@"(?i)(?:part\s*|\[)1/(\d{1,2})");
        if(parts.Success){
            int total=int.Parse(parts.Groups[1].Value);
            if(total<2 || total>32)return false;
            for(int part=2;part<=total;part++){
                string marker=@"(?i)(?:part\s*|\[)"+part+"/"+total+@"(?!\d)";
                if(!item.Children.Any(id=>items.ContainsKey(id) && Regex.IsMatch(items[id].Title,marker)))return false;
            }
        }
        var pending=new Queue<ulong>(item.Children);
        var seen=new HashSet<ulong>{item.Id};
        while(pending.Count>0){
            ulong id=pending.Dequeue();
            if(!seen.Add(id))continue;
            WorkshopItem child;
            if(!items.TryGetValue(id,out child) || child.Title=="" || seen.Count>128)return false;
            foreach(ulong next in child.Children)pending.Enqueue(next);
        }
        return true;
    }
    // Linked packages may each publish the entire chapter list.
    // Only collapse them when the title, order and all three dependency sets agree.
    static string[] NumberedParts(WorkshopItem first,Dictionary<ulong,WorkshopItem> items,string[] codes){
        var name=Regex.Match(Plain(first.Title),@"(?i)^(.+?)\s*(?:Part\s*|\[)1/(\d{1,2})\]?$");
        if(!name.Success || !Complete(first,items))return null;
        int total=Int32.Parse(name.Groups[2].Value);
        if(total<2 || total>32 || first.Children.Length!=total-1)return null;
        var ids=new[]{first.Id}.Concat(first.Children).ToArray();
        if(ids.Distinct().Count()!=total)return null;
        var urls=new string[total];
        foreach(var id in ids){
            var item=items[id];
            var part=Regex.Match(Plain(item.Title),@"(?i)^(.+?)\s*(?:Part\s*|\[)(\d{1,2})/(\d{1,2})\]?$");
            if(!part.Success || part.Groups[3].Value!=name.Groups[2].Value || !String.Equals(name.Groups[1].Value,part.Groups[1].Value,StringComparison.OrdinalIgnoreCase) ||
               item.Type!=0 || !item.Tags.Split(',').Contains("Campaigns") || item.Children.Length!=total-1 ||
               !item.Children.OrderBy(x=>x).SequenceEqual(ids.Where(x=>x!=id).OrderBy(x=>x)) ||
               !CodesFromDescription(item.Body).SequenceEqual(codes,StringComparer.OrdinalIgnoreCase))return null;
            int index=Int32.Parse(part.Groups[2].Value)-1;
            if(index<0 || index>=total || urls[index]!=null)return null;
            urls[index]="https://steamcommunity.com/sharedfiles/filedetails/?id="+id;
        }
        return urls;
    }
    static bool SameVersion(string left,string right){
        var a=Regex.Match(left,@"\d+(?:\.\d+)+");
        var b=Regex.Match(right,@"\d+(?:\.\d+)+");
        return !a.Success || !b.Success || a.Value==b.Value;
    }
    internal static CatalogEntry GroupRelease(string url,List<CatalogEntry> directory,
                                              Dictionary<ulong,WorkshopItem> items,string html){
        var matches=directory.Where(d=>d.Url==url && GoodCodes(d.Codes)).ToArray();
        var pending=new CatalogEntry{Url=url,Reason="缺少地图资料"};
        if(matches.Length==0 && url.StartsWith("https://www.gamemaps.com/",StringComparison.Ordinal)){
            pending.AllowNativePage=true;
            return pending;
        }
        if(matches.Length>1){pending.Reason="多个版本待确认";return pending;}
        var known=matches.FirstOrDefault();
        if(url.StartsWith("https://www.gamemaps.com/",StringComparison.Ordinal)){
            if(known==null)return pending;
            if(!known.PageVerified && (html==null || !VerifyWebsite(known,html))){
                pending.AllowNativePage=true;pending.Reason="网页缺少章节证据";return pending;
            }
            return new CatalogEntry{Url=url,Title=known.Title,English=known.English,Campaign=known.Campaign,
                Codes=known.Codes,PageVerified=true};
        }
        ulong id;
        WorkshopItem item;
        if(!UInt64.TryParse(url.Substring(url.IndexOf('=')+1),out id) || !items.TryGetValue(id,out item)){
            pending.AllowNativePage=true;pending.Reason="工坊资料待查询";return pending;
        }
        var name=Plain(item.Title);
        var codes=CodesFromDescription(item.Body);
        if(known!=null && (!SameVersion(name,known.Title) || !SameVersion(name,known.English) ||
           (codes.Length>0 && !codes.SequenceEqual(known.Codes,StringComparer.OrdinalIgnoreCase)))){
            pending.Reason="版本或章节冲突";return pending;
        }
        if(codes.Length==0 && known!=null && !known.NeedsCodes)codes=known.Codes;
        if(item.Type==2){
            if(item.Children.Length==0 || item.Children.Length>128 || item.Children.Distinct().Count()!=item.Children.Length ||
               item.Children.Any(x=>!items.ContainsKey(x) || items[x].Type!=0 || items[x].Title=="" ||
                   items[x].Children.Any(c=>!item.Children.Contains(c)) || !SameVersion(name,items[x].Title))){
                pending.Reason="合集成员待确认";return pending;
            }
            var children=item.Children.Select(x=>items[x]).ToArray();
            if(!children.Any(x=>x.Tags.Split(',').Contains("Campaigns"))){pending.Reason="合集缺战役";return pending;}
            var lists=children.Select(x=>CodesFromDescription(x.Body)).Where(x=>x.Length!=0).ToArray();
            if(codes.Length==0 && lists.Length>0)codes=lists[0];
            if(lists.Any(x=>!x.SequenceEqual(codes,StringComparer.OrdinalIgnoreCase))){
                pending.Reason="合集章节冲突";return pending;
            }
            foreach(var child in children){
                var part=Regex.Match(child.Title,@"(?i)(?:part\s*|\[|\()(\d{1,2})/(\d{1,2})");
                if(!part.Success)continue;
                int total=Int32.Parse(part.Groups[2].Value);
                if(total<2 || total>32 || Enumerable.Range(1,total).Any(n=>children.Count(x=>
                    Regex.IsMatch(x.Title,@"(?i)(?:part\s*|\[|\()0?"+n+@"/0?"+total+@"(?!\d)"))!=1)){
                    pending.Reason="合集分包不完整";return pending;
                }
            }
        }else if(!Complete(item,items)){
            pending.Reason="分包或依赖待确认";return pending;
        }
        if(!GoodCodes(codes)){
            pending.AllowNativePage=item.Type==0 && item.Children.Length==0;
            pending.Reason="缺少章节代码";return pending;
        }
        if(name=="" || name.Length>128){pending.Reason="作品名称待确认";return pending;}
        var entry=new CatalogEntry{Url=url,Id=id,Title=known==null?name:known.Title,
            English=known==null?"":known.English,Campaign=known==null?"":known.Campaign,
            Codes=codes,Collection=item.Type==2,PageVerified=true,
            Version=Regex.Match(name,@"\d+(?:\.\d+)+").Value};
        if(!entry.Collection && Regex.IsMatch(name,@"(?i)(?:Part\s*|\[)1/\d{1,2}\]?$")){
            entry.Parts=NumberedParts(item,items,codes);
            if(entry.Parts==null){pending.Reason="分包信息不一致";return pending;}
            if(known==null)entry.Title=Regex.Replace(name,@"(?i)\s*[-:]?\s*(?:Part\s*|\[)1/\d{1,2}\]?$","").TrimEnd(':',' ');
        }
        if(!entry.Collection && entry.Parts==null && item.Children.Length>0){
            pending.Reason="依赖安装方式待确认";
            return pending;
        }
        return entry;
    }
    static CatalogEntry FromWorkshop(WorkshopItem item,Dictionary<ulong,WorkshopItem> items){
        if(item.Type!=0 || !item.Tags.Split(',').Contains("Campaigns"))return null;
        var codes=CodesFromDescription(item.Body);
        if(!GoodCodes(codes))return null;
        if(codes.Length==1 && !Regex.IsMatch(codes[0],@"(?i)^(?:[a-z0-9]+_){1,}[a-z0-9_]+$"))return null;
        var name=Plain(item.Title);
        if(name.Length==0 || name.Length>128)return null;
        var entry=new CatalogEntry{Id=item.Id,Title=name,English="",Campaign="",Codes=codes,
            Url="https://steamcommunity.com/sharedfiles/filedetails/?id="+item.Id,PageVerified=Complete(item,items)};
        var pair=Regex.Match(name,@"^(.+?)\s*\|\s*([a-zA-Z][^|]+)$");
        if(pair.Success && HasChinese(pair.Groups[1].Value)){
            entry.Title=pair.Groups[1].Value.Trim();
            entry.English=pair.Groups[2].Value.Trim();
        }
        return entry;
    }
    internal static Dictionary<string,MapInfo> BuildOnline(List<CatalogEntry> directory,Dictionary<ulong,WorkshopItem> items){
        var index=new Dictionary<string,MapInfo>(StringComparer.OrdinalIgnoreCase);
        var conflicts=new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        var known=new HashSet<ulong>();
        var releases=new List<CatalogEntry>();
        foreach(var entry in directory){
            if(!GoodCodes(entry.Codes) || String.IsNullOrWhiteSpace(entry.Title) || entry.Title.Length>128 ||
               entry.English==null || entry.Campaign==null || entry.Url==null || entry.Url!=SafeUrl(entry.Url))continue;
            var copy=new CatalogEntry{Id=entry.Id,Title=entry.Title,English=entry.English,Campaign=entry.Campaign,
                Codes=entry.Codes,Url=entry.Url,PageVerified=entry.Id==0 && entry.PageVerified && entry.Url.Contains("gamemaps.com")};
            WorkshopItem item;
            if(entry.Id!=0 && items.TryGetValue(entry.Id,out item)){
                known.Add(entry.Id);
                var declared=CodesFromDescription(item.Body);
                if((entry.NeedsCodes && declared.Length==0) || !SameVersion(item.Title,entry.Title) || !SameVersion(item.Title,entry.English) ||
                   (declared.Length>0 && !declared.SequenceEqual(entry.Codes,StringComparer.OrdinalIgnoreCase)))continue;
                copy.PageVerified=Complete(item,items) &&
                    entry.Url=="https://steamcommunity.com/sharedfiles/filedetails/?id="+item.Id;
            }else if(entry.NeedsCodes)continue;
            releases.Add(copy);
        }
        foreach(var item in items.Values){
            if(known.Contains(item.Id))continue;
            var entry=FromWorkshop(item,items);
            if(entry!=null)releases.Add(entry);
        }
        var parts=new HashSet<ulong>();
        foreach(var book in releases.Where(b=>b.PageVerified && b.Id!=0)){
            var item=items[book.Id];
            if(!Regex.IsMatch(Plain(item.Title),@"(?i)(?:Part\s*|\[)1/\d{1,2}\]?$"))continue;
            // Preserve existing single-entry releases whose other packages are assets.
            if(!item.Children.Any(id=>items.ContainsKey(id) && CodesFromDescription(items[id].Body).Length>0))continue;
            book.Parts=NumberedParts(item,items,book.Codes);
            book.PageVerified=book.Parts!=null;
            if(book.Parts!=null){
                foreach(var id in item.Children)parts.Add(id);
                book.Title=Regex.Replace(book.Title,@"(?i)\s*[-:]?\s*(?:Part\s*|\[)1/\d{1,2}\]?$","").TrimEnd(':',' ');
                book.English=Regex.Replace(book.English,@"(?i)\s*[-:]?\s*(?:Part\s*|\[)1/\d{1,2}\]?$","").TrimEnd(':',' ');
            }
        }
        // Treat a verified single-package edition and its linked split edition
        // as alternatives only when both advertise the same version and codes.
        var alternatives=new HashSet<ulong>();
        foreach(var book in releases.Where(b=>b.PageVerified && b.Id!=0)){
            var item=items[book.Id];
            if(!Regex.IsMatch(item.Title,@"(?i)整合版|\bAIO\b") || item.Children.Length!=0)continue;
            foreach(var other in releases.Where(x=>x.Id!=0 && x.Id!=book.Id && x.PageVerified &&
                x.Codes.SequenceEqual(book.Codes,StringComparer.OrdinalIgnoreCase))){
                var split=items[other.Id];
                var version=Regex.Match(item.Body,@"(?i)\bv\d+(?:\.\d+)+");
                if(version.Success && split.Body.Contains(version.Value) && split.Children.Length>0 &&
                   split.Body.Contains("id="+item.Id) && item.Body.Contains("id="+split.Id))alternatives.Add(split.Id);
            }
        }
        var confirmed=new HashSet<string>(releases.Where(b=>b.Id!=0 || b.Campaign!="")
            .SelectMany(b=>b.Codes),StringComparer.OrdinalIgnoreCase);
        foreach(var book in releases.Where(b=>!alternatives.Contains(b.Id) && !parts.Contains(b.Id))){
            if(book.Campaign=="" && book.Id==0 && confirmed.Contains(book.Codes[0]))continue;
            for(int i=0;i<book.Codes.Length;i++){
                string code=book.Codes[i],progress="["+(i+1)+"/"+book.Codes.Length+"]";
                var info=new MapInfo{MapCode=code,Title=book.Title+(book.Codes.Length==1?"":" "+progress),EnglishName=book.English,
                    Parts=book.Parts,Url=book.PageVerified && book.Parts==null?book.Url:"",Source=book.Parts!=null?
                        "创意工坊 · "+book.Parts.Length+" 分包":book.PageVerified?
                        (book.Id!=0?"创意工坊 · 已核对":"GameMaps · 已核对"):"地图目录 · 版本待确认"};
                var keys=new List<string>{code};
                if(book.Campaign.Equals("atc2longdeadroad",StringComparison.OrdinalIgnoreCase) && book.Codes.Length==5 &&
                   book.Id==734028025)keys.Add("@chapter:漫长死路"+progress);
                if(book.Campaign!="")keys.Add("@group:"+book.Campaign+":"+ (i+1));
                if(book.Campaign!="" && book.Codes.Length>1){
                    keys.Add("@chapter:"+Alias(book.Title)+progress);
                    if(book.Title.Contains("："))keys.Add("@chapter:"+Alias(book.Title.Replace("：",""))+progress);
                    if(book.English!="")keys.Add("@chapter:"+Alias(book.English)+progress);
                }
                foreach(string key in keys){
                    MapInfo old;
                    if(index.TryGetValue(key,out old)){
                        if(old.MapCode!=info.MapCode || old.Url!=info.Url || old.Title!=info.Title ||
                           (old.Parts==null?info.Parts!=null:info.Parts==null || !old.Parts.SequenceEqual(info.Parts)))conflicts.Add(key);
                    }else index.Add(key,info);
                }
            }
        }
        foreach(string key in conflicts)index.Remove(key);
        foreach(string key in index.Keys.ToArray()){
            if(key.StartsWith("@",StringComparison.Ordinal) && !index.ContainsKey(index[key].MapCode))index.Remove(key);
        }
        return index;
    }
}
