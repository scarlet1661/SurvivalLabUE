[CmdletBinding()]
param([string]$Engine='',[switch]$IncludeGame)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
. "$PSScriptRoot\Engine59.ps1"
$Engine=Resolve-FogEngine -EnginePath $Engine
& "$PSScriptRoot\SyncCheck.ps1" -Engine $Engine -HydrateLfs
# A compatible DLL may predate a pull or a local edit. Let UBT check its actual dependencies.
$targets=@('SurvivalLabEditor')
if($IncludeGame){$targets+='SurvivalLab'}
foreach($target in $targets){
    Write-Output "Checking $target in $root"
    & "$Engine\Build\BatchFiles\Build.bat" $target Win64 Development "-Project=$root\SurvivalLab.uproject" -WaitMutex -NoHotReloadFromIDE -MaxParallelActions=6
    if($LASTEXITCODE){throw "$target build failed ($LASTEXITCODE). Close the editor for this checkout and check the first UnrealBuildTool error."}
    Test-FogTarget "$root\Binaries\Win64\$target.target" -EnginePath $Engine
    Write-Output "RIDGE_BUILD_READY $target"
}
