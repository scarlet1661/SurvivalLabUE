@echo off
setlocal
cd /d "%~dp0" || exit /b 2
set "mode="
if /i "%~1"=="--check-only" set "mode=--check-only"
if /i "%~1"=="--prepare-only" set "mode=--prepare-only"
if defined mode (
    if not "%~2"=="" goto usage
) else (
    if not "%~1"=="" set "UE59_ROOT=%~1"
    if /i "%~2"=="--check-only" set "mode=--check-only"
    if /i "%~2"=="--prepare-only" set "mode=--prepare-only"
    if not "%~2"=="" if not defined mode goto usage
)
if not "%~3"=="" goto usage
call Tools\EditorAction.cmd OpenEditor %mode%
if not errorlevel 1 exit /b 0
echo Editor not started. Check the first error above, then retry OpenEditor.cmd.
if not defined mode pause
exit /b 1
:usage
echo Usage: OpenEditor.cmd [UE_5.9_folder] [--check-only or --prepare-only]
exit /b 2
