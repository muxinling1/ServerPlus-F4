param(
    [Parameter(Mandatory)][string]$OutputDirectory,
    [Parameter(Mandatory)][string[]]$QuerySources
)
$ErrorActionPreference='Stop'
$sourceRoot=Split-Path -Parent $PSScriptRoot
$out=(Resolve-Path -LiteralPath $OutputDirectory).Path
$framework=Join-Path $env:windir 'Microsoft.NET\Framework\v4.0.30319'
$useRoslyn=$PSVersionTable.PSEdition -eq 'Core' -and (Test-Path "$PSHOME\Microsoft.CodeAnalysis.CSharp.dll")
if($useRoslyn){[void][Reflection.Assembly]::Load('Microsoft.CodeAnalysis.CSharp')}

function Build-Test([string]$Name,[string[]]$Sources,[string[]]$Libraries){
    $exe=Join-Path $out "$Name.exe"
    if(!$useRoslyn){
        $references=$Libraries | ForEach-Object { "/reference:$framework\$_.dll" }
        & "$framework\csc.exe" /nologo /codepage:65001 /target:exe /platform:anycpu "/main:$Name" /define:BROWSER,F4_PACKAGE "/out:$exe" @references @Sources
        if($LASTEXITCODE){throw "Could not compile $Name"}
        return
    }
    $references=[Collections.Generic.List[Microsoft.CodeAnalysis.MetadataReference]]::new()
    foreach($library in @('mscorlib','System','System.Core')+$Libraries){
        $references.Add([Microsoft.CodeAnalysis.MetadataReference]::CreateFromFile("$framework\$library.dll"))
    }
    $parse=[Microsoft.CodeAnalysis.CSharp.CSharpParseOptions]::Default.WithPreprocessorSymbols([string[]]@('BROWSER','F4_PACKAGE'))
    $trees=[Collections.Generic.List[Microsoft.CodeAnalysis.SyntaxTree]]::new()
    foreach($source in $Sources){
        $trees.Add([Microsoft.CodeAnalysis.CSharp.CSharpSyntaxTree]::ParseText([IO.File]::ReadAllText($source),$parse,$source))
    }
    $options=[Microsoft.CodeAnalysis.CSharp.CSharpCompilationOptions]::new([Microsoft.CodeAnalysis.OutputKind]::ConsoleApplication).WithMainTypeName($Name)
    $compilation=[Microsoft.CodeAnalysis.CSharp.CSharpCompilation]::Create($Name,$trees,$references,$options)
    $stream=[IO.MemoryStream]::new()
    try{
        $result=$compilation.Emit($stream)
        if(!$result.Success){throw ($result.Diagnostics -join [Environment]::NewLine)}
        [IO.File]::WriteAllBytes($exe,$stream.ToArray())
    }finally{$stream.Dispose()}
}

$mapSources=@($QuerySources | ForEach-Object { Join-Path $sourceRoot $_ })
$mapSources+=Join-Path $PSScriptRoot 'MapUpdateTest.cs'
Build-Test 'MapStudyTest' $mapSources @('System.Security','System.Web.Extensions','System.Drawing','System.Windows.Forms','System.Xml')

$manifestStub=Join-Path $out 'TestPackageManifest.cs'
[IO.File]::WriteAllText($manifestStub,'internal static class PackageManifest { internal const string Sha256 = ""; }')
Build-Test 'InstallerTest' @("$sourceRoot\installer\Install-F4.cs","$PSScriptRoot\InstallerTest.cs",$manifestStub) @('System.Runtime.Serialization','System.Xml')

# Host the .NET Framework tests in an application domain rooted at the fixture folder.
$run=@'
$ErrorActionPreference='Stop'
$ProgressPreference='SilentlyContinue'
$folder=(Get-Location).ProviderPath
$setup=New-Object System.AppDomainSetup
$setup.ApplicationBase=$folder
foreach($name in 'MapStudyTest','InstallerTest'){
    $domain=[AppDomain]::CreateDomain($name,$null,$setup)
    try{
        $code=$domain.ExecuteAssembly([IO.Path]::Combine($folder,$name+'.exe'),[string[]]@($folder))
        if($code){exit $code}
    }finally{[AppDomain]::Unload($domain)}
}
exit 0
'@
$command=[Convert]::ToBase64String([Text.Encoding]::Unicode.GetBytes($run))
$log=Join-Path $out 'offline-managed.log'
Push-Location -LiteralPath $out
try{
    & "$env:windir\System32\WindowsPowerShell\v1.0\powershell.exe" -NoLogo -NoProfile -NonInteractive -EncodedCommand $command *> $log
    if($LASTEXITCODE){
        Get-Content -LiteralPath $log
        throw "Managed offline tests failed. See $log"
    }
    "OK offline-managed.log"
}finally{Pop-Location}
