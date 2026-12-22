param(
    [ValidateSet('Install','Status','Rollback')][string]$Mode='Status',
    [string]$GameRoot
)
$ErrorActionPreference='Stop'
$release=Get-Content -LiteralPath (Join-Path $PSScriptRoot 'release.json') -Raw | ConvertFrom-Json
function Get-FileSha($path){
    (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash
}
function Assert-Hash($path,$expected){
    if(!(Test-Path -LiteralPath $path -PathType Leaf) -or (Get-FileSha $path) -ne $expected){
        throw "校验失败：$path"
    }
}
function Find-GameRoot {
    $steam=Get-ItemPropertyValue -LiteralPath 'HKCU:\Software\Valve\Steam' -Name SteamPath -ErrorAction SilentlyContinue
    if(!$steam){throw '无法检测 Steam。请使用 -GameRoot 指定游戏目录。'}
    $libraries=@($steam)
    $vdf=Join-Path $steam 'steamapps\libraryfolders.vdf'
    if(Test-Path -LiteralPath $vdf){
        foreach($item in [regex]::Matches((Get-Content -LiteralPath $vdf -Raw),'"path"\s*"([^"]+)"')){
            $libraries+=$item.Groups[1].Value.Replace('\\','\')
        }
    }
    $roots=@($libraries | ForEach-Object {
        $candidate=Join-Path $_ 'steamapps\common\Left 4 Dead 2'
        if(Test-Path -LiteralPath (Join-Path $candidate 'left4dead2.exe')){
            (Resolve-Path -LiteralPath $candidate).Path
        }
    } | Sort-Object -Unique)
    if($roots.Count -ne 1){throw '未找到唯一的游戏目录。请用 -GameRoot 指定要安装的游戏目录。'}
    $roots[0]
}
function Assert-GameClosed {
    if(Get-Process -Name left4dead2,ServerPlusF4Query,ServerPlusF4Query21,ServerPlusLive17,ServerPlusLive21 -ErrorAction SilentlyContinue){
        throw '请先正常退出游戏并等待查询助手退出。'
    }
}
function Assert-PeX86Dll($file){
    $raw=[IO.File]::ReadAllBytes($file)
    if($raw.Length -lt 256 -or [BitConverter]::ToUInt16($raw,0) -ne 0x5a4d){throw '核心不是 Windows DLL。'}
    $offset=[BitConverter]::ToInt32($raw,60)
    if($offset -lt 64 -or $offset -gt $raw.Length-24 -or [BitConverter]::ToUInt32($raw,$offset) -ne 0x4550 -or
       [BitConverter]::ToUInt16($raw,$offset+4) -ne 0x14c -or !(0x2000 -band [BitConverter]::ToUInt16($raw,$offset+22))){
        throw '核心不是受支持的 x86 DLL。'
    }
}
if(!$GameRoot){$GameRoot=Find-GameRoot}
$GameRoot=(Resolve-Path -LiteralPath $GameRoot).Path
foreach($name in 'left4dead2.exe','bin\steam_api.dll','skeeto.dll'){
    if(!(Test-Path -LiteralPath (Join-Path $GameRoot $name) -PathType Leaf)){
        throw "所选目录缺少 $name。请核对游戏位置及 Skeeto 安装。"
    }
}
$core=Join-Path $GameRoot 'skeeto.dll'
$runtimeDirectory=Join-Path $GameRoot 'ServerPlusF4'
$query=Join-Path $runtimeDirectory 'ServerPlusF4Query21.exe'
$backups=Join-Path $runtimeDirectory 'backup'
$receipt=Join-Path $backups 'original-v021.sha256'
$expectedBefore=@($release.supportedCoreHashes)
$current=Get-FileSha $core
if($Mode -eq 'Status'){
    [pscustomobject]@{
        GameRoot=$GameRoot
        CoreSha256=$current
        PackageInstalled=($current -eq $release.coreSha256)
        HelperVerified=((Test-Path -LiteralPath $query -PathType Leaf) -and (Get-FileSha $query) -eq $release.querySha256)
        RollbackAvailable=(Test-Path -LiteralPath $receipt -PathType Leaf)
    }
    return
}
Assert-GameClosed
if($Mode -eq 'Install'){
    $newCore=Join-Path $PSScriptRoot 'payload\ServerPlusF4Core.dll'
    $newQuery=Join-Path $PSScriptRoot 'payload\ServerPlusF4Query21.exe'
    Assert-Hash $newCore $release.coreSha256
    Assert-Hash $newQuery $release.querySha256
    Assert-PeX86Dll $newCore
    if($current -eq $release.coreSha256){
        Assert-Hash $query $release.querySha256
        '此安装包已安装并核验。'
        return
    }
    if($current -notin $expectedBefore){throw "当前核心不在支持范围内。文件未更新。SHA-256 $current"}
    [void][IO.Directory]::CreateDirectory($backups)
}else{
    if($current -ne $release.coreSha256){throw '游戏核心已变化，无法确认当前安装属于此包。'}
    if(!(Test-Path -LiteralPath $receipt -PathType Leaf)){throw '找不到回滚记录。'}
}
$lock=[IO.File]::Open((Join-Path $runtimeDirectory 'install.lock'),[IO.FileMode]::OpenOrCreate,[IO.FileAccess]::ReadWrite,[IO.FileShare]::None)
$staged=$null
try{
    Assert-GameClosed
    Assert-Hash $core $current
    if($Mode -eq 'Install'){
        $original=Join-Path $backups "$current.dll"
        if(!(Test-Path -LiteralPath $original)){[IO.File]::Copy($core,$original,$false)}
        Assert-Hash $original $current
        if(!(Test-Path -LiteralPath $query)){[IO.File]::Copy($newQuery,$query,$false)}
        Assert-Hash $query $release.querySha256
        $pending=Join-Path $backups ('receipt-'+[guid]::NewGuid().ToString('N')+'.tmp')
        [IO.File]::WriteAllText($pending,$current)
        if(Test-Path -LiteralPath $receipt){
            $past=Join-Path $backups ('receipt-'+[guid]::NewGuid().ToString('N')+'.bak')
            [IO.File]::Replace($pending,$receipt,$past)
        }else{[IO.File]::Move($pending,$receipt)}
        $source=$newCore;$expected=$release.coreSha256
    }else{
        $expected=[IO.File]::ReadAllText($receipt).Trim()
        if($expected -notin $expectedBefore){throw '回滚记录与支持的核心哈希不符。'}
        $source=Join-Path $backups "$expected.dll"
        Assert-Hash $source $expected
    }
    $staged=Join-Path $GameRoot ('ServerPlusF4-'+[guid]::NewGuid().ToString('N')+'.tmp')
    [IO.File]::Copy($source,$staged,$false)
    Assert-Hash $staged $expected
    Assert-GameClosed
    Assert-Hash $core $current
    $replaced=Join-Path $backups ('previous-'+[guid]::NewGuid().ToString('N')+'.dll')
    [IO.File]::Replace($staged,$core,$replaced)
    Assert-Hash $core $expected
    if($Mode -eq 'Install'){
        "已安装 F4 增强服务器列表 V$($release.version)。"
    }else{
        '已恢复安装前的核心。收藏、缓存和备份仍保存在 ServerPlusF4 目录。'
    }
}finally{
    if($staged -and (Test-Path -LiteralPath $staged)){Remove-Item -LiteralPath $staged}
    $lock.Dispose()
}
