# Server Plus F4 V0.21

《求生之路 2》的 F4 增强服务器列表。从游戏内 **F4 → 服务器游玩记录 → 增强服务器列表** 打开。安装包面向已安装 Skeeto 2.3.1 的 Windows 玩家，采用集成增强列表的修改版核心及配套查询后台。增强列表和 Skeeto 插件平台中的独立插件是两个入口。

## 功能

- 浏览当前 Steam 账号所属组的服务器，查看服务器名称、模式、地图、人数和延迟。
- 搜索和筛选、收藏、手动或自动刷新、翻页及地图详情。
- 右侧地图预览在中文名称下方显示英文战役及章节名，例如 `Dark Carnival - Highway`。有已知英文名称的第三方战役也会显示。
- 点击「人数」或「延迟」排序，右键点击带箭头的按钮恢复默认顺序。
- 加入前检查服务器响应。刷新期间点「加入服务器」需在刷新完成后再次确认。

## 安装

1. 登录 Steam，确认已安装《求生之路 2》和 Skeeto 2.3.1，然后正常退出游戏。
2. 从 [V0.21 Release](../../releases/tag/v0.21) 下载 `ServerPlus-F4-v0.21-Setup.zip`，完整解压后运行 `Install.cmd`。可以从 V0.20 便携版直接升级。
3. 安装器会检查核心版本、备份当前核心，然后安装修改版 `skeeto.dll` 和查询后台。启动游戏后从 F4 进入。

安装器找不到唯一的游戏目录时，可在解压目录中运行以下命令，将示例路径换成自己的游戏目录。

```powershell
powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File .\Install-F4.ps1 -Mode Install -GameRoot 'E:\SteamLibrary\steamapps\common\Left 4 Dead 2'
```

收藏、缓存和刷新设置位于游戏目录的 `ServerPlusF4\data`。新安装会创建独立数据目录，开发版收藏不会自动迁移。

## 回滚

正常退出游戏和查询后台，在解压目录运行 `Rollback.cmd`。安装器会核验当前核心与备份，恢复安装前的核心并保留收藏和缓存。也可用上面的命令并将 `Install` 换成 `Rollback`。

## 测试与构建

构建与测试方法见 [BUILD-F4.md](BUILD-F4.md)。

本项目基于 Skeeto 2.3.1，作为 Server Plus 修改版发布。上游版权说明见 [UPSTREAM-NOTICE.md](UPSTREAM-NOTICE.md)，许可证见 [LICENSE](LICENSE)。Release 附带对应的源码归档。
