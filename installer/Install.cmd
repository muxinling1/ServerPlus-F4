@echo off
"%~dp0Install-F4.exe" -Mode Install %*
set "installResult=%errorlevel%"
if "%~1"=="" pause
exit /b %installResult%
