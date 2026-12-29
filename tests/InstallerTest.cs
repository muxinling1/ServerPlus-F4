using System;
using System.IO;
using System.Security.Cryptography;

internal static class InstallerTest
{
    private const string QueryName = "ServerPlusF4Query21.exe";

    private static void WriteCore(string path, byte marker)
    {
        using (var writer = new BinaryWriter(File.Create(path)))
        {
            writer.BaseStream.SetLength(256);
            writer.Write((ushort)0x5a4d);
            writer.BaseStream.Position = 60;
            writer.Write(64);
            writer.Write(0x4550U);
            writer.Write((ushort)0x14c);
            writer.BaseStream.Position = 86;
            writer.Write((ushort)0x2000);
            writer.Write(marker);
        }
    }

    private static string Hash(string path)
    {
        using (var file = File.OpenRead(path))
        using (var sha = SHA256.Create())
            return BitConverter.ToString(sha.ComputeHash(file)).Replace("-", "");
    }

    private static void Check(bool success, string description)
    {
        if (!success) throw new InvalidDataException(description);
    }

    private static void CheckRepair(string folder, bool sameCore, bool hadAssistant)
    {
        Directory.CreateDirectory(folder);
        string payload = Directory.CreateDirectory(Path.Combine(folder, "payload")).FullName;
        string game = Directory.CreateDirectory(Path.Combine(folder, "game")).FullName;
        string runtime = Directory.CreateDirectory(Path.Combine(game, "ServerPlusF4")).FullName;
        string core = Path.Combine(game, "skeeto.dll");
        string query = Path.Combine(runtime, QueryName);
        string newCore = Path.Combine(payload, "ServerPlusF4Core.dll");
        string newQuery = Path.Combine(payload, QueryName);
        WriteCore(newCore, 2);
        WriteCore(core, sameCore ? (byte)2 : (byte)1);
        if (hadAssistant) File.WriteAllText(query, "old test assistant");
        File.WriteAllText(newQuery, "new test assistant");
        string originalCore = Hash(core), originalQuery = hadAssistant ? Hash(query) : "-";
        var release = new Release {
            Version = "fixture", CoreSha256 = Hash(newCore), QuerySha256 = Hash(newQuery),
            SupportedCoreHashes = new[] { originalCore },
            SupportedQueryHashes = hadAssistant ? new[] { originalQuery } : new string[0]
        };

        Installer.Apply("INSTALL", game, release, folder);
        string receipt = Path.Combine(runtime, "backup", "original-v027.sha256");
        string originalReceipt = File.ReadAllText(receipt);
        Check(originalReceipt == originalCore + Environment.NewLine + originalQuery, "initial rollback pair");
        File.Move(query, Path.Combine(folder, "missing-assistant-fixture.exe"));
        Installer.Apply("INSTALL", game, release, folder);
        Check(Hash(query) == release.QuerySha256, "repair restores the new assistant");
        Check(File.ReadAllText(receipt) == originalReceipt, "repair preserves the receipt");

        Installer.Apply("ROLLBACK", game, release, folder);
        Check(Hash(core) == originalCore &&
            (hadAssistant ? Hash(query) == originalQuery : !File.Exists(query)), "rollback restores the pre-install pair");
    }

    public static int Main(string[] args)
    {
        string root = Path.Combine(Path.GetFullPath(args[0]), "it");
        Check(!Directory.Exists(root), "installer test requires a fresh fixture directory");
        CheckRepair(Path.Combine(root, "upgrade"), false, true);
        CheckRepair(Path.Combine(root, "same-core"), true, true);
        CheckRepair(Path.Combine(root, "fresh"), false, false);
        Console.WriteLine("PASS: repair and rollback preserve the original pair, including same-core upgrades");
        return 0;
    }
}
