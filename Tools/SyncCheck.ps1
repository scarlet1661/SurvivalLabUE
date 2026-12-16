[CmdletBinding()]
param([string]$Engine='',[switch]$RequireClean,[switch]$FilesOnly)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$project=Get-Content "$root\SurvivalLab.uproject" -Raw|ConvertFrom-Json
if (!$FilesOnly) {
. "$PSScriptRoot\Engine59.ps1"
$Engine=Resolve-FogEngine -EnginePath $Engine
$v=Get-Content "$Engine\Build\Build.version" -Raw|ConvertFrom-Json
if("$($v.MajorVersion).$($v.MinorVersion)" -ne $project.EngineAssociation){throw 'UE version mismatch'}
if($v.PatchVersion -ne 0){Write-Warning 'Reference patch 5.9.0. Align both machines before editing assets.'}
"Engine $($v.MajorVersion).$($v.MinorVersion).$($v.PatchVersion) CL $($v.Changelist)"
$vs=Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) 'Microsoft Visual Studio\Installer\vswhere.exe'
$install=if (Test-Path $vs) { & $vs -products '*' -find 'VC\Tools\MSVC\**\bin\Hostx64\x64\cl.exe' | Select-Object -First 1 }
if (!$install) {Write-Warning 'MSVC x64 build tools not detected via vswhere. Install game development with C++ before compiling.'}
else { "MSVC $install" }
}
foreach ($name in @('Maps\Fogline.umap','Maps\Ridge06.umap','Maps\NorthRidge.umap','Maps\TidalBasin.umap','Field\SM_BasinSheet.uasset','Field\SM_BasinQuay.uasset','Field\SM_FogDesk.uasset','Field\SM_FreightBundle.uasset','Field\T_Quarry_N.uasset','Field\T_Fir.uasset','Trail\SK_Trail06.uasset','Trail\T_FieldCloth.uasset','Trail\T_FieldThread_N.uasset','Trail\M_Trail_Ripstop.uasset','Trail\M_Trail_Shell.uasset','Trail\M_Trail_Visor.uasset','Trail\M_Trail_Hardware.uasset','Silver\SK_SilverH.uasset','Silver\SK_PracticeDummy.uasset','Blueprints\BP_PlayerCharacter.uasset','Blueprints\BP_GymMode.uasset','Audio\S_canopy.uasset')) {
    if (!(Test-Path -LiteralPath "$root\Content\Ridge\$name")) {throw "Missing $name"}
}
$fieldParts='Hauler Impeller Winch Spreader PostPack Checkpoint Hold LineClasp LineCradle Pass RailLeaf ReturnCar ScanFrame ServiceFill ServiceShell'.Split(' ')
$lineCues='accept award return loss rail lift ridgewind ping send block guard door impact'.Split(' ')
$lineRequired=@('Line\T_Districts.uasset','Line\T_Cargo.uasset')
$lineRequired+=@($fieldParts | ForEach-Object {"Field\SM_$_.uasset"})
$lineRequired+=@($lineCues | ForEach-Object {"Line\S_$_.uasset"})
foreach ($name in $lineRequired) {
    if (!(Test-Path -LiteralPath "$root\Content\Ridge\$name" -PathType Leaf)) {throw "Missing $name"}
}
$assets=@(Get-ChildItem -LiteralPath "$root\Content\Ridge" -File -Recurse|Where-Object {$_.Extension -in '.uasset','.umap'})
foreach ($a in $assets) {
    $stream=[IO.File]::OpenRead($a.FullName)
    try {
        $magic=New-Object byte[] 4
        if ($stream.Read($magic,0,4) -ne 4 -or [BitConverter]::ToUInt32($magic,0) -ne 2653586369L) {
            throw "Invalid package or LFS pointer: $($a.FullName). Fetch with git lfs pull."
        }
    } finally { $stream.Dispose() }
}
"Native assets $($assets.Count)"
if(Test-Path -LiteralPath (Join-Path $root '.git')) {
    $git=Get-Command git -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1 -ExpandProperty Source
    if(!$git) {
        $git=Get-ChildItem "$env:LOCALAPPDATA\GitHubDesktop\app-*\resources\app\git\cmd\git.exe" -ErrorAction SilentlyContinue |Sort-Object LastWriteTime -Descending |Select-Object -First 1 -ExpandProperty FullName
    }
    if(!$git){throw 'Git not found. Check GitHub Desktop or Git for Windows.'}
    & $git -C $root log -1 --format='Revision %H %s'
    if($LASTEXITCODE){throw 'Missing local commit'}
    & $git -C $root status -sb
    if($LASTEXITCODE){throw 'Unable to inspect working tree'}
    $changes=& $git -C $root status --porcelain=v1
    if($LASTEXITCODE){throw 'Unable to read Git status'}
    if($changes){
        if($RequireClean){throw 'Commit or preserve local changes before comparing computers.'}
        Write-Warning 'Local edits present. Matching commits do not imply matching content.'
    }
    & $git -C $root lfs version
    if($LASTEXITCODE){throw 'Git LFS missing'}
    $tracked=@(& $git -C $root lfs ls-files --long)
    if($LASTEXITCODE){throw 'Git LFS list failed'}
    foreach($line in $tracked) {
        if($line -notmatch '^([0-9a-f]{64}) (\*|-) (.+)$'){throw 'Cannot parse LFS file listing'}
        $path=Join-Path $root $Matches[3]
        $expected=$Matches[1]
        if((Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash -ne $expected){
            if($changes -and !$RequireClean){Write-Warning "LFS changed: $path"}
            else{throw "LFS content differs: $path"}
        }
    }
    "LFS entries $($tracked.Count)"
    $origin=& $git -C $root remote get-url origin
    if($LASTEXITCODE -or $origin -notmatch '^((https://github\.com/)|(git@github\.com:))scarlet1661/SurvivalLabUE(\.git)?/?$'){
        Write-Warning 'This checkout does not use the shared SurvivalLabUE origin. Confirm the repository before syncing.'
    }
    if($FilesOnly){'Offline check only. Fetch and pull in GitHub Desktop, then compare the Revision on both machines.'}
} else {
    if($RequireClean){throw 'A Git checkout is required to compare revisions.'}
    'Source archive. Repository state not checked.'
}
'RIDGE_LOCAL_CHECK_OK'
