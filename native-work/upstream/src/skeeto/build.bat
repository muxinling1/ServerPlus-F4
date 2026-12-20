@echo off
setlocal EnableExtensions EnableDelayedExpansion
cd /d "%~dp0"
set "ROOT=%~dp0..\..\"

rem --- MSVC x86 (same ABI as L4D2 / Necola). Do not fall back to MinGW. ---
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" set "VSWHERE=%ProgramFiles%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" (
  echo ERROR: vswhere.exe not found. Install VS 2022 Build Tools with C++ workload.
  exit /b 1
)
set "VSINSTALL="
for /f "usebackq delims=" %%I in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSINSTALL=%%I"
if not defined VSINSTALL (
  echo ERROR: MSVC x86 toolset not found. Install Visual Studio C++ tools ^(x86^).
  exit /b 1
)
call "%VSINSTALL%\VC\Auxiliary\Build\vcvarsall.bat" x86 >nul
if errorlevel 1 (
  echo ERROR: vcvarsall.bat x86 failed
  exit /b 1
)
where cl >nul 2>&1
if errorlevel 1 (
  echo ERROR: cl.exe not on PATH after vcvarsall x86
  exit /b 1
)
echo Using MSVC x86:
cl 2>&1 | findstr /i "Version Compiler"

set "OUT=%ROOT%runtime\dll\skeeto.dll"
set "OUTPKG=%ROOT%packages\Skeeto\dll\skeeto.dll"
rem User-approved post-build deployment target. Keep this explicit and narrow.
rem Game deploy root priority: SKEETO_GAME_ROOT env > build.local.bat.
rem Machine-specific paths belong in build.local.bat (gitignored), not in this shared file.
rem Laptop example only (do not use as shared default): D:\Game\steamapps\common\Left 4 Dead 2
set "GAME_ROOT="
if exist "%~dp0build.local.bat" call "%~dp0build.local.bat"
if defined SKEETO_GAME_ROOT set "GAME_ROOT=%SKEETO_GAME_ROOT%"
if not exist "%ROOT%packages\Skeeto\dll" mkdir "%ROOT%packages\Skeeto\dll"
if not exist "%ROOT%packages\Skeeto\source" mkdir "%ROOT%packages\Skeeto\source"

python "%ROOT%tools\generate_core_sources.py"
if errorlevel 1 exit /b 1
"%VSINSTALL%\MSBuild\Current\Bin\MSBuild.exe" "%~dp0Skeeto.Native.proj" /nologo /verbosity:minimal
if errorlevel 1 exit /b 1

copy /y "%OUT%" "%OUTPKG%" >nul
rem skeeto-source-mirror:begin
rem Curated package mirror. Not every core cpp. New modules stay out of this block.
copy /y "%~dp0skeeto_resources.rc" "%ROOT%packages\Skeeto\source\skeeto_resources.rc" >nul
copy /y "%~dp0core\platform\skeeto_cache_offload.cpp" "%ROOT%packages\Skeeto\source\skeeto_cache_offload.cpp" >nul
copy /y "%~dp0core\platform\skeeto_cache_offload.h" "%ROOT%packages\Skeeto\source\skeeto_cache_offload.h" >nul
copy /y "%~dp0core\shared\skeeto_cache_protocol.h" "%ROOT%packages\Skeeto\source\skeeto_cache_protocol.h" >nul
if not exist "%ROOT%packages\Skeeto\source\cache_host" mkdir "%ROOT%packages\Skeeto\source\cache_host"
copy /y "%~dp0cache_host\skeeto_cache_host.cpp" "%ROOT%packages\Skeeto\source\cache_host\skeeto_cache_host.cpp" >nul
copy /y "%~dp0core\bus\skeeto_proxy.cpp" "%ROOT%packages\Skeeto\source\skeeto_proxy.cpp" >nul
copy /y "%~dp0core\killfeed\skeeto_killfeed_cs2.h" "%ROOT%packages\Skeeto\source\skeeto_killfeed_cs2.h" >nul
copy /y "%~dp0core\killfeed\skeeto_killfeed_cs2_draw.inl" "%ROOT%packages\Skeeto\source\skeeto_killfeed_cs2_draw.inl" >nul
copy /y "%~dp0core\clientux\combat\skeeto_style.cpp" "%ROOT%packages\Skeeto\source\skeeto_style.cpp" >nul
copy /y "%~dp0core\clientux\combat\skeeto_style.h" "%ROOT%packages\Skeeto\source\skeeto_style.h" >nul
copy /y "%~dp0core\platform\skeeto_background.cpp" "%ROOT%packages\Skeeto\source\skeeto_background.cpp" >nul
copy /y "%~dp0core\platform\skeeto_background.h" "%ROOT%packages\Skeeto\source\skeeto_background.h" >nul
copy /y "%~dp0core\shared\skeeto_runtime.h" "%ROOT%packages\Skeeto\source\skeeto_runtime.h" >nul
copy /y "%~dp0core\bus\helpers\skeeto_memread.h" "%ROOT%packages\Skeeto\source\skeeto_memread.h" >nul
copy /y "%~dp0core\clientux\loading\skeeto_fast_load.h" "%ROOT%packages\Skeeto\source\skeeto_fast_load.h" >nul
copy /y "%~dp0core\clientux\loading\skeeto_chapter_read.h" "%ROOT%packages\Skeeto\source\skeeto_chapter_read.h" >nul
copy /y "%~dp0core\clientux\loading\skeeto_vpk_experiments.h" "%ROOT%packages\Skeeto\source\skeeto_vpk_experiments.h" >nul
copy /y "%~dp0core\clientux\loading\skeeto_texture_warmup.h" "%ROOT%packages\Skeeto\source\skeeto_texture_warmup.h" >nul
copy /y "%~dp0core\shared\skeeto_mission.h" "%ROOT%packages\Skeeto\source\skeeto_mission.h" >nul
copy /y "%~dp0core\hud\satellite\skeeto_elim_persist.cpp" "%ROOT%packages\Skeeto\source\skeeto_elim_persist.cpp" >nul
copy /y "%~dp0core\hud\satellite\skeeto_elim_persist.h" "%ROOT%packages\Skeeto\source\skeeto_elim_persist.h" >nul
copy /y "%~dp0core\platform\skeeto_career.cpp" "%ROOT%packages\Skeeto\source\skeeto_career.cpp" >nul
copy /y "%~dp0core\platform\skeeto_career.h" "%ROOT%packages\Skeeto\source\skeeto_career.h" >nul
copy /y "%~dp0core\platform\skeeto_workshop.cpp" "%ROOT%packages\Skeeto\source\skeeto_workshop.cpp" >nul
copy /y "%~dp0core\ui_main\skeeto_mainui_services.cpp" "%ROOT%packages\Skeeto\source\skeeto_mainui_services.cpp" >nul
copy /y "%~dp0core\ui_main\skeeto_mainui_services.h" "%ROOT%packages\Skeeto\source\skeeto_mainui_services.h" >nul
copy /y "%~dp0core\ui_main\skeeto_mainui_battle_days.h" "%ROOT%packages\Skeeto\source\skeeto_mainui_battle_days.h" >nul
copy /y "%~dp0core\ui_main\skeeto_mainui_report.h" "%ROOT%packages\Skeeto\source\skeeto_mainui_report.h" >nul
copy /y "%~dp0core\clientux\combat\skeeto_damage_events.h" "%ROOT%packages\Skeeto\source\skeeto_damage_events.h" >nul
copy /y "%~dp0core\ui_main\skeeto_mainui_hub.h" "%ROOT%packages\Skeeto\source\skeeto_mainui_hub.h" >nul
copy /y "%~dp0core\ui_main\skeeto_mainui_config.h" "%ROOT%packages\Skeeto\source\skeeto_mainui_config.h" >nul
copy /y "%~dp0core\platform\skeeto_workshop.h" "%ROOT%packages\Skeeto\source\skeeto_workshop.h" >nul
copy /y "%~dp0core\bus\skeeto_host.h" "%ROOT%packages\Skeeto\source\skeeto_host.h" >nul
copy /y "%~dp0core\hud\satellite\skeeto_hud.cpp" "%ROOT%packages\Skeeto\source\skeeto_hud.cpp" >nul
copy /y "%~dp0core\hud\satellite\skeeto_hud.h" "%ROOT%packages\Skeeto\source\skeeto_hud.h" >nul
copy /y "%~dp0core\clientux\system\skeeto_spotlight.cpp" "%ROOT%packages\Skeeto\source\skeeto_spotlight.cpp" >nul
copy /y "%~dp0core\clientux\system\skeeto_spotlight.h" "%ROOT%packages\Skeeto\source\skeeto_spotlight.h" >nul
copy /y "%~dp0core\navigation\skeeto_navigation.cpp" "%ROOT%packages\Skeeto\source\skeeto_navigation.cpp" >nul
copy /y "%~dp0core\navigation\skeeto_navigation.h" "%ROOT%packages\Skeeto\source\skeeto_navigation.h" >nul
if not exist "%ROOT%packages\Skeeto\source\skeeto_navigation" mkdir "%ROOT%packages\Skeeto\source\skeeto_navigation"
for %%F in (sdk.h controls.h performance.h nav.h nav_incremental.h guidance.h render.h items.h minimap_ui.h map_editor.h world_navigation.h world_abi.h world_draw.h) do copy /y "%~dp0core\navigation\skeeto_navigation\%%F" "%ROOT%packages\Skeeto\source\skeeto_navigation\%%F" >nul
copy /y "%~dp0core\navigation\skeeto_navigation\CREDITS.txt" "%ROOT%packages\Skeeto\source\skeeto_navigation\CREDITS.txt" >nul
if not exist "%ROOT%packages\Skeeto\source\skeeto_navigation\supply_radar" mkdir "%ROOT%packages\Skeeto\source\skeeto_navigation\supply_radar"
for %%F in ("%~dp0core\navigation\skeeto_navigation\supply_radar\*.h" "%~dp0core\navigation\skeeto_navigation\supply_radar\CREDITS.txt") do copy /y "%%~fF" "%ROOT%packages\Skeeto\source\skeeto_navigation\supply_radar\%%~nxF" >nul
for %%F in (skeeto_mainui_layout.h skeeto_mainui_layout_types.h skeeto_mainui_editor.h skeeto_mainui_editor_host.h skeeto_mainui_home_view.cpp skeeto_mainui_home_view.h skeeto_mainui_hub.cpp skeeto_mainui_hub.h skeeto_mainui_config.cpp skeeto_mainui_config.h skeeto_mainui_widgets_pump.cpp skeeto_mainui_widgets_pump.h skeeto_mainui_widgets_friends_state.h skeeto_mainui_layout.cpp skeeto_mainui_layout_model.cpp skeeto_mainui_sliders.cpp skeeto_mainui_sliders.h skeeto_mainui_shortcuts.cpp skeeto_mainui_shortcuts.h skeeto_mainui_slot_paint.cpp skeeto_mainui_slot_paint.h skeeto_mainui_editor.cpp skeeto_mainui_widgets.h skeeto_mainui_native.h) do copy /y "%~dp0core\ui_main\%%F" "%ROOT%packages\Skeeto\source\%%F" >nul
copy /y "%~dp0core\platform\skeeto_source_keys.cpp" "%ROOT%packages\Skeeto\source\skeeto_source_keys.cpp" >nul
copy /y "%~dp0core\platform\skeeto_source_keys.h" "%ROOT%packages\Skeeto\source\skeeto_source_keys.h" >nul
for %%F in (skeeto_plugins.h skeeto_plugins.cpp) do copy /y "%~dp0core\platform\%%F" "%ROOT%packages\Skeeto\source\%%F" >nul
for %%F in (skeeto_plugins_menu.h skeeto_plugins_menu.cpp) do copy /y "%~dp0core\menu\pages\%%F" "%ROOT%packages\Skeeto\source\%%F" >nul
copy /y "%~dp0plugin_sdk\include\skeeto_plugin_api.h" "%ROOT%packages\Skeeto\source\skeeto_plugin_api.h" >nul
copy /y "%~dp0core\platform\skeeto_native_chat.cpp" "%ROOT%packages\Skeeto\source\skeeto_native_chat.cpp" >nul
copy /y "%~dp0core\platform\skeeto_native_chat.h" "%ROOT%packages\Skeeto\source\skeeto_native_chat.h" >nul
for %%F in (skeeto_nativeui_config.h skeeto_nativeui_runtime.cpp skeeto_nativeui_menu.h skeeto_nativeui_commands.h) do copy /y "%~dp0core\nativeui\%%F" "%ROOT%packages\Skeeto\source\%%F" >nul
copy /y "%~dp0core\settings\skeeto_nativeui_settings.h" "%ROOT%packages\Skeeto\source\skeeto_nativeui_settings.h" >nul
for %%F in (skeeto_escui_layout.h skeeto_escui_io.h skeeto_escui_editor.h skeeto_escui_platform.h skeeto_escui_editor.cpp skeeto_escui_native.h skeeto_escui_extras.h skeeto_escui_presets.h skeeto_escui_geometry.h) do copy /y "%~dp0core\ui_esc\%%F" "%ROOT%packages\Skeeto\source\%%F" >nul
copy /y "%~dp0core\menu\shell\skeeto_menu_params.h" "%ROOT%packages\Skeeto\source\skeeto_menu_params.h" >nul
for %%F in (skeeto_menu_discovery.h skeeto_menu_discovery_host.h skeeto_menu_discovery_descriptions.h skeeto_menu_catalog.generated.inc) do copy /y "%~dp0core\menu\shell\%%F" "%ROOT%packages\Skeeto\source\%%F" >nul
copy /y "%~dp0core\shared\skeeto_ui_text.h" "%ROOT%packages\Skeeto\source\skeeto_ui_text.h" >nul
copy /y "%~dp0core\view\skeeto_tps_aim_aac.h" "%ROOT%packages\Skeeto\source\skeeto_tps_aim_aac.h" >nul
for %%F in (skeeto_ui_en.inc skeeto_ui_ids.generated.inc skeeto_ui_text.cpp) do copy /y "%~dp0core\shared\%%F" "%ROOT%packages\Skeeto\source\%%F" >nul
for %%F in (skeeto_bootstrap_abi.h skeeto_bootstrap_common.h skeeto_bootstrap_runtime.h skeeto_bootstrap_pe.h) do copy /y "%~dp0core\shared\%%F" "%ROOT%packages\Skeeto\source\%%F" >nul
rem skeeto-source-mirror:end
python "%ROOT%tools\package_bootstrap_migration.py"
if errorlevel 1 exit /b 1
echo Built %OUT%
echo Copied to %OUTPKG%
if not defined GAME_ROOT (
  echo WARNING: GAME_ROOT not set. Copy build.local.bat.example to build.local.bat, or set SKEETO_GAME_ROOT.
  echo Build succeeded, target not replaced: game root not configured.
  exit /b 0
)
if not exist "%GAME_ROOT%" (
  echo WARNING: game root not found. Build succeeded, target not replaced: "%GAME_ROOT%"
  exit /b 0
)
rem The blocker is a locked game-root DLL, not the presence of a game process.
rem Probe both deployment targets with an exclusive open; never touch file contents.
rem This is a read-only probe and does not invoke the maintenance transaction.
powershell.exe -NoLogo -NoProfile -NonInteractive -ExecutionPolicy Bypass -Command "$root=$env:GAME_ROOT; $targets=@((Join-Path $root 'skeeto.dll'),(Join-Path $root 'bin\wininet.dll')); foreach($p in $targets){ if(-not (Test-Path -LiteralPath $p)){ continue }; try{ $fh=[System.IO.File]::Open($p,[System.IO.FileMode]::Open,[System.IO.FileAccess]::ReadWrite,[System.IO.FileShare]::None); $fh.Dispose() }catch{ Write-Output ('LOCKED: '+$p); exit 2 } }; exit 0"
if errorlevel 1 (
  echo WARNING: a game-root target DLL is locked; deployment skipped. Build succeeded, target not replaced: "%GAME_ROOT%"
  echo Close the process holding the DLL and rerun the build, or deploy separately, before live testing.
  exit /b 0
)
rem Deploy the complete managed Steam layout after exit, retaining native Necola.
powershell.exe -NoLogo -NoProfile -NonInteractive -ExecutionPolicy Bypass -File "%ROOT%tools\bootstrap\lifecycle\skeeto_lifecycle.ps1" -Mode Migrate -PayloadRoot "%ROOT%tools\local\bootstrap\migration-package" -GameRoot "%GAME_ROOT%" -NonInteractive
if errorlevel 1 (
  echo WARNING: game-root deployment failed; build succeeded, target not replaced: "%GAME_ROOT%"
  echo Review the migration output above, clear the cause, and rerun before live testing.
  exit /b 0
)
fc /b "%OUT%" "%GAME_ROOT%\skeeto.dll" >nul
if errorlevel 1 (
  echo WARNING: game-root skeeto.dll verification failed; build succeeded, target not replaced: "%GAME_ROOT%"
  exit /b 0
)
fc /b "%ROOT%runtime\bootstrap\wininet.dll" "%GAME_ROOT%\bin\wininet.dll" >nul
if errorlevel 1 (
  echo WARNING: game-bin wininet.dll verification failed; build succeeded, target not replaced: "%GAME_ROOT%"
  exit /b 0
)
echo Deployed and verified root core and Steam proxy in %GAME_ROOT%
exit /b 0
