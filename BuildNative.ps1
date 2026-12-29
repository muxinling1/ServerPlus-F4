param([string]$Tools="$PSScriptRoot\native-work\toolchain",[string]$LiveGame="",[ValidateSet('Core','Hub','Tests','Offline','MapCompare','MapCompareTest')][string]$Target='Core',[string]$Zig="")
$ErrorActionPreference='Stop'
$Tools=(Resolve-Path -LiteralPath $Tools).Path
$root=Join-Path $PSScriptRoot 'native-work'
$src=Join-Path $root 'upstream\src\skeeto'
$vc=Join-Path $Tools 'VC\Tools\MSVC\14.44.35207'
$sdk=Join-Path $Tools 'SDK'
$inc=Join-Path $sdk 'Include\10.0.26100.0'
$bin=Join-Path $vc 'bin\Hostx64\x86'
$rc=Join-Path $sdk 'bin\10.0.26100.0\x64'
$out=Join-Path $root 'out'
$obj=Join-Path $root 'obj'
$probe=$obj
$offline=$Target -in 'Offline','MapCompareTest'
$isolated=$offline -or $Target -eq 'MapCompare' -or ($Target -eq 'Hub' -and $Zig)
if($isolated -and $Zig){$Zig=(Resolve-Path -LiteralPath $Zig).Path}
if($offline){
    $out=Join-Path $out ("offline\"+[Guid]::NewGuid().ToString('N'))
    $probe=$out
}
if($Target -eq 'MapCompare'){
    $out=Join-Path $out ("map-compare\"+[Guid]::NewGuid().ToString('N'))
    $probe=$out
}
if($Target -eq 'Hub' -and $Zig){
    $probe=Join-Path $obj 'map-test'
    $out=Join-Path $out 'map-test'
}
$old=@{}
foreach($k in 'PATH','LIB','INCLUDE','TMP','TEMP','SERVER_PLUS_F4_TEST_GAME'){ $old[$k]=[Environment]::GetEnvironmentVariable($k) }
foreach($p in $out,$probe){[void][IO.Directory]::CreateDirectory($p)}
if(!$offline){
    foreach($p in "$src\obj\cache_host","$root\tmp"){[void][IO.Directory]::CreateDirectory($p)}
}
function Invoke-NativeStep([string]$Tool,[string[]]$Arguments,[string]$Log){
    $file=Join-Path $out $Log
    & $Tool @Arguments *> $file
    if($LASTEXITCODE){
        Get-Content $file -Tail 14
        throw "Step failed. See $file"
    }
    "OK $Log"
}
Push-Location $src
try{
    $flags=@('/nologo','/utf-8','/std:c++17','/EHsc','/MT','/O2','/W3','/DWIN32','/D_CRT_SECURE_NO_WARNINGS','/Icore','/Iplugin_sdk\include')
    if($isolated){
        $flags+=@("/I$vc\include","/I$inc\ucrt","/I$inc\shared","/I$inc\um","/I$inc\winrt")
    }else{
        $env:PATH="$bin;$rc;$env:PATH"
        $env:INCLUDE="$vc\include;$inc\ucrt;$inc\shared;$inc\um;$inc\winrt"
        $env:LIB="$vc\lib\x86;$sdk\ucrt\x86;$sdk\um\x86"
        $env:TEMP=$env:TMP="$root\tmp"
    }
    $flags+="/I$probe"
    if($Target -eq 'Tests'){
        if(!$LiveGame){throw 'Specify -LiveGame with the Steam game directory'}
        $env:SERVER_PLUS_F4_TEST_GAME=(Resolve-Path -LiteralPath $LiveGame).Path
    }
    [IO.File]::WriteAllText("$probe\SnapshotPath.h",'#include "NativePaths.h"')
    if($Target -in 'MapCompare','MapCompareTest'){
        [IO.File]::WriteAllText("$probe\MapComparePath.h","inline constexpr wchar_t mapComparePath[]=LR`"($out)`";",[Text.UTF8Encoding]::new($false))
    }
    $flags+="/I$PSScriptRoot"
    $cl="$bin\cl.exe"
    $baseLibs=@('kernel32.lib','user32.lib','gdi32.lib','winspool.lib','comdlg32.lib','advapi32.lib','shell32.lib','ole32.lib','oleaut32.lib','uuid.lib','odbc32.lib','odbccp32.lib')
    $libPaths=@("/LIBPATH:$vc\lib\x86","/LIBPATH:$sdk\ucrt\x86","/LIBPATH:$sdk\um\x86")
    if($offline){
        if($Target -eq 'MapCompareTest'){$flags+='/DSERVER_PLUS_MAP_COMPARE'}
        $testObject="$out\offline.obj"
        $testExe="$out\offline.exe"
        "Offline test output: $out"
        Invoke-NativeStep $cl ($flags+@('/c',"$PSScriptRoot\NativeOfflineTest.cpp","/Fo$testObject")) 'offline-build.log'
        $linker="$bin\link.exe"
        $linkArgs=@()
        if($Zig){$linker=$Zig;$linkArgs+='lld-link'}
        $linkArgs+=@('/nologo','/MACHINE:X86','/MANIFEST:NO',"/OUT:$testExe",$testObject)
        Invoke-NativeStep $linker ($linkArgs+$libPaths+$baseLibs) 'offline-link.log'
        Push-Location -LiteralPath $out
        try{
            if($Target -eq 'MapCompareTest'){
                Invoke-NativeStep $testExe @('--map-compare') 'offline-map-compare.log'
                return
            }
            Invoke-NativeStep $testExe @('--fixture') 'offline-list.log'
            Invoke-NativeStep $testExe @('--map-update') 'offline-map-update.log'
            Invoke-NativeStep $testExe @('--group-maps') 'offline-group-maps.log'
            Invoke-NativeStep $testExe @('--join') 'offline-join.log'
        }finally{Pop-Location}
        & "$PSScriptRoot\Build.ps1" -OfflineOutput $out
        return
    }
    if($Target -eq 'Core'){
        Invoke-NativeStep $cl ($flags+@('cache_host\skeeto_cache_host.cpp',"/Fo$obj\cache_host.obj",'/Feobj\cache_host\skeeto_cache_host.exe','/link','/LARGEADDRESSAWARE','/MANIFEST:NO')+$baseLibs) 'host.log'
        Invoke-NativeStep "$rc\rc.exe" @('/nologo','/fo',"$obj\skeeto_resources.res",'skeeto_resources.rc') 'resources.log'
    }
    [xml]$project=Get-Content Skeeto.Core.vcxproj -Raw
    $files=@($project.Project.ItemGroup.ClCompile |ForEach-Object {$_.Include}|Where-Object {$_})
    if($files.Count -lt 200){throw 'Missing compilation units'}
    if($Target -eq 'Tests'){
        Set-Location -LiteralPath $out
        Invoke-NativeStep $cl ($flags+@('/DSERVER_PLUS_TEST',"$PSScriptRoot\NativePanelTest.cpp","/Fo$obj\panel_test.obj","/Fe$out\panel_test.exe",'/link','/MANIFEST:NO')+$baseLibs) 'test-build.log'
        & "$out\panel_test.exe"
        if($LASTEXITCODE){throw 'Panel checks failed'}
        & "$out\panel_test.exe" --warm
        if($LASTEXITCODE){throw 'Warm-start checks failed'}
        $candidate="$out\server-plus-f4-v021.dll"
        if((Get-Item $candidate).LastWriteTimeUtc -lt (Get-Item "$PSScriptRoot\NativePanel.h").LastWriteTimeUtc){throw 'Rebuild Hub before tests'}
        [IO.File]::WriteAllText("$candidate.sha256",(Get-FileHash $candidate).Hash)
        return
    }
    $flags+=@('/Oy-','/wd4100','/wd4244','/wd4458','/wd4996','/c','/MP4')
    $name='baseline'
    if($Target -eq 'Core'){
        "Compiling $($files.Count) x86 translation units"
        Invoke-NativeStep $cl ($flags+@("/Fo$obj\")+$files) 'compile.log'
    }else{
        if(!(Test-Path "$root\out\baseline.dll")){throw 'Build Core first'}
        $name='server-plus-f4-v021'
        $hub=Get-Content core\ui_main\skeeto_mainui_hub.cpp -Raw -Encoding utf8
        $edits=[ordered]@{
            'bool MainUiHubDispatch(int action){'='#include "NativeInput.h"'+[char]10+'#include "PreviewPaint.h"'+[char]10+'static ServerPlus::Panel plusPanel; static ServerPlus::Input plusInput;'+[char]10+'bool MainUiHubDispatch(int action){ if(plusInput.action(plusPanel,g_mainUiPanel,action,g_mainUiMouseMode)){if(plusPanel.joinPressed || plusPanel.doubleJoin){char cmd[64]{};if(plusPanel.connectCommand(cmd)){plusPanel.active=false;plusPanel.clearSelection();plusInput.close();MainUiRestore();EngClientCmdUnrestricted(cmd);}}++g_mainUiTextRevision;return true;}'
            'const int bw=U(312),gap=U(24);'="if(plusPanel.active && registration){if(!g_mainUiUnderlay){plusPanel.tick(GetTickCount());if(plusInput.poll(plusPanel))++g_mainUiTextRevision;}bool changed=plusPanel.sync();changed|=plusPanel.history(g_mainUiHub.recent,g_mainUiHub.recentCount,g_optMainUiRememberServers,g_mainUiHub.revision);changed|=plusPanel.previewTick();if(changed)++g_mainUiTextRevision;}`n  if(plusPanel.draw(x,oy,U,button,text,[&](int px,int py,int pw,int ph){return registration||ServerPlus::paintCover(px,py,pw,ph);})) {if(registration && plusInput.pollSort(plusPanel))++g_mainUiTextRevision;return;}`n  const int bw=U(ServerPlus::headWidth),gap=U(ServerPlus::gap);"
            'MainUiServicesSetWanted(show, query);'='if(plusPanel.active && (g_mainUiPanel!=5 || !g_mainUiDraw || g_mainUiNative)){plusInput.close();plusPanel.active=false;plusPanel.clearSelection();} MainUiServicesSetWanted(show, query);'
            'label,width,g_mainUiHubRowsRevision);'='label,width,plusPanel.active?g_mainUiTextRevision:g_mainUiHubRowsRevision);'
        }
        foreach($anchor in $edits.Keys){
            if([regex]::Matches($hub,[regex]::Escape($anchor)).Count -ne 1){throw "Unexpected source: $anchor"}
            $hub=$hub.Replace($anchor,$edits[$anchor])
        }
        $copy=Join-Path $probe 'hub_probe.cpp'
        [IO.File]::WriteAllText($copy,('#define WIN32_LEAN_AND_MEAN'+[char]10+'#include "NativePanel.h"'+[char]10+$hub),[Text.UTF8Encoding]::new($false))
        $service=Get-Content core\ui_main\skeeto_mainui_services.cpp -Raw -Encoding utf8
        $anchor='void MainUiServicesWorkerPump(){'
        if([regex]::Matches($service,[regex]::Escape($anchor)).Count -ne 1){throw 'Worker hook not found'}
        $service=$service.Replace($anchor,$anchor+'ServerPlus::bridge.pump();')
        $service=$service.Replace('void MainUiServicesShutdown(){','void MainUiServicesShutdown(){ServerPlus::bridge.stop();')
        $service=$service.Replace('#include <Windows.h>',('#include <Windows.h>'+[char]10+'#include "NativeSnapshot.h"'))
        if($Target -eq 'MapCompare'){
            $name='server-plus-f4-map-compare'
            $flags+='/DSERVER_PLUS_MAP_COMPARE'
            $service=$service.Replace('#include "NativeSnapshot.h"',('#include "MapCompare.h"'))
            $service=$service.Replace('ServerPlus::bridge.pump();','ServerPlus::bridge.pump();ServerPlus::MapCompare::pump();')
        }
        [IO.File]::WriteAllText("$probe\service_probe.cpp",$service,[Text.UTF8Encoding]::new($false))
        Invoke-NativeStep $cl ($flags+@("/I$PSScriptRoot",'/Icore\ui_main',"/Fo$probe\service_probe.obj","$probe\service_probe.cpp")) "$name-service.log"
        Invoke-NativeStep $cl ($flags+@("/I$PSScriptRoot",'/Icore\ui_main',"/Fo$probe\hub_probe.obj",$copy)) "$name-hub.log"
    }
    $libs=($project.Project.ItemDefinitionGroup.Link.AdditionalDependencies -split ';')|Where-Object {$_ -like '*.lib'}
    if($isolated){$libs+=$libPaths}
    $objects=$files | ForEach-Object {
        $unit=[IO.Path]::GetFileNameWithoutExtension($_)
        if($Target -ne 'Core' -and $unit -eq 'skeeto_mainui_hub'){return Join-Path $probe 'hub_probe.obj'}
        if($Target -ne 'Core' -and $unit -eq 'skeeto_mainui_services'){return Join-Path $probe 'service_probe.obj'}
        Join-Path $obj ($unit+'.obj')
    }
    $linker="$bin\link.exe"
    $linkArgs=@()
    if($isolated -and $Zig){
        $linker=$Zig
        $linkArgs+='lld-link'
    }
    $linkArgs+=@('/nologo','/DLL','/MACHINE:X86','/MANIFEST:NO','/SUBSYSTEM:WINDOWS','/INCREMENTAL:NO',"/OUT:$out\$name.dll","/IMPLIB:$out\$name.lib","$obj\skeeto_resources.res")
    Invoke-NativeStep $linker ($linkArgs+$libs+$baseLibs+$objects) "$name-link.log"
    Get-FileHash "$out\$name.dll" |Format-List
}finally{
    Pop-Location
    if(!$isolated){foreach($k in $old.Keys){[Environment]::SetEnvironmentVariable($k,$old[$k])}}
}
