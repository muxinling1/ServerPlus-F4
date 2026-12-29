# 构建 Server Plus F4 v0.27

源码包含 Skeeto 2.3.1 的相关上游源码和 Server Plus 修改。上游许可证及版本信息在 native-work/upstream 下。构建用现有的 Windows x86 MSVC 14.44.35207、Windows SDK 10.0.26100.0 和 Windows .NET Framework 4.x。工具链不随源码分发，BuildNative.ps1 的 Tools 参数接收包含 VC 与 SDK 的工具目录。

```powershell
.\Build.ps1
.\BuildNative.ps1 -Tools 'E:\BuildTools' -Target Core
.\BuildNative.ps1 -Tools 'E:\BuildTools' -Target Hub
.\BuildNative.ps1 -Tools 'E:\BuildTools' -Target Tests -LiveGame 'E:\SteamLibrary\steamapps\common\Left 4 Dead 2'
.\Pack-F4.ps1
```

Core 构建上游对象与资源。Hub 在临时生成源码中接入原生服务器列表，输出 server-plus-f4-v021.dll。Tests 使用隔离设置与缓存，完成时为核心写入构建测试哈希。Pack-F4.ps1 需要该哈希，编译 Windows 安装程序 Install-F4.exe，并把安装包输出到 native-work/out。源码归档不含工具、测试名单、收藏、可执行产物或原版核心。

启动查询助手时，DLL 从宿主可执行文件所在目录推导游戏路径，并把游戏目录设为后台的工作目录。助手可执行文件放在 ServerPlusF4，状态放在同一子目录的 data 下。上游按游戏版本维护的加载逻辑沿用现有兼容要求。

发布版助手依赖 .NET Framework 4.x 的 System.Web.Extensions。打包独立构建产物时，使用 Pack-F4.ps1 -CoreFile <DLL 路径> -HelperFile <EXE 路径>，核心旁需有与该文件对应的测试记录 .sha256。

## 离线测试

```powershell
.\BuildNative.ps1 -Target Offline -Tools 'E:\BuildTools'
```

一次运行检查名单、缓存格式、筛选、加入确认、地图更新和原版地图补全。C# 专项检查地图更新续查、网页核对轮转及安装器修复和回滚。每次在 `native-work/out/offline` 下使用独立目录保存模拟名单、安装测试数据和日志。游戏、Steam 和已有名单都无需准备。需要使用 Zig 的链接器时，追加 `-Zig 'E:\Tools\zig.exe'`。

查询助手的离线地图测试见[地图资料测试说明](docs/map-catalog-update.md)。正式发布需要的联网测试和核心校验记录由 `-Target Tests` 生成。

预发布可使用 `Pack-F4.ps1 -OfflinePreview -Tools <工具目录> -Zig <zig.exe 路径>`。该命令从当前源码构建核心和助手，运行离线测试和组服对照测试，再生成安装包和 SHA-256 校验文件。需要已有的 Core 对象和资源。

## 原版组服地图字段探测

```powershell
.\BuildNative.ps1 -Target MapCompareTest -Tools 'E:\BuildTools'
.\BuildNative.ps1 -Target MapCompare -Tools 'E:\BuildTools'
```

第一个命令只运行模拟组服的离线测试。第二个命令复用 Core 的对象文件和资源，在 `native-work/out/map-compare/<构建编号>` 生成独立的探测 DLL。需要 Zig 时给两个命令都加上 `-Zig 'E:\Tools\zig.exe'`。

1. 退出游戏，备份当前 `skeeto.dll`。将探测 DLL 复制到游戏根目录并命名为 `skeeto.dll`。沿用已经安装的 F4 查询助手，保留构建目录供报告写入。
2. 启动游戏，打开 **F4 → 服务器游玩记录 → 增强服务器列表**。等实时名单就绪后停留至少 8 秒。期间不要刷新、切换列表或加入服务器。
3. 单击一台运行本机未安装的第三方战役的服务器，停留 3 秒。记下地图名、本地安装提示以及现有下载按钮是否可用。再单击一台官方地图服务器，停留 3 秒。若出现自动刷新，等新名单稳定后重做这两次选择。
4. 退出游戏，恢复备份的核心。查看探测 DLL 原构建目录里的 TSV 文件。文件名前两段是游戏进程号和名单版本，只有两段都相同的文件才能用行号对照。

名单就绪后立即、1.5 秒、6 秒分别生成 `pass1-row0`、`pass2-row0`、`pass3-row0`。单击有响应的服务器后约 0.5 秒和 2.5 秒分别生成 `pass4-rowN` 和 `pass5-rowN`。N 是原始名单行号，排序和翻页后可能与屏幕位置不同。重复选择同一行会更新该行的报告。

每份报告前两行是统计，第三行开始是地图明细。先确认 `state=ok`，再看 `match` 和 `comparison`。`unmatched` 表示没有匹配的原版组服，`ambiguous` 表示同一地址有冲突，二者都不能用来判断字段是否缺失。

| 字段 | 含义 |
| --- | --- |
| `mission` | 是否找到 Game/MissionInfo |
| `website` | missing 缺字段，empty 空值，other 无法识别，workshop 和 gamemaps 为可识别的页面格式 |
| `page_id` | 从可识别页面提取的数字 ID |
| `workshopid` | 原版单独提供的工坊 ID，空白表示缺字段，zero_or_invalid 表示零或无效 |
| `version_present`、`author_present` | 只记录字段是否存在 |
| `builtin` | 1 表示原版标为内置，0 表示原版标为非内置，空白表示缺字段 |

探测只读原版组服缓存，不写入地图索引。报告不输出服务器名、地址、原始链接、作者或版本原文。页面格式识别成功后仍需另行核对版本和分包。
