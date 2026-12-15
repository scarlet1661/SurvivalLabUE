@echo off
setlocal
cd /d "%~dp0" || exit /b 2
set "check="
if /i "%~1"=="--check-only" (
    set "check=--check-only"
) else (
    if not "%~1"=="" set "UE59_ROOT=%~1"
    if /i "%~2"=="--check-only" set "check=--check-only"
)
call Tools\EditorAction.cmd OpenEditor %check%
if not errorlevel 1 exit /b 0
echo Build the UE 5.9 project with BuildEditor.cmd before opening.
if not defined check pause
exit /b 1
