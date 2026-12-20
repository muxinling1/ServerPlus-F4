@echo off
powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File "%~dp0Install-F4.ps1" -Mode Rollback %*
pause
