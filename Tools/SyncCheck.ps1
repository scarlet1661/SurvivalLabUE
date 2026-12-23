[CmdletBinding()]
param([string]$Engine='',[switch]$RequireClean,[switch]$FilesOnly,[switch]$HydrateLfs)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
if($FilesOnly -and $HydrateLfs){throw '-FilesOnly is read-only.'}
if($HydrateLfs){"Asset check UTC $([DateTime]::UtcNow.ToString('o'))"}
$project=Get-Content -LiteralPath "$root\SurvivalLab.uproject" -Raw|ConvertFrom-Json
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
function Restore-FogLfsPointers([string[]]$Listing) {
    $pointers=@(foreach($line in $Listing){
        if($line -notmatch '^([0-9a-f]{64}) - (.+)$'){continue}
        $oid=$Matches[1]
        $name=$Matches[2]
        # Only hydrate existing, unchanged pointers. Do not undo deletions or pass globs to LFS.
        if($name -notmatch '^Content/(?:[a-z0-9_-]+/)*[a-z0-9_.-]+\.(uasset|umap)$'){throw "Check LFS path manually: $name"}
        $item=Get-Item -LiteralPath (Join-Path $root $name) -ErrorAction Stop
        if($item.Length -gt 1024 -or ($item.Attributes -band [IO.FileAttributes]::ReparsePoint)){throw "Inspect LFS item: $name"}
        $pointer=[IO.File]::ReadAllText($item.FullName)
        if($pointer -cnotmatch "\Aversion https://git-lfs\.github\.com/spec/v1\r?\noid sha256:$oid\r?\nsize [0-9]+\r?\n?\z"){
            throw "Modified LFS pointer: $name"
        }
        $name
    })
    if(!$pointers.Count){return}
    $edited=@(& $git -C $root diff --name-only --no-ext-diff HEAD -- @pointers)
    if($LASTEXITCODE){throw 'Could not check for local LFS pointer edits.'}
    if($edited.Count){throw "Local LFS pointer edits found. Preserve them before restoring assets: $($edited -join ', ')"}
    Write-Output "Restoring $($pointers.Count) LFS assets from the local cache."
    & $git -C $root lfs checkout @pointers
    if($LASTEXITCODE){throw 'Could not restore cached LFS files.'}
    $missing=@($pointers | Where-Object {(Get-Item -LiteralPath (Join-Path $root $_)).Length -le 1024 -and
        [IO.File]::ReadAllText((Join-Path $root $_)).StartsWith('version https://git-lfs.github.com/spec/v1')})
    if(!$missing.Count){return}
    if(!$shared){throw 'Confirm the repository origin and run git lfs pull manually.'}
    $prompt=$env:GIT_TERMINAL_PROMPT
    $interactive=$env:GCM_INTERACTIVE
    try{
        $env:GIT_TERMINAL_PROMPT='0'
        $env:GCM_INTERACTIVE='Never'
        Write-Output "Fetching $($missing.Count) missing LFS assets for this revision."
        & $git -C $root lfs fetch "--include=$($missing -join ',')" '--exclude=' origin HEAD
        if($LASTEXITCODE){throw 'LFS download failed. Sign in to GitHub Desktop, check access, and retry.'}
        & $git -C $root lfs checkout @missing
        if($LASTEXITCODE){throw 'LFS checkout failed.'}
    } finally {
        $env:GIT_TERMINAL_PROMPT=$prompt
        $env:GCM_INTERACTIVE=$interactive
    }
}
if(Test-Path -LiteralPath (Join-Path $root '.git')) {
    $git=Get-Command git -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1 -ExpandProperty Source
    if(!$git) {
        $git=Get-ChildItem "$env:LOCALAPPDATA\GitHubDesktop\app-*\resources\app\git\cmd\git.exe" -ErrorAction SilentlyContinue |Sort-Object LastWriteTime -Descending |Select-Object -First 1 -ExpandProperty FullName
    }
    if(!$git){throw 'Git not found. Check GitHub Desktop or Git for Windows.'}
    & $git -C $root log -1 --format='Revision %H %s'
    if($LASTEXITCODE){throw 'Missing local commit'}
    $status=@(& $git -C $root status --porcelain=v1 --branch)
    if($LASTEXITCODE){throw 'Unable to read Git status'}
    $status
    $changes=@($status | Where-Object { !$_.StartsWith('## ') })
    if($changes -match '^(DD|AU|UD|UA|DU|AA|UU) '){throw 'Resolve Git conflicts before building.'}
    if($changes){
        if($RequireClean){throw 'Commit or preserve local changes before comparing computers.'}
        Write-Warning 'Local edits present. Matching commits do not imply matching content.'
    }
    & $git -C $root lfs version
    if($LASTEXITCODE){throw 'Git LFS missing'}
    $tracked=@(& $git -C $root lfs ls-files --long)
    if($LASTEXITCODE){throw 'Git LFS list failed'}
    $origin=& $git -C $root remote get-url origin
    $shared=(!$LASTEXITCODE -and $origin -match '^((https://github\.com/)|(git@github\.com:))scarlet1661/SurvivalLabUE(\.git)?/?$')
    if(!$shared){
        Write-Warning 'This checkout does not use the shared SurvivalLabUE origin. Confirm the repository before syncing.'
    }
    if($HydrateLfs){Restore-FogLfsPointers $tracked}
    foreach($line in $tracked) {
        if($line -notmatch '^([0-9a-f]{64}) (\*|-) (.+)$'){throw 'Cannot parse LFS file listing'}
        $path=Join-Path $root $Matches[3]
        $expected=$Matches[1]
        $wasPointer=$Matches[2] -eq '-'
        if(!(Test-Path -LiteralPath $path -PathType Leaf)){throw "Missing LFS asset: $path"}
        if((Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash -ne $expected){
            if(!$wasPointer -and $changes -and !$RequireClean){Write-Warning "LFS changed: $path"}
            else{throw "LFS content differs: $path"}
        }
    }
    "LFS entries $($tracked.Count)"
    if($FilesOnly){'Offline check only. Fetch and pull in GitHub Desktop, then compare the Revision on both machines.'}
} else {
    if($RequireClean){throw 'A Git checkout is required to compare revisions.'}
    'Source archive. Repository state not checked.'
}
foreach ($name in @('Maps\Fogline.umap','Maps\Ridge06.umap','Maps\NorthRidge.umap','Maps\TidalBasin.umap','Maps\TigerMouth.umap','Maps\MainHall.umap','Maps\CoreLab.umap','Maps\Campus.umap','Field\SM_Campus.uasset','Field\SM_CoreLab.uasset','Field\SM_MainHall.uasset','Field\SM_TigerMouth.uasset','Field\SM_BasinSheet.uasset','Field\SM_BasinQuay.uasset','Field\SM_FogDesk.uasset','Field\SM_FreightBundle.uasset','Field\T_Quarry_N.uasset','Field\T_Fir.uasset','Trail\SK_Trail06.uasset','Trail\T_FieldCloth.uasset','Trail\T_FieldThread_N.uasset','Trail\M_Trail_Ripstop.uasset','Trail\M_Trail_Shell.uasset','Trail\M_Trail_Visor.uasset','Trail\M_Trail_Hardware.uasset','Silver\SK_SilverH.uasset','Silver\SK_PracticeDummy.uasset','Blueprints\BP_PlayerCharacter.uasset','Blueprints\BP_GymMode.uasset','Audio\S_canopy.uasset')) {
    if (!(Test-Path -LiteralPath "$root\Content\Ridge\$name")) {throw "Missing $name"}
}
$fieldParts='Hauler Impeller Winch Spreader PostPack Checkpoint Hold LineClasp LineCradle Pass RailLeaf ReturnCar ScanFrame ServiceFill ServiceShell Cabin06 LivedIn06 ExhibitTray06 ExhibitPrism06 ExhibitHead06 CabinDoor06 CabinSea06 ServiceDeck06 WatchDeck06 ServiceValve06 SightingDeck06 WatchRange06 SightingPlate06 HaulWeb HaulHook WearNorth WearBasin'.Split(' ')
$lineCues='accept award return loss rail lift ridgewind ping send block guard door impact fasten loosen clasp place webbing hardcase foil glass slosh bundle paper loose module reporta1 reporta2 reporta3 reportb1 reportb2 reportb3 reportc1 reportc2 reportc3 apron canopy tidewall shiproom baywash haulclip haulscrape haulcloth wheel wheelstop hatch steelplate loader rackpull0 rackpull1 rackhome0 rackhome1 casedrop0 casedrop1 casedrop2 casedrop3 casedrop4 casedrop5 wakecast flashcast searing casthit'.Split(' ')
$lineRequired=@('Line\T_Districts.uasset','Line\T_Cargo.uasset')
$lineRequired+=@($fieldParts | ForEach-Object {"Field\SM_$_.uasset"})
$lineRequired+=@($lineCues | ForEach-Object {"Line\S_$_.uasset"})
foreach($step in @('plank','gravel','plate','wade','sole')){
    $lineRequired+=@(0..3 | ForEach-Object {"Audio\S_${step}$_.uasset"})
}
$watchObjects='N1 N2 N3 E1 E2 E3 Recorder Tuner Turn Counter Slip Seal Float Cabin Set Memo Ticket Illum'.Split(' ')
$watchSounds='N1 N2 N3 E1 E2 E3 call answer reply0 reply1 reply2 rub tune repair sluice'.Split(' ')
$lineRequired+=@($watchObjects|ForEach-Object {"Field\SM_Watch$_.uasset"})
$lineRequired+=@($watchSounds|ForEach-Object {"Watch\S_$_.uasset"})
foreach($object in 'Radio','Recorder','Clip','Board','Flip','Pump'){
    $lineRequired+="Materials\M_Watch$object.uasset"
    $lineRequired+=@('Base','ORM','Normal'|ForEach-Object {"Field\T_Watch${object}_$_.uasset"})
}
$wardrobe=@("RoadPack","PatrolVest","Rig","Helmet","EarSet","Mask","Vault")
$catalogue=Get-Content -LiteralPath "$root\Source\SurvivalLab\FogStockModels.h" -Raw
$models=@([regex]::Matches($catalogue,'TEXT\("([A-Za-z0-9]+)"\)') | ForEach-Object {$_.Groups[1].Value})
if($models.Count -ne 110 -or @($models|Sort-Object -Unique).Count -ne 110){throw 'Expected 110 unique live display meshes'}
$lineRequired+=@('HandSupply','RoundFrost','RoundClay','SectionClip','SectionLong','DockKnife'|ForEach-Object {"Field\SM_$_.uasset"})
$lineRequired+='Field\SM_PullTab06.uasset'
$lineRequired+=@('Belt38\SK_BeltHanger38.uasset','Holster32\SK_BeltHolster.uasset')
foreach($short in 'BellShort32','PierShort32'){
    foreach($piece in '','_Frame','_Slide','_Base'){
        $lineRequired+="Holster32\SM_${short}${piece}.uasset"
    }
}
foreach($dose in @('Lozenge','NavyFlask','Spirits','VialSet')){
    $lineRequired+=@("Field\SM_${dose}Open.uasset","Field\SM_${dose}Part.uasset")
}
$lineRequired+=@($models|ForEach-Object {"Field\SM_$_.uasset"})
$lineRequired+=@('Field\SM_StockCarrier.uasset','Trail\SK_PatrolBase.uasset','Dispatch\M_Exhibit.uasset',
    'Trail\M_Trail_PatrolDye.uasset','Trail\T_AshCloth.uasset',
    'Trail\M_Trail_Skin06.uasset','Trail\T_PatrolFace.uasset',
    'Trail\M_Trail_TrailPack06.uasset','Field\T_TrailPack06_Base.uasset','Field\T_TrailPack06_ORM.uasset','Field\T_TrailPack06_Normal.uasset',
    'Trail\M_Trail_RailPouch.uasset','Field\T_RailPouch_Base.uasset','Field\T_RailPouch_ORM.uasset','Field\T_RailPouch_Normal.uasset',
    'Trail\M_Trail_HighCut.uasset','Field\T_HighCut_Base.uasset','Field\T_HighCut_ORM.uasset','Field\T_HighCut_Normal.uasset',
    'Crew\SK_CrewSmith.uasset','Crew\SK_CrewDeck.uasset',
    'Dispatch\T_Signals.uasset','Dispatch\T_RidgePlan.uasset','Dispatch\T_BasinPlan.uasset')
foreach($part in $wardrobe){foreach($level in 1..3){
    $id="$part$level"
    if($id -notin $models){throw "Unlisted wearable: $id"}
    $lineRequired+="Trail\SK_$id.uasset"
}}
foreach($face in 'DispatchMedium.ttf','DispatchHeavy.ttf','BarlowCondensed-Bold.ttf','Rajdhani-SemiBold.ttf'){
    $path=Join-Path "$root\Content\FogFonts" $face
    if(!(Test-Path -LiteralPath $path -PathType Leaf) -or (Get-Item -LiteralPath $path).Length -lt 40000){throw "Missing typeface $face"}
    if([BitConverter]::ToUInt32([IO.File]::ReadAllBytes($path),0) -ne 256){throw "Invalid TrueType signature $face"}
}
foreach($license in 'Barlow-OFL.txt','Noto-OFL.txt','Rajdhani-OFL.txt'){
    if(!(Test-Path -LiteralPath "$root\Content\FogFonts\$license" -PathType Leaf)){throw "Missing $license"}
}
foreach($model in 'RepairShed','CrewTools06','RepairBench','GearRack','WaitingBench','ArmsLockers06','ArmsSign06'){
    $lineRequired+="RepairRoom\SM_$model.uasset"
}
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
'RIDGE_LOCAL_CHECK_OK'
