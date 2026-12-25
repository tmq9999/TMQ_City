@echo off
setlocal EnableExtensions DisableDelayedExpansion
"%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe" -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%~dp0Tools\StartCity.ps1" %*
set "TMQ_EXIT=%ERRORLEVEL%"
if not "%TMQ_EXIT%"=="0" if "%~1"=="" pause
exit /b %TMQ_EXIT%
