using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Runtime.Serialization;
using System.Runtime.Serialization.Json;
using System.Security.Cryptography;
using System.Text.RegularExpressions;
using Microsoft.Win32;

[DataContract]
internal sealed class Release
{
    [DataMember(Name = "version", IsRequired = true)] public string Version { get; set; }
    [DataMember(Name = "supportedCoreHashes", IsRequired = true)] public string[] SupportedCoreHashes { get; set; }
    [DataMember(Name = "supportedQueryHashes", IsRequired = true)] public string[] SupportedQueryHashes { get; set; }
    [DataMember(Name = "coreSha256", IsRequired = true)] public string CoreSha256 { get; set; }
    [DataMember(Name = "querySha256", IsRequired = true)] public string QuerySha256 { get; set; }
}

internal static class Installer
{
    private const string QueryName = "ServerPlusF4Query21.exe";
    private static readonly string PackageRoot = AppDomain.CurrentDomain.BaseDirectory;
    private static readonly string[] ProcessNames = {
        "left4dead2", "ServerPlusF4Query", "ServerPlusF4Query21", "ServerPlusLive17", "ServerPlusLive21"
    };

    private static int Main(string[] args)
    {
        Console.OutputEncoding = new System.Text.UTF8Encoding(false);
        try
        {
            string mode = "STATUS", gameRoot = null;
            for (int i = 0; i < args.Length; i += 2)
            {
                if (i + 1 >= args.Length)
                    throw new InvalidOperationException("参数缺少值。用法：Install-F4.exe -Mode Install|Status|Rollback [-GameRoot 游戏目录]");
                if (args[i].Equals("-Mode", StringComparison.OrdinalIgnoreCase))
                    mode = args[i + 1].ToUpperInvariant();
                else if (args[i].Equals("-GameRoot", StringComparison.OrdinalIgnoreCase))
                    gameRoot = args[i + 1];
                else
                    throw new InvalidOperationException("未知参数：" + args[i]);
            }
            string manifest = Path.Combine(PackageRoot, "release.json");
            VerifyHash(manifest, PackageManifest.Sha256);
            var serializer = new DataContractJsonSerializer(typeof(Release));
            Release release;
            using (var stream = File.OpenRead(manifest))
                release = (Release)serializer.ReadObject(stream);

            gameRoot = Path.GetFullPath(String.IsNullOrEmpty(gameRoot) ? FindGameRoot() : gameRoot);
            foreach (string name in new[] { "left4dead2.exe", @"bin\steam_api.dll", "skeeto.dll" })
                if (!File.Exists(Path.Combine(gameRoot, name)))
                    throw new InvalidOperationException("所选目录缺少 " + name + "。请核对游戏位置及 Skeeto 安装。");
            Apply(mode, gameRoot, release, PackageRoot);
            return 0;
        }
        catch (Exception error)
        {
            Console.Error.WriteLine(error.Message);
            return 1;
        }
    }

    private static string FindGameRoot()
    {
        var steam = Registry.GetValue(@"HKEY_CURRENT_USER\Software\Valve\Steam", "SteamPath", null) as string;
        if (String.IsNullOrEmpty(steam))
            throw new InvalidOperationException("无法检测 Steam。请使用 -GameRoot 指定游戏目录。");
        var libraries = new List<string> { steam };
        string vdf = Path.Combine(steam, @"steamapps\libraryfolders.vdf");
        if (File.Exists(vdf))
            foreach (Match item in Regex.Matches(File.ReadAllText(vdf), @"""path""\s*""([^""]+)"""))
                libraries.Add(item.Groups[1].Value.Replace(@"\\", @"\"));
        var games = libraries
            .Select(library => Path.GetFullPath(Path.Combine(library, @"steamapps\common\Left 4 Dead 2")))
            .Where(root => File.Exists(Path.Combine(root, "left4dead2.exe")))
            .Distinct(StringComparer.OrdinalIgnoreCase).ToArray();
        if (games.Length != 1)
            throw new InvalidOperationException("未找到唯一的游戏目录。请使用 -GameRoot 指定游戏目录。");
        return games[0];
    }

    private static string Hash(string path)
    {
        using (var stream = File.OpenRead(path))
        using (var sha = SHA256.Create())
            return BitConverter.ToString(sha.ComputeHash(stream)).Replace("-", "");
    }

    private static void VerifyHash(string path, string expected)
    {
        if (!File.Exists(path) || !String.Equals(Hash(path), expected, StringComparison.OrdinalIgnoreCase))
            throw new InvalidOperationException("校验失败：" + path);
    }

    private static void EnsureClosed(string root)
    {
        foreach (string name in ProcessNames)
        {
            foreach (var process in Process.GetProcessesByName(name))
            using (process)
            {
                string path;
                try { path = process.MainModule.FileName; }
                catch (InvalidOperationException) { if (process.HasExited) continue; throw; }
                if (path.StartsWith(root.TrimEnd('\\') + "\\", StringComparison.OrdinalIgnoreCase))
                    throw new InvalidOperationException("请先正常退出游戏并等待查询助手退出。");
            }
        }
    }

    private static void VerifyCoreFormat(string path)
    {
        using (var reader = new BinaryReader(File.OpenRead(path)))
        {
            if (reader.BaseStream.Length < 256 || reader.ReadUInt16() != 0x5a4d)
                throw new InvalidOperationException("核心不是 Windows DLL。");
            reader.BaseStream.Position = 60;
            int offset = reader.ReadInt32();
            if (offset < 64 || offset > reader.BaseStream.Length - 24)
                throw new InvalidOperationException("核心不是受支持的 x86 DLL。");
            reader.BaseStream.Position = offset;
            if (reader.ReadUInt32() != 0x4550 || reader.ReadUInt16() != 0x14c)
                throw new InvalidOperationException("核心不是受支持的 x86 DLL。");
            reader.BaseStream.Position = offset + 22;
            if ((reader.ReadUInt16() & 0x2000) == 0)
                throw new InvalidOperationException("核心不是受支持的 x86 DLL。");
        }
    }

    internal static void Apply(string mode, string root, Release release, string packageRoot)
    {
        string core = Path.Combine(root, "skeeto.dll");
        string runtime = Path.Combine(root, "ServerPlusF4");
        string query = Path.Combine(runtime, QueryName);
        string backups = Path.Combine(runtime, "backup");
        string receipt = Path.Combine(backups, "original-v026.sha256");
        string current = Hash(core);
        string currentQuery = File.Exists(query) ? Hash(query) : "-";

        if (mode == "STATUS")
        {
            Console.WriteLine("GameRoot: " + root);
            Console.WriteLine("CoreSha256: " + current);
            Console.WriteLine("PackageInstalled: " + (current == release.CoreSha256));
            Console.WriteLine("HelperVerified: " + (currentQuery == release.QuerySha256));
            Console.WriteLine("RollbackAvailable: " + File.Exists(receipt));
            return;
        }
        if (mode != "INSTALL" && mode != "ROLLBACK")
            throw new InvalidOperationException("安装模式应为 Install、Status 或 Rollback。");

        EnsureClosed(root);
        bool install = mode == "INSTALL";
        string newCore = Path.Combine(packageRoot, @"payload\ServerPlusF4Core.dll");
        string newQuery = Path.Combine(packageRoot, "payload", QueryName);
        if (install)
        {
            VerifyHash(newCore, release.CoreSha256);
            VerifyHash(newQuery, release.QuerySha256);
            VerifyCoreFormat(newCore);
            if (current == release.CoreSha256 && currentQuery == release.QuerySha256)
            {
                VerifyHash(query, release.QuerySha256);
                Console.WriteLine("此安装包已安装并核验。");
                return;
            }
            if (current != release.CoreSha256 && !release.SupportedCoreHashes.Contains(current, StringComparer.OrdinalIgnoreCase))
                throw new InvalidOperationException("当前核心不在支持范围内。文件未更新。SHA-256 " + current);
            if (currentQuery != "-" && currentQuery != release.QuerySha256 && !release.SupportedQueryHashes.Contains(currentQuery))
                throw new InvalidOperationException("当前查询助手不在支持范围内。文件未更新。SHA-256 " + currentQuery);
            Directory.CreateDirectory(backups);
        }
        else if (current != release.CoreSha256 || currentQuery != release.QuerySha256 || !File.Exists(receipt))
        {
            throw new InvalidOperationException("当前核心与本安装包不符，或找不到对应的回滚记录。");
        }

        using (File.Open(Path.Combine(runtime, "install.lock"), FileMode.OpenOrCreate, FileAccess.ReadWrite, FileShare.None))
        {
            EnsureClosed(root);
            VerifyHash(core, current);
            VerifyHelper(query, currentQuery);
            if (install)
            {
                // When repairing a package with its core already in place, keep its pre-install pair.
                if (current != release.CoreSha256 || !File.Exists(receipt))
                {
                    string original = Path.Combine(backups, current + ".dll");
                    CopyIfMissing(core, original, current);
                    if (currentQuery != "-")
                        CopyIfMissing(query, Path.Combine(backups, currentQuery + ".exe"), currentQuery);
                    WriteReceipt(receipt, current + Environment.NewLine + currentQuery);
                }
                ReplacePair(root, core, query, backups, current, currentQuery, newCore, newQuery,
                    release.CoreSha256, release.QuerySha256);
                Console.WriteLine("已安装 F4 增强服务器列表 V" + release.Version + "。");
            }
            else
            {
                string[] pair = File.ReadAllLines(receipt);
                if (pair.Length != 2 || (pair[0] != release.CoreSha256 && !release.SupportedCoreHashes.Contains(pair[0])) ||
                    (pair[1] != "-" && pair[1] != release.QuerySha256 && !release.SupportedQueryHashes.Contains(pair[1])))
                    throw new InvalidOperationException("回滚记录与支持的核心哈希不符。");
                ReplacePair(root, core, query, backups, current, currentQuery,
                    Path.Combine(backups, pair[0] + ".dll"), Path.Combine(backups, pair[1] + ".exe"), pair[0], pair[1]);
                Console.WriteLine("已恢复安装前的核心与助手状态。收藏、缓存和备份仍保存在 ServerPlusF4 目录。");
            }
        }
    }

    private static string StagePath(string path)
    {
        return Path.Combine(Path.GetDirectoryName(path), "ServerPlusF4-" + Guid.NewGuid().ToString("N") + ".tmp");
    }

    private static void CopyIfMissing(string source, string destination, string expected)
    {
        if (!File.Exists(destination))
        {
            string staged = StagePath(destination);
            try
            {
                File.Copy(source, staged);
                VerifyHash(staged, expected);
                File.Move(staged, destination);
            }
            finally { File.Delete(staged); }
        }
        VerifyHash(destination, expected);
    }

    private static void WriteReceipt(string receipt, string current)
    {
        string staged = StagePath(receipt);
        try
        {
            File.WriteAllText(staged, current);
            if (File.Exists(receipt))
                File.Replace(staged, receipt, null);
            else
                File.Move(staged, receipt);
        }
        finally { File.Delete(staged); }
    }

    private static void VerifyHelper(string path, string expected)
    {
        if (expected != "-") VerifyHash(path, expected);
        else if (File.Exists(path)) throw new InvalidOperationException("查询助手已变更，请重新检查。");
    }

    private static void ReplacePair(string root, string core, string query, string backups,
        string current, string currentQuery, string newCore, string newQuery, string expected, string expectedQuery)
    {
        string staged = StagePath(core), helper = StagePath(query);
        string previous = Path.Combine(backups, "previous-" + Guid.NewGuid().ToString("N"));
        bool helperChanged = false, coreChanged = false;
        try
        {
            File.Copy(newCore, staged);
            VerifyHash(staged, expected);
            if (expectedQuery != "-")
            {
                File.Copy(newQuery, helper);
                VerifyHash(helper, expectedQuery);
            }
            EnsureClosed(root);
            VerifyHash(core, current);
            VerifyHelper(query, currentQuery);
            if (currentQuery != expectedQuery)
            {
                if (expectedQuery == "-") File.Move(query, previous + ".exe");
                else if (currentQuery == "-") File.Move(helper, query);
                else File.Replace(helper, query, previous + ".exe");
                helperChanged = true;
            }
            VerifyHelper(query, expectedQuery);
            if (current != expected)
            {
                File.Replace(staged, core, previous + ".dll");
                coreChanged = true;
            }
            VerifyHash(core, expected);
            VerifyHelper(query, expectedQuery);
        }
        catch
        {
            if (coreChanged) File.Replace(previous + ".dll", core, null);
            if (helperChanged)
            {
                if (currentQuery == "-") File.Move(query, previous + ".exe");
                else if (expectedQuery == "-") File.Move(previous + ".exe", query);
                else File.Replace(previous + ".exe", query, null);
            }
            throw;
        }
        finally { File.Delete(staged); File.Delete(helper); }
    }
}
