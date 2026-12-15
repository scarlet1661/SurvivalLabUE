[CmdletBinding()]
param([string]$Engine='')
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
. "$PSScriptRoot\Engine59.ps1"
$Engine=Resolve-FogEngine -EnginePath $Engine
& "$PSScriptRoot\SyncCheck.ps1" -Engine $Engine
& "$Engine\Build\BatchFiles\Build.bat" SurvivalLabEditor Win64 Development "-Project=$root\SurvivalLab.uproject" -WaitMutex -NoHotReloadFromIDE -MaxParallelActions=6
if($LASTEXITCODE){throw 'Editor build failed. See the first error from UnrealBuildTool.'}
Test-FogTarget "$root\Binaries\Win64\SurvivalLabEditor.target" -EnginePath $Engine
Write-Output "Build finished. Launch OpenEditor.cmd to open the UE 5.9 project."
