[CmdletBinding()]
param([string]$Engine='',[switch]$CheckOnly)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
. "$PSScriptRoot\Engine59.ps1"
$Engine=Resolve-FogEngine -EnginePath $Engine
Test-FogTarget "$root\Binaries\Win64\SurvivalLabEditor.target" -EnginePath $Engine
$editor=Join-Path $Engine 'Binaries\Win64\UnrealEditor.exe'
$project=Join-Path $root 'SurvivalLab.uproject'
if($CheckOnly){ Write-Output "$editor $project"; return }
Start-Process -FilePath $editor -ArgumentList ('"'+$project+'"') -WorkingDirectory $root
