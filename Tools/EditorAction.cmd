@echo off
setlocal
rem The editor pre-build step must only check assets. Calling a launcher here would recurse into UBT.
set "action="
set "flag="
if /i "%~1"=="BuildEditor" set "action=BuildEditor"
if /i "%~1"=="OpenEditor" set "action=OpenEditor"
if /i "%~2"=="--check-only" set "flag=-CheckOnly"
if /i "%~2"=="--prepare-only" set "flag=-PrepareOnly"
if /i "%~1"=="SyncCheck" (
    if "%~2"=="" exit /b 2
    set "action=SyncCheck"
    set "UE59_ROOT=%~2"
)
if not defined action exit /b 2
set "hostexe=%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe"
if not exist "%hostexe%" exit /b 2
rem A terminal using PowerShell 7 may have exported incompatible modules.
set "PSModulePath=%SystemRoot%\System32\WindowsPowerShell\v1.0\Modules;%PSModulePath%"
rem Windows PowerShell's unconfigured client default rejects all .ps1 files.
rem Use RemoteSigned for this local child process only on an unconfigured PC.
rem Preserve every explicit policy, including process and account restrictions.
set "localPolicy="
"%hostexe%" -NoLogo -NoProfile -NonInteractive -Command "$ErrorActionPreference='Stop'; $p=@(Get-ExecutionPolicy -List); if($p.Count -eq 5 -and @($p | Where-Object { $_.ExecutionPolicy -ne 'Undefined' }).Count -eq 0){exit 12}"
if "%errorlevel%"=="12" set "localPolicy=-ExecutionPolicy RemoteSigned"
if /i "%action%"=="SyncCheck" goto assets
"%hostexe%" -NoLogo -NoProfile -NonInteractive %localPolicy% -File "%~dp0%action%.ps1" %flag%
exit /b %errorlevel%

:assets
rem UBT replays successful pre-build output from cached makefiles. Keep only this run's log.
set "logdir=%~dp0..\Saved\Logs"
if not exist "%logdir%\" mkdir "%logdir%"
if not exist "%logdir%\" exit /b 1
"%hostexe%" -NoLogo -NoProfile -NonInteractive %localPolicy% -File "%~dp0SyncCheck.ps1" -HydrateLfs >"%logdir%\EditorAssets.log" 2>&1
if "%errorlevel%"=="0" exit /b 0
type "%logdir%\EditorAssets.log"
echo Resource check failed. See Saved\Logs\EditorAssets.log in this project.
exit /b 1
