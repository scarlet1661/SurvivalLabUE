[CmdletBinding()]
param(
    [string]$Engine='',
    [string]$Destination='',
    [switch]$Compiled,
    [switch]$Iterate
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
if (!(Test-Path -LiteralPath (Join-Path $root 'Content\Ridge\Maps\Fogline.umap'))) {throw 'Fogline missing. Check Git LFS.'}
if (!(Test-Path -LiteralPath (Join-Path $root 'Content\Ridge\Maps\Ridge06.umap'))) {throw 'Ridge06 missing. Check Git LFS.'}
if (!(Test-Path -LiteralPath (Join-Path $root 'Content\Ridge\Maps\NorthRidge.umap'))) {throw 'NorthRidge missing. Check Git LFS.'}
if (!(Test-Path -LiteralPath (Join-Path $root 'Content\Ridge\Maps\TidalBasin.umap'))) {throw 'TidalBasin missing. Check Git LFS.'}
if ((Get-Item -LiteralPath (Join-Path $root 'Content\Ridge\Silver\SK_SilverH.uasset')).Length -lt 1000000) {throw 'Run git lfs pull before cooking.'}
if ((Get-Item -LiteralPath (Join-Path $root 'Content\Ridge\Trail\SK_Trail06.uasset')).Length -lt 1000000) {throw 'Run git lfs pull before cooking Trail 06.'}
$uat=Join-Path $Engine 'Build\BatchFiles\RunUAT.bat'
$paramsList=@('BuildCookRun','-WaitForUATMutex',"-project=$project",'-utf8output','-noP4','-NoCompileEditor','-skipbuild',
    '-platform=Win64','-clientconfig=Development','-unattended','-cook','-map=/Game/Ridge/Maps/Fogline+/Game/Ridge/Maps/Ridge06+/Game/Ridge/Maps/NorthRidge+/Game/Ridge/Maps/TidalBasin',
    '-stage',"-stagingdirectory=$Destination",'-pak','-iostore','-compressed','-nodebuginfo','-nocrashreporter',
    '-additionalcookeroptions=-NoSplash -NoSound -NoShaderWorkerCrashDialog -NoLiveCoding')
if($Iterate){$paramsList+='-iterate'}
& $uat @paramsList
if ($LASTEXITCODE){throw "UAT failed ($LASTEXITCODE)"}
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
