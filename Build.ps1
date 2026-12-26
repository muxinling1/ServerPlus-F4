param([string]$OfflineOutput="")
$ErrorActionPreference='Stop'
$sources=@('Browser','Probe','Lists','MapCatalog','Details','Campaigns','CampaignLibrary','LocalCampaigns','Covers','Refresh','Snapshot','BrowseTools','MenuWindow','NativeCapture','NativePreview','ServerRules','MissingReplies','FirstScreen','CoverCache','WorkshopQuery','WorkshopCatalog','MapUpdate') |
    ForEach-Object { "$_.cs" }
if($OfflineOutput){
    & "$PSScriptRoot\tests\Run-ManagedOffline.ps1" -OutputDirectory $OfflineOutput -QuerySources $sources
    return
}
$output=Join-Path $PSScriptRoot "native-work\out\ServerPlusF4\ServerPlusF4Query21.exe"
[void][IO.Directory]::CreateDirectory((Split-Path -Parent $output))
Push-Location -LiteralPath $PSScriptRoot
try {
    & "$env:windir\Microsoft.NET\Framework\v4.0.30319\csc.exe" /nologo /codepage:65001 /target:winexe /platform:x86 "/define:BROWSER,F4_PACKAGE" /reference:System.Security.dll /reference:System.Web.Extensions.dll "/out:$output" @sources
    if ($LASTEXITCODE) { throw 'Server Plus build failed' }
} finally { Pop-Location }
