# Skeeto

<p align="center">
  <img src="docs/LOGO.png" alt="Skeeto" width="360">
</p>

Skeeto is a Left 4 Dead 2 client enhancement platform that adds a large set of functional extensions and improvements.

Copyright (C) 2026 regoists

This program is free software under the [GNU General Public License version 3](LICENSE). You may redistribute and modify it under the terms of GPL-3.0.

Skeeto is an independent project and has no affiliation with or official partnership with Valve.

The name "Skeeto" is reserved for the official version of this repository. Modified versions based on this project must comply with GPL-3.0 when distributed, but must not use the Skeeto name or marks to impersonate the official build.

## Downloads

- **Skeeto Core:** [Download the installer and read the changelog](https://github.com/regoists/Skeeto/releases).
- **Preset Asset Pack (optional):** [See availability and installation instructions](https://github.com/regoists/Skeeto-Assets). Preset assets are versioned and distributed separately from the core.

## Build

Requires the MSVC x86 toolchain from Visual Studio or Build Tools. From the repository root run:

```bat
src\skeeto\build.bat
```

Outputs:

- `runtime/dll/skeeto.dll`: core
- `runtime/bootstrap/wininet.dll`: Steam load entry
- `Skeeto Setup.exe` (via `Skeeto.Setup.vcxproj`): package install / repair / uninstall wizard

Before making changes, read [AGENTS.md](AGENTS.md) and follow its task index into `docs/agent-guides/`. Handoff navigation is in [docs/START_HERE.txt](docs/START_HERE.txt). Domain layout is in [src/skeeto/core/DOMAIN_LAYOUT.md](src/skeeto/core/DOMAIN_LAYOUT.md); file ownership is in the module map under `docs/agent-guides/module-performance-and-structure.md`.

## Directory

| Path | Purpose |
| --- | --- |
| `src/skeeto/` | Source of truth for source code |
| `src/skeeto/core/` | Domain-laid-out feature sources (`DOMAIN_LAYOUT.md`) |
| `src/skeeto/core/bus/skeeto_proxy.cpp` | Thin `DllMain` forwarder into the client runtime |
| `src/skeeto/core/bus/skeeto_client_runtime.cpp` | Host bus: Hooks, Paint/event dispatch, remaining wiring |
| `src/skeeto/build.bat` | MSVC x86 build entry (`Skeeto.Native.proj`) |
| `src/skeeto/Skeeto.*.vcxproj` | MSBuild targets (CacheHost, Core, WinInet, Setup) |
| `tools/generate_core_sources.py` | Registers `core/**/*.cpp` into Core `ClCompile` |
| `runtime/dll/` | Local build output (skeeto.dll only) |
| `runtime/bootstrap/` | Steam load entry wininet.dll |
| `packages/Skeeto-dev/` | Installer package master |
| `Skeeto-Assets/` | Optional, independently cloned [preset asset repository](https://github.com/regoists/Skeeto-Assets); ignored by core Git. |
| `assets/` | Local archives and scratch assets (Git-ignored); not the shared preset source. |
| `tools/` | Build, test, and packaging scripts |
| `docs/START_HERE.txt` | Handoff navigation |
| `docs/agent-guides/` | Topic guides (tracked) |
| `LICENSE` | GNU GPL-3.0 |

## Acknowledgments

Thanks to the [Necola](https://github.com/Punizione/Necola) project and its developer Punizione.
Skeeto was inspired by Necola at the start of the project, and its developer provided substantial help during development.

## 赞助 / Sponsor

如果 Skeeto 对你有帮助，欢迎自愿赞助。感谢支持！

If you find Skeeto useful, you can support the project below. Thank you!

| 微信支付 / WeChat Pay | 支付宝 / Alipay |
| :---: | :---: |
| <a href="packages/Skeeto-dev/Skeeto/Sponsor/wechat.png"><img src="packages/Skeeto-dev/Skeeto/Sponsor/wechat.png" width="240" alt="微信收款码 / WeChat Pay QR code"></a> | <a href="packages/Skeeto-dev/Skeeto/Sponsor/alipay.png"><img src="packages/Skeeto-dev/Skeeto/Sponsor/alipay.png" width="240" alt="支付宝收款码 / Alipay QR code"></a> |
