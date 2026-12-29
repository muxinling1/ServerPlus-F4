param([string]$CoreFile="",[string]$HelperFile="",[switch]$OfflinePreview,
      [string]$Tools="$PSScriptRoot\native-work\toolchain",[string]$Zig="")
$ErrorActionPreference='Stop'
$out=Join-Path $PSScriptRoot 'native-work\out'
$core=Join-Path $out 'server-plus-f4-v021.dll'
$query=Join-Path $out 'ServerPlusF4\ServerPlusF4Query21.exe'
if($CoreFile){$core=(Resolve-Path -LiteralPath $CoreFile).Path}
if($HelperFile){$query=(Resolve-Path -LiteralPath $HelperFile).Path}
if($OfflinePreview){
    if($CoreFile -or $HelperFile){throw 'Build offline previews from the current checkout.'}
    & "$PSScriptRoot\BuildNative.ps1" -Tools $Tools -Zig $Zig -Target Hub
    if($Zig){$core=Join-Path $out 'map-test\server-plus-f4-v021.dll'}
    & "$PSScriptRoot\Build.ps1"
    & "$PSScriptRoot\BuildNative.ps1" -Tools $Tools -Zig $Zig -Target Offline
    & "$PSScriptRoot\BuildNative.ps1" -Tools $Tools -Zig $Zig -Target MapCompareTest
}
$hash=(Get-FileHash -LiteralPath $core).Hash
if(!$OfflinePreview -and $hash -ne [IO.File]::ReadAllText("$core.sha256").Trim()){
    throw 'Run the matching native Tests target before packaging.'
}
$stage=Join-Path $PSScriptRoot ('native-work\release-'+[guid]::NewGuid().ToString('N'))
$package=Join-Path $stage 'package'
$payload=Join-Path $package 'payload'
$source=Join-Path $stage 'source'
[void][IO.Directory]::CreateDirectory($payload)
[void][IO.Directory]::CreateDirectory($source)
Copy-Item -LiteralPath $core -Destination (Join-Path $payload 'ServerPlusF4Core.dll')
Copy-Item -LiteralPath $query -Destination $payload
$installer=Join-Path $PSScriptRoot 'installer'
foreach($name in 'Install.cmd','Rollback.cmd','README.md'){
    Copy-Item -LiteralPath (Join-Path $installer $name) -Destination $package
}
@{
    version='0.27'
    requiredSkeeto='2.3.1'
    supportedQueryHashes=@(
        '4AF778A229ED63BB13F82B79CB7AAB93572055BF366C68C010B1A66BA801D32F',
        '633881A1A608224F722F25571BE2CE6E92C0D15EA22CDE462CC59A4F8D1E2F4A',
        'A6B49382DB577AE43C4919F3990EA5F55B821DAD47161E5E8240490E0E01197F',
        '9EE03CD0FC0D8DCE8559A66752330D07E78DB54E6CAE83545478FE4964CD9B16',
        '8B6ABB313C6C5AE35C7F7537FDD1C44EFC620F9EE62B1BA3DBF7285A85FCD4CE',
        '4310AD37EE07AC65806AE95DD2EE0A335C12CF5D7414EF93C40097700D681BD5',
        'EFA35F2687EDCB23A4077A17B76AEB22E47A4777E2151BF680DF67EF939AB390',
        'DF590FADBC0ED67717B275C7BECCB557C62AF7A664EF9783251DDFDEFD380DF3',
        '7C2E4A8E913B37190AA8690D086BAEC6CFC8FE4D0897214A5523C7C84A7D2E6F',
        'A1D0D29C358C34D3DB681560B298140808037E7A56DF10A7283D950767706C28',
        'B46EC2BF7DA4C1185EFEBC3D47AF91905D36985D1AAD64C45303F0AE91574F5F',
        '4965CF3BCF9C5CE9F8F9087A7044D2E5CDFB27034F3419A47AC356178A98FCAC'
    )
    supportedCoreHashes=@(
        'CCDC3C8FE93D9BDE38A4CB9C6C3F23BF7BBD6822C9F4B712793DF3BFF45D6838',
        '118851E2EB708B341E60FC0618EF87A463C6C88B6C2F9C94DB73F83713391220',
        'ED50C4605F1702C2430A5F505CFA80E9C998B26FA171606408A46BF820F8BB34',
        'F643E916D52EA548C890623639BC1B41264BE9CE59E8A9CBCA0F3F208FEB8C1B',
        '6A3C3FD73FDBAC7EAC8118E11BE8D1F146279F3F57F8147421603BE3C0782988',
        'CAA86B0EF03B53F426A174A10BC86D0EE1CB1B58432F6424992CAA1E788DBB5A',
        '3CECA6F98EE91F2673699E0095432FA3737D72C8B31C88F847A16FE45A5885CE',
        '4B5A5B56F3E0476256C2FF6D4D70275CD8EF07DB29FF16A04F13648008DB1F13',
        'D6D6475C79719F4D2DC090471231A5308EF2C192DA0D7A01685AC8276871BF36',
        'E5133BF326528F134F2DE12412A133FE06BE91C67D0904926864CDA891BAFB47',
        'C3A1C96EE4029C94B0C201654CB1CDA5EFB8EE0DAE497B5E8F3AA06166C08AE0',
        'B7F752E41EDE810A57CF676211792743E487363C380B967E0C89ADE70ACF7C2D',
        '1213A2A51264687897CB085ECEE6FEEA828A0DB2E65CCAF0205F54826BECC11C'
    )
    coreSha256=$hash
    querySha256=(Get-FileHash -LiteralPath $query).Hash
} | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $package 'release.json') -Encoding utf8
$manifestHash=(Get-FileHash -LiteralPath (Join-Path $package 'release.json')).Hash
$manifestSource=Join-Path $stage 'PackageManifest.cs'
[IO.File]::WriteAllText($manifestSource,'internal static class PackageManifest { internal const string Sha256 = "'+$manifestHash+'"; }')
$installerExe=Join-Path $package 'Install-F4.exe'
if($PSVersionTable.PSEdition -eq 'Core' -and (Test-Path "$PSHOME\Microsoft.CodeAnalysis.CSharp.dll")){
    # Compile in memory against .NET Framework, including on hosts with a read-only TEMP.
    [void][Reflection.Assembly]::Load('Microsoft.CodeAnalysis.CSharp')
    $refs=[Collections.Generic.List[Microsoft.CodeAnalysis.MetadataReference]]::new()
    $trees=[Collections.Generic.List[Microsoft.CodeAnalysis.SyntaxTree]]::new()
    foreach($lib in 'mscorlib','System','System.Core','System.Xml','System.Runtime.Serialization'){
        $refs.Add([Microsoft.CodeAnalysis.MetadataReference]::CreateFromFile("$env:windir\Microsoft.NET\Framework\v4.0.30319\$lib.dll"))
    }
    foreach($file in (Join-Path $installer 'Install-F4.cs'),$manifestSource){
        $trees.Add([Microsoft.CodeAnalysis.CSharp.CSharpSyntaxTree]::ParseText([IO.File]::ReadAllText($file)))
    }
    $options=[Microsoft.CodeAnalysis.CSharp.CSharpCompilationOptions]::new([Microsoft.CodeAnalysis.OutputKind]::ConsoleApplication).WithOptimizationLevel([Microsoft.CodeAnalysis.OptimizationLevel]::Release)
    $compilation=[Microsoft.CodeAnalysis.CSharp.CSharpCompilation]::Create('Install-F4',$trees,$refs,$options)
    $stream=[IO.MemoryStream]::new()
    $result=$compilation.Emit($stream)
    if(!$result.Success){throw ($result.Diagnostics -join [Environment]::NewLine)}
    [IO.File]::WriteAllBytes($installerExe,$stream.ToArray())
}else{
& "$env:windir\Microsoft.NET\Framework\v4.0.30319\csc.exe" /nologo /codepage:65001 /target:exe /platform:anycpu /reference:System.Runtime.Serialization.dll "/out:$installerExe" (Join-Path $installer 'Install-F4.cs') $manifestSource
if($LASTEXITCODE){throw 'Could not build the Windows installer.'}
}
$upstream=Join-Path $PSScriptRoot 'native-work\upstream'
Copy-Item -LiteralPath (Join-Path $upstream 'LICENSE') -Destination $package
Copy-Item -LiteralPath (Join-Path $upstream 'README.md') -Destination (Join-Path $package 'UPSTREAM-NOTICE.md')
$managed='Browser','Probe','Lists','MapCatalog','Details','Campaigns','CampaignLibrary','LocalCampaigns','Covers','Refresh','Snapshot','BrowseTools','MenuWindow','NativeCapture','NativePreview','ServerRules','MissingReplies','FirstScreen','CoverCache'
$managed+=@('WorkshopQuery','WorkshopCatalog','MapUpdate')
$native='GroupLevel','GroupMaps','NativePaths','NativeFavorites','NativeInput','NativePanel','NativePreview','NativeSnapshot','PreviewPaint'
$files=@($managed | ForEach-Object {"$_.cs"})
$files+=@($native | ForEach-Object {"$_.h"})
$files+=@('MapCompare.h','NativeOfflineTest.cpp','NativePanelTest.cpp','tests','docs','README.md','LICENSE','UPSTREAM-NOTICE.md','Build.ps1','BuildNative.ps1','Pack-F4.ps1','BUILD-F4.md','installer')
foreach($name in $files){Copy-Item -LiteralPath (Join-Path $PSScriptRoot $name) -Destination $source -Recurse}
$upstreamCopy=Join-Path $source 'native-work\upstream'
[void][IO.Directory]::CreateDirectory($upstreamCopy)
foreach($name in 'README.md','VERSION.txt','LICENSE'){Copy-Item -LiteralPath (Join-Path $upstream $name) -Destination $upstreamCopy}
& robocopy.exe (Join-Path $upstream 'src') (Join-Path $upstreamCopy 'src') /E /XJ /R:0 /W:0 /NFL /NDL /NJH /NJS /NP /XD obj /XF *.exe *.dll *.bin *.cfg
if($LASTEXITCODE -ge 8){throw 'Could not prepare the corresponding source archive.'}
Compress-Archive -Path (Join-Path $source '*') -DestinationPath (Join-Path $package 'Source.zip')
$archive=Join-Path $out 'ServerPlus-F4-v0.27-Setup.zip'
Compress-Archive -Path (Join-Path $package '*') -DestinationPath $archive -Force
$checksum=Get-FileHash -LiteralPath $archive
[IO.File]::WriteAllText("$archive.sha256",($checksum.Hash+'  '+[IO.Path]::GetFileName($archive)+[Environment]::NewLine))
$checksum | Format-List Hash,Path
