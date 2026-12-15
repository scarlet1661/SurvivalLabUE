@echo off
setlocal
cd /d "%~dp0"
if not "%~1"=="" set "UE59_ROOT=%~1"
powershell.exe -NoLogo -NoProfile -NonInteractive -File "%~dp0Tools\BuildEditor.ps1"
if not errorlevel 1 exit /b 0
echo Check the UE 5.9 install, Git LFS, MSVC and Windows SDK.
if /i not "%~2"=="--no-pause" pause
exit /b 1
