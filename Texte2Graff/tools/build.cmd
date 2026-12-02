@echo off
rem Lance build.ps1 sans modifier la politique d'execution PowerShell de Windows.
rem   tools\build.cmd
rem   tools\build.cmd -Cmd "bash tools/check-toolchain.sh"
rem   tools\build.cmd -Shell
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0build.ps1" %*
exit /b %ERRORLEVEL%
