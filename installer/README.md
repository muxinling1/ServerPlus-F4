# Server Plus F4 V0.21 安装包

适用于 Windows 上的《求生之路 2》和已安装的 Skeeto 2.3.1。安装器按核心文件哈希判定兼容性。此包是 Server Plus 的修改版核心安装包，与 Skeeto 官方发布和独立插件分开。

## 安装

1. 完整解压 ZIP。正常退出游戏和查询助手。
2. 双击 `Install.cmd`。可以从 V0.20 便携版直接升级。安装器会从 Steam 库查找游戏目录。存在多个安装目录或自动检测失败时，在已经解压的目录里运行下列命令，并将路径换成自己的游戏目录。

   ```powershell
   powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File .\Install-F4.ps1 -Mode Install -GameRoot 'E:\SteamLibrary\steamapps\common\Left 4 Dead 2'
   ```

3. 启动 Steam 与游戏，进入 **F4 → 服务器游玩记录 → 增强服务器列表**。需要 Steam 登录并加入有组服的 Steam 组。

安装器会先备份现有核心，再替换 `skeeto.dll` 并安装后台。收藏、缓存和刷新设置保存在游戏目录下的 `ServerPlusF4\data`。全新安装使用新收藏和设置，已有开发版资料不会被自动复制。原生版可查找在线地图资料及封面，测试时可以先检查官方地图的本地封面。

## 回滚

正常退出游戏与查询助手，双击 `Rollback.cmd`。也可运行同一 PowerShell 命令，改为 `-Mode Rollback`。回滚会校验当前核心和备份，然后恢复安装前的核心。回滚保留缓存、收藏及备份。如果其他更新已经替换了核心，安装器会停止并提示。

## 自测

打开名单，选中「黑色狂欢节 · 高速公路」，检查「高速公路」下一行是否显示 `Dark Carnival - Highway`。

构建源码见随包的 `Source.zip`。上游版权说明与 GPL-3.0 文本见 `UPSTREAM-NOTICE.md` 和 `LICENSE`。安装包不包含 Steam、游戏资源包或其他玩家的数据。
