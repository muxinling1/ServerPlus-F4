# Core domain layout

This is the directory map for `src/skeeto/core/`. For specific owners and entry points, see the [module map](../../../docs/agent-guides/module-performance-and-structure.md). The [project rules](../../../AGENTS.md) define the ownership and verification requirements.

## Where code belongs

| Path | Responsibility |
| --- | --- |
| `bus/` | Host composition: engine hook wiring, lifecycle, event and Paint dispatch, and launch/shutdown order. Feature state and policy belong to their owners. |
| `bus/commands/` | Engine command registration and command adapters. |
| `bus/helpers/` | Engine, memory-read, and Surface adapters. |
| `chapstats/` | Chapter records, score, checkpoint reads, panel data, and settlement. |
| `clientux/` | Client-side features; subdomains below own their behavior and runtime state. |
| `clientux/combat/` | Damage events and feedback (including its asset catalog and selection), damage numbers, special-infected health, and throw feedback. |
| `clientux/listen/` | Listen-server runtime, director features, and the AI Smoker spawn gate. |
| `clientux/loading/` | Fast Load controllers, experiments, game-thread pump and load timing. Menu and settings use their owner-facing interfaces. |
| `clientux/music/` | Gameplay music policy, including saferoom and last-survivor triggers and presentation. |
| `clientux/scan/` | Client-side entity discovery and world outlines. |
| `clientux/system/` | Legacy client runtime, including audio, event wiring, and gameplay options. Do not treat it as the default home for unrelated new features. |
| `hud/` | In-game presentation and its display-specific state. |
| `hud/ammo/` | Ammo/map HUD settings consumers and the separate overlay window and renderer. |
| `hud/satellite/` | HUD host and small HUDs, including elimination counters and persistence, clock, NetGraph, and Cache Offload HUD. |
| `hud/signal/` | SIGNAL survivor HUD layout, procedural artwork, and presentation lifecycle. |
| `hud/team/` | Teammate data and cards, mate alerts, and equipment icon selection and rendering. Icon rendering does not own the teammate roster or inventory cache. |
| `hud/world/` | Map, route, director, boss, and world notices. World notice badge rendering lives in `skeeto_world_notice.cpp`; preset materials are tracked in Skeeto-Assets under `assets/materials/skeeto/world_notice/`. |
| `killfeed/` | Kill feed events, presentation, and configuration normalization. |
| `menu/` | Settings menu shell and feature pages. |
| `menu/pages/` | Feature pages and their action handlers. |
| `menu/shell/` | Page routing, navigation, input, search, and shared menu painting. |
| `nativeui/` | Adaptation and management of the game's native UI. |
| `navigation/` | Minimap, route and supply radar orchestration; `navigation/skeeto_navigation/` holds the algorithms, domain internals, and artwork data. |
| `platform/` | Source/Windows adapters and shared infrastructure for GAME/VPK files, media playback, plugins, Steam services and cache IPC. Keep feature policy and feature-only state in the owning domain. |
| `settings/` | Registered module persistence, INI read/write, and deferred-save scheduling. Modules own their actual behavior and state. |
| `shared/` | Thin cross-domain types and light infrastructure; no feature implementation. |
| `tab/` | Enhanced TAB board, input, avatar cache, and panel presentation. |
| `ui_esc/` | Custom ESC menu and editor. |
| `ui_main/` | Main menu, editor, and companion services. |
| `view/` | Viewmodel, TPS aim, first-person body/freecam, and crosshair runtime. |

New features may need a new domain or a different boundary. Keep code with the module that owns its state and cleanup, not whichever directory has similar-looking files. Update this table when a first-level domain or a second-level directory with C++ implementations is added or moved.

## Includes and build registration

- Use paths relative to `core/`, for example `#include "menu/pages/skeeto_elim_menu.h"`. Do not add individual domain directories to the compiler include search path.
- Exceptions: the Plugin SDK header is resolved from `plugin_sdk/include/`; the generated version header stays at the `core/` root; WinINet also has a generated include directory.
- Regenerate or check the `ClCompile` list with `python tools/generate_core_sources.py [--check]`. It follows `core/**/*.cpp`; do not edit its generated project block by hand. The package source mirror is curated separately and is not the compile list.
- Offline fixtures use the single `core/` include root. See [offline tests](../../../tools/OFFLINE_TESTS.md) for verification entry points; use `skeeto_core_paths` to resolve actual owners in existing fixtures.

## `*_bus_externs.h`

- Host/command adapters may include their matching bridge. A feature implementation TU may include its own bridge when it defines the declarations.
- Business code must not import another domain's bridge. Use the owning module's narrow public header. A colocated transitional bridge may forward to that header with one `#include`; do not add broad extern lists for new features.
- Run `python tools/check_core_dependencies.py --check` to enforce Core-relative paths, the bridge rule, Shared/Platform dependency direction, and unconditional literal include cycles. Conditional cycle candidates are advisory.
