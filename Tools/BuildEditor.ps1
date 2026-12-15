[CmdletBinding()]
param([string]$Engine='C:\Program Files\Epic Games\UE_5.8\Engine')
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
& "$PSScriptRoot\SyncCheck.ps1" -Engine $Engine
& "$Engine\Build\BatchFiles\Build.bat" SurvivalLabEditor Win64 Development "-Project=$root\SurvivalLab.uproject" -WaitMutex -NoHotReloadFromIDE -MaxParallelActions=6
if($LASTEXITCODE){throw 'Editor build failed. See the first error from UnrealBuildTool.'}
Write-Output "Open $root\SurvivalLab.uproject"
