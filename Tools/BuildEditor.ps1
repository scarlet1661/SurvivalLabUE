[CmdletBinding()]
param([string]$Engine='',[switch]$IncludeGame)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
. "$PSScriptRoot\Engine59.ps1"
$Engine=Resolve-FogEngine -EnginePath $Engine
# SurvivalLab.uproject runs the shared asset check in UBT, including on up-to-date editor builds.
# A compatible DLL may predate a pull or a local edit. Let UBT check its actual dependencies.
$targets=@('SurvivalLabEditor')
if($IncludeGame){$targets+='SurvivalLab'}
$assetLog=Join-Path $root 'Saved\Logs\EditorAssets.log'
$previous=(Get-Item -LiteralPath $assetLog -ErrorAction SilentlyContinue).LastWriteTimeUtc
foreach($target in $targets){
    Write-Output "Checking $target in $root"
    & "$Engine\Build\BatchFiles\Build.bat" $target Win64 Development "-Project=$root\SurvivalLab.uproject" -WaitMutex -NoHotReloadFromIDE -MaxParallelActions=6
    if($LASTEXITCODE){throw "$target build failed ($LASTEXITCODE). Close the editor for this checkout and check the first UnrealBuildTool error."}
    if($target -eq 'SurvivalLabEditor'){
        $result=Get-Item -LiteralPath $assetLog -ErrorAction SilentlyContinue
        if(!$result -or $result.LastWriteTimeUtc -eq $previous){throw 'Editor asset check did not run. Check PreBuildSteps in SurvivalLab.uproject.'}
        $report=Get-Content -LiteralPath $assetLog -Encoding UTF8
        if($report[-1] -ne 'RIDGE_LOCAL_CHECK_OK'){throw "Incomplete editor asset check. See $assetLog"}
        $report
    }
    Test-FogTarget "$root\Binaries\Win64\$target.target" -EnginePath $Engine
    Write-Output "RIDGE_BUILD_READY $target"
}
