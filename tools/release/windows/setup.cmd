@echo off
setlocal
set "QUIET_ARGS="
if /I "%~1"=="/Q" set "QUIET_ARGS=-Quiet -NoPause"
if /I "%~1"=="-q" set "QUIET_ARGS=-Quiet -NoPause"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0install.ps1" %QUIET_ARGS%
exit /b %ERRORLEVEL%
