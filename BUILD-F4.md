# 构建 Server Plus F4 v0.26-r1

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
