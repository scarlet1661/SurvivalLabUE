[CmdletBinding()]
param(
    [string]$Engine='',
    [string]$Destination='',
    [switch]$Compiled,
    [switch]$Iterate,
    [switch]$FileCache,
    [switch]$LocalFabTrial
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
& "$PSScriptRoot\CheckType.ps1"
. "$PSScriptRoot\Engine59.ps1"
$Engine=Resolve-FogEngine -EnginePath $Engine
$project=Join-Path $root 'SurvivalLab.uproject'
if (!$Destination) { $Destination=Join-Path $root 'Package59' }
if($Compiled){Write-Output '-Compiled still checks for changes before cooking.'}
& "$PSScriptRoot\BuildEditor.ps1" -Engine $Engine -IncludeGame
# The connector maps are opened by name. Directory cooking alone only found
# the assets, not the sublevels, in a packaged Windows build.
$levels=@(
    'Maps/Fogline','Maps/Ridge06','Maps/NorthRidge','Maps/TidalBasin',
    'Maps/TigerMouth','Maps/MainHall','Maps/CoreLab','Maps/Campus',
    'Field/Freight/NorthEast','Field/Freight/TigerWest',
    'Field/Levee/LeveeFromNorth','Field/Levee/LeveeFromBay','Field/Levee/LeveeFromCampus',
    'Field/Wharf/WharfFromHall','Field/Wharf/WharfFromTiger',
    'Field/Court/CourtFromHall','Field/Court/CourtFromCampus',
    'Field/Underpass/WalkFromHall','Field/Underpass/WalkFromLab'
)
$mapList=foreach($level in $levels){
    if(!(Test-Path -LiteralPath (Join-Path $root "Content/Ridge/$level.umap") -PathType Leaf)){
        throw "Missing required level /Game/Ridge/$level"
    }
    "/Game/Ridge/$level"
}
if ((Get-Item -LiteralPath (Join-Path $root 'Content\Ridge\Silver\SK_SilverH.uasset')).Length -lt 1000000) {throw 'Run git lfs pull before cooking.'}
if ((Get-Item -LiteralPath (Join-Path $root 'Content\Ridge\Trail\SK_Trail06.uasset')).Length -lt 1000000) {throw 'Run git lfs pull before cooking Trail 06.'}
$uat=Join-Path $Engine 'Build\BatchFiles\RunUAT.bat'
$cookFlags='-NoSplash -NoSound -NoShaderWorkerCrashDialog -NoLiveCoding'
if($FileCache){
    # Use the same project-local file cache as Check.ps1 when Zen is unavailable.
    $cache=Join-Path $root 'Saved\RidgeTests\AssetCache'
    if($cache.Length -ge 119){$cache=Join-Path $root 'Saved\DDC'}
    if($cache.Length -ge 119){throw "Use a shorter path for the UE test file cache: $cache"}
    # In UE 5.9 the cooked package store is independent of the DDC backend.
    $cookFlags+=' -SkipZenStore -NoZenAutoLaunch -DDC=(ProjectPak,InstalledProjectPak,EnginePak=InstalledEnginePak,Local) -LocalDataCachePath="'+$cache+'"'
}
$paramsList=@('BuildCookRun','-WaitForUATMutex',"-project=$project",'-utf8output','-noP4','-NoCompileEditor','-skipbuild',
    '-platform=Win64','-clientconfig=Development','-unattended','-cook',("-map="+($mapList -join '+')),
    '-stage',"-stagingdirectory=$Destination",'-pak','-iostore','-compressed','-nodebuginfo','-nocrashreporter',
    "-additionalcookeroptions=$cookFlags")
if($LocalFabTrial){
    $trial=Join-Path $root 'Saved\FabTrial\Sample'
    if([IO.Path]::GetFullPath($Destination) -ne [IO.Path]::GetFullPath($trial)){
        throw 'Fab trial is for the isolated Saved/FabTrial/Sample directory only.'
    }
    $dir=Join-Path $root 'Content\FoglineLocalFab\Relay'
    if(!(Test-Path -LiteralPath (Join-Path $dir 'SM_Relay_Breaker.uasset'))){throw 'Import the trial before cooking.'}
    $paramsList+="-CookDir=$dir"
}
if($FileCache){$paramsList+="-CookOutputDir=$Destination-Cooked\Windows"}
if($Iterate){$paramsList+='-iterate'}
& $uat @paramsList
if ($LASTEXITCODE){throw "UAT failed ($LASTEXITCODE)"}
if($FileCache){
    foreach($level in $levels){
        $output=Join-Path "$Destination-Cooked" "Windows/SurvivalLab/Content/Ridge/$level.umap"
        if(!(Test-Path -LiteralPath $output -PathType Leaf) -or (Get-Item -LiteralPath $output).Length -le 0){
            throw "Level missing from cooked content: $level"
        }
    }
    Write-Output "RIDGE_COOKED_MAPS $($levels.Count)"
}
$binary=Join-Path $Destination 'Windows\SurvivalLab\Binaries\Win64\SurvivalLab.exe'
if(!(Test-Path -LiteralPath $binary)){throw 'No packaged executable'}
Test-FogBinary $binary
$fontFolder=Join-Path $Destination 'Windows\SurvivalLab\Content\FogFonts'
foreach($file in 'DispatchMedium.ttf','DispatchHeavy.ttf','BarlowCondensed-Bold.ttf','Rajdhani-SemiBold.ttf','Noto-OFL.txt','Barlow-OFL.txt','Rajdhani-OFL.txt') {
    $staged=Join-Path $fontFolder $file
    $original=Join-Path $root "Content\FogFonts\$file"
    if(!(Test-Path -LiteralPath $staged -PathType Leaf) -or
       (Get-FileHash -LiteralPath $staged).Hash -ne (Get-FileHash -LiteralPath $original).Hash) {
        throw "Missing or stale staged font or license: $file"
    }
}
Write-Output "RIDGE_PACKAGE_OK $binary"
