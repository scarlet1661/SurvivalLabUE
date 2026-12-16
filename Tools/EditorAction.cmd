@echo off
setlocal
rem Only dispatch the two version-checked project launchers.
set "action="
if /i "%~1"=="BuildEditor" set "action=BuildEditor"
if /i "%~1"=="OpenEditor" set "action=OpenEditor"
if not defined action exit /b 2
set "flag="
if /i "%~2"=="--check-only" set "flag=-CheckOnly"
if /i "%~2"=="--prepare-only" set "flag=-PrepareOnly"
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
"%hostexe%" -NoLogo -NoProfile -NonInteractive %localPolicy% -File "%~dp0%action%.ps1" %flag%
exit /b %errorlevel%
