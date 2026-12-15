@echo off
setlocal
cd /d "%~dp0"
if not "%~1"=="" set "UE59_ROOT=%~1"
powershell.exe -NoLogo -NoProfile -NonInteractive -File "%~dp0Tools\OpenEditor.ps1"
if not errorlevel 1 exit /b 0
echo Build the UE 5.9 project with BuildEditor.cmd before opening.
pause
exit /b 1
