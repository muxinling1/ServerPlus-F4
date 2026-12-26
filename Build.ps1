param()
$ErrorActionPreference='Stop'
$output=Join-Path $PSScriptRoot "native-work\out\ServerPlusF4\ServerPlusF4Query21.exe"
[void][IO.Directory]::CreateDirectory((Split-Path -Parent $output))
Push-Location -LiteralPath $PSScriptRoot
try {
    & "$env:windir\Microsoft.NET\Framework\v4.0.30319\csc.exe" /nologo /codepage:65001 /target:winexe /platform:x86 "/define:BROWSER,F4_PACKAGE" /reference:System.Security.dll /reference:System.Web.Extensions.dll "/out:$output" Browser.cs Probe.cs Lists.cs MapCatalog.cs Details.cs Campaigns.cs CampaignLibrary.cs Covers.cs Refresh.cs Snapshot.cs BrowseTools.cs MenuWindow.cs NativeCapture.cs NativePreview.cs ServerRules.cs MissingReplies.cs FirstScreen.cs CoverCache.cs WorkshopQuery.cs WorkshopCatalog.cs MapUpdate.cs
    if ($LASTEXITCODE) { throw 'Server Plus build failed' }
} finally { Pop-Location }
