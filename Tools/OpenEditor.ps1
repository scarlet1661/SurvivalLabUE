[CmdletBinding()]
param([string]$Engine='',[switch]$CheckOnly,[switch]$PrepareOnly)
$ErrorActionPreference='Stop'
if($CheckOnly -and $PrepareOnly){throw 'Select either -CheckOnly or -PrepareOnly.'}
$root=Split-Path -Parent $PSScriptRoot
. "$PSScriptRoot\Engine59.ps1"
$Engine=Resolve-FogEngine -EnginePath $Engine
$editor=Join-Path $Engine 'Binaries\Win64\UnrealEditor.exe'
$project=Join-Path $root 'SurvivalLab.uproject'
if($CheckOnly){
    Test-FogTarget "$root\Binaries\Win64\SurvivalLabEditor.target" -EnginePath $Engine
    Write-Output "$editor $project"
    Write-Output 'Compatibility only. Use --prepare-only to build current sources without opening the editor.'
    return
}
& "$PSScriptRoot\BuildEditor.ps1" -Engine $Engine
if($PrepareOnly){return}
# UBT has already checked this checkout. Bare .uproject launches use UE's own startup check.
Start-Process -FilePath $editor -ArgumentList ('"'+$project+'" -SkipCompile') -WorkingDirectory $root
