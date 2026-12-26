$ErrorActionPreference='Stop'
$out=Join-Path $PSScriptRoot 'native-work\out'
$core=Join-Path $out 'server-plus-f4-v021.dll'
$query=Join-Path $out 'ServerPlusF4\ServerPlusF4Query21.exe'
$hash=(Get-FileHash -LiteralPath $core).Hash
if($hash -ne [IO.File]::ReadAllText("$core.sha256").Trim()){throw 'Run the matching native Tests target before packaging.'}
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
    version='0.21'
    requiredSkeeto='2.3.1'
    supportedCoreHashes=@(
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
& "$env:windir\Microsoft.NET\Framework\v4.0.30319\csc.exe" /nologo /codepage:65001 /target:exe /platform:anycpu /reference:System.Runtime.Serialization.dll "/out:$installerExe" (Join-Path $installer 'Install-F4.cs') $manifestSource
if($LASTEXITCODE){throw 'Could not build the Windows installer.'}
$upstream=Join-Path $PSScriptRoot 'native-work\upstream'
Copy-Item -LiteralPath (Join-Path $upstream 'LICENSE') -Destination $package
Copy-Item -LiteralPath (Join-Path $upstream 'README.md') -Destination (Join-Path $package 'UPSTREAM-NOTICE.md')
$managed='Browser','Probe','Lists','MapCatalog','Details','Campaigns','CampaignLibrary','Covers','Refresh','Snapshot','BrowseTools','MenuWindow','NativeCapture','NativePreview','ServerRules','MissingReplies','FirstScreen','CoverCache'
$managed+=@('WorkshopQuery','WorkshopCatalog','MapUpdate')
$native='GroupLevel','GroupMaps','NativePaths','NativeFavorites','NativeInput','NativePanel','NativePreview','NativeSnapshot','PreviewPaint'
$files=@($managed | ForEach-Object {"$_.cs"})
$files+=@($native | ForEach-Object {"$_.h"})
$files+=@('NativeOfflineTest.cpp','NativePanelTest.cpp','Build.ps1','BuildNative.ps1','Pack-F4.ps1','BUILD-F4.md','installer')
foreach($name in $files){Copy-Item -LiteralPath (Join-Path $PSScriptRoot $name) -Destination $source -Recurse}
$upstreamCopy=Join-Path $source 'native-work\upstream'
[void][IO.Directory]::CreateDirectory($upstreamCopy)
foreach($name in 'README.md','VERSION.txt','LICENSE'){Copy-Item -LiteralPath (Join-Path $upstream $name) -Destination $upstreamCopy}
& robocopy.exe (Join-Path $upstream 'src') (Join-Path $upstreamCopy 'src') /E /XJ /R:0 /W:0 /NFL /NDL /NJH /NJS /NP /XD obj /XF *.exe *.dll *.bin *.cfg
if($LASTEXITCODE -ge 8){throw 'Could not prepare the corresponding source archive.'}
Compress-Archive -Path (Join-Path $source '*') -DestinationPath (Join-Path $package 'Source.zip')
$archive=Join-Path $out 'ServerPlus-F4-v0.21-Setup-r2.zip'
Compress-Archive -Path (Join-Path $package '*') -DestinationPath $archive -Force
Get-FileHash -LiteralPath $archive | Format-List Hash,Path
