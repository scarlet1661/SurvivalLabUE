@echo off
setlocal
cd /d "%~dp0" || exit /b 2
if /i not "%~1"=="--no-pause" if not "%~1"=="" set "UE59_ROOT=%~1"
call Tools\EditorAction.cmd BuildEditor
if not errorlevel 1 exit /b 0
echo Check the UE 5.9 install, Git LFS, MSVC and Windows SDK.
if /i not "%~1"=="--no-pause" if /i not "%~2"=="--no-pause" pause
exit /b 1
