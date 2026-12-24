[CmdletBinding()]
param(
    [ValidateSet('Movement','Clinic','ClinicUI','Steps','Apron','Display','Kit','Fallen','Repair','Weather','Acoustics','Hands','Ammo','PilotAid','Toss','Motion','Stores','StoresRead','Staging','StagingRead','GunDesk','GunDeskRead','Climb','Terrain','BasinClimb','Stride','Reel','Portrait','Pair','Route','Profile','Input','Audio','Rival','Fog','Recover','Basin','Career','CareerRead','LedgerGuard','Migrate','MigrateRead','Gates','Contest','Visitor','VisitorPlay','Signal','RouteRace','Line','LineRead','LineWalk','LineContest','Call','CallRead','Answer','AnswerRead','CallOld','CallOldRead','CallFault','CallWalk','CallEast','CallPractice','CallMix','Fabrication','FabricationRead','FabricationBatch','FabricationBatchRead','Service','ServiceRead','ServiceOld','ServiceOldRead','Visor','VisorRead','VisorOld','VisorOldRead','CallSigns','Cabin','CabinRead')][string]$Case='Movement',
    [string]$Engine='',
    [string]$Game='',
    [int]$Width=1440,[int]$Height=810,
    [int]$Port=17883,
    [ValidateRange(0,2)][int]$Rank=0,
    [ValidateSet(30,60,90,120)][int]$FixedRate=60,
    [switch]$NoFrames,
    [switch]$Dodge,
    [ValidateSet('Bleed','BleedLow','BleedProne','Low','Prone','Expired','Exit')][string]$EndView,
    [switch]$Mix,
    [switch]$Circuit,
    [switch]$Stops,
    [switch]$GaitView,
    [switch]$WalkView,
    [switch]$FullStride,
    [switch]$CrossStride,
    [switch]$BootView,
    [switch]$Geometry,
    [switch]$Fit,
    [switch]$Appearance,
    [switch]$KitBasin,
    [switch]$NightWatch,
    [ValidateRange(-1,23)][int]$LightHour=-1,
    [ValidateSet('Tech','Boat','Records','Timed','Legacy','Revisit','OldPath')][string]$Origin,
    [ValidateSet('Keep','Hide','Poor','ShoreTech','ShoreLeave','ShoreOffice','LandWalk','LandPair','Camp','MoveAir','MoveSelf','MoveAwait','MoveHome','Visit','Party','PartyFull','Loot','Brief')][string]$Duty,
    [ValidateSet('TigerA','TigerB','TigerRouteB','HallA','HallB','LabA','LabB','LabMoveA','LabMoveB','CampusA','CampusB','CampusTourB','HallPassB','HallFailB','HallPowerB','HallLossB')][string]$Street,
    [switch]$Bulletin,
    [switch]$Rescue,
    [switch]$RescueDrop,
    [int]$YardSeed=0,
    [switch]$MedStock,
    [switch]$BakeDummy,
    [switch]$MotionClip,
    [switch]$ActionClip,
    [switch]$PackingView,
    [switch]$CycleView,
    [switch]$CycleLowLight,
    [switch]$BladeView,
    [switch]$FormView,
    [switch]$ShoulderView,
    [switch]$CollarView,
    [switch]$CrowdProfile,
    [switch]$SlotView,
    [switch]$RigView,
    [switch]$RampView,
    [switch]$RunView,
    [switch]$StepView,
    [switch]$TurnView,
    [switch]$HandMotion,
    [switch]$StationView,
    [switch]$KneeFire,
    [switch]$LedgePoint,
    [switch]$SingleArm,
    [switch]$SightLight,
    [switch]$AidView,
    [switch]$HitView,
    [switch]$BerthView,
    [switch]$ReadyView,
    [switch]$DelayedDrop,
    [switch]$FieldFit,
    [switch]$PistolFit,
    [switch]$PistolClip,
    [switch]$LaneCheck,
    [ValidateSet('Drawer','Gun','Index','Watch','Recipe','Sale','Personal')][string]$Bookmark,
    [switch]$ImpactView,
    [switch]$TypeAudit,
    [switch]$SitePrint,
    [switch]$FileCache,
    [switch]$ColdCache,
    [switch]$PreviousClips,
    [switch]$ReopenClips,
    [int]$MaxSeconds=420,
    [ValidatePattern('^[a-zA-Z0-9_-]{0,48}$')][string]$ProofGroup='',
    [ValidateSet(-1,0,1,2,3)][int]$VisualTier=-1,
    [switch]$QuayView,
    [switch]$GateView,
    [string]$Suffix='',
    [ValidateSet(0,70,75,80,85,90,95,100,105,110)][int]$PackingFov=0
)
$ErrorActionPreference='Stop'
# UE 5.9's offline mixer takes its tick interval during hardware setup,
# before the game's fixed rate takes effect. Match it for listening captures.
if(($Case -eq 'Acoustics' -or $CycleView) -and !$PSBoundParameters.ContainsKey('FixedRate')){$FixedRate=30}
if($PackingFov -and !$PackingView){throw 'PackingFov requires PackingView'}
if(($Rescue -and ($Case -ne 'Pair' -or !$Suffix -or !$ProofGroup)) -or ($RescueDrop -and !$Rescue)){throw 'Rescue requires an isolated Pair run'}
if($Case -eq 'Pair' -and $KitBasin -and !$Rescue){throw 'Pair needs a field exercise to use KitBasin'}
if($GateView -and ($Case -ne 'Weather' -or $NoFrames -or !$ProofGroup -or !$Suffix)){throw 'GateView requires an isolated offscreen route'}
if($QuayView -and ($Case -ne 'Route' -or $NoFrames -or !$ProofGroup -or !$Suffix)){throw 'QuayView requires an isolated offscreen route'}
if($VisualTier -ge 0 -and (!$ProofGroup -or !$Suffix -or $NoFrames -or $Game)){throw 'VisualTier requires an isolated editor render'}
if($LightHour -ge 0 -and (!$ProofGroup -or !$Suffix -or $NoFrames -or !(($Case -eq 'Service' -and $FieldFit) -or ($Case -eq 'Cabin' -and ($Street -or $Duty -eq 'LandWalk')) -or $Case -in 'Motion','Ammo','Hands','Kit','Fallen','PilotAid','Toss','Repair','Visor'))){throw 'LightHour requires an isolated kit, sight, district or field-fit rendering'}
if($NightWatch -and ($Case -ne 'Basin' -or !$Suffix -or !$ProofGroup)){throw 'NightWatch requires an isolated Basin run'}
if($EndView -and ($Case -ne 'Fog' -or !$Suffix -or !$ProofGroup -or $NoFrames)){throw 'EndView requires an isolated rendered Fog case'}
if($PackingView -and ($Case -ne 'Ammo' -or $NoFrames -or !$ProofGroup -or $MotionClip -or $ActionClip)){throw 'PackingView requires an isolated Ammo render'}
if($CycleView -and ($Case -ne 'Ammo' -or $NoFrames -or !$ProofGroup -or $MotionClip -or $ActionClip -or $PackingView)){throw 'CycleView requires an isolated Ammo render'}
if($CycleLowLight -and !$CycleView){throw 'CycleLowLight requires CycleView'}
if($BladeView -and ($Case -ne 'Ammo' -or $NoFrames -or !$ProofGroup -or $CycleView -or $MotionClip -or $ActionClip -or $PackingView)){throw 'BladeView requires an isolated Ammo render'}
if($CrowdProfile -and ($Case -ne 'Motion' -or $NoFrames -or !$ProofGroup -or !$Suffix -or $Rank -ne 2 -or $MotionClip -or $ActionClip -or $RigView -or $ShoulderView -or $RampView -or $CollarView)){throw 'CrowdProfile requires a separate Motion render with Rank 2, Suffix and ProofGroup'}
if($SlotView -and ($Case -ne 'Kit' -or $NoFrames -or !$ProofGroup -or !$Suffix)){throw 'SlotView requires a separate Kit render with Suffix and ProofGroup'}
if($CollarView -and ($Case -ne 'Motion' -or $NoFrames -or !$ProofGroup -or $MotionClip -or $ActionClip -or $RigView -or $ShoulderView -or $RampView)){throw 'CollarView requires its own Motion render'}
if($RigView -and ($Case -ne 'Motion' -or $NoFrames -or !$ProofGroup -or $MotionClip -or $ActionClip -or $ShoulderView -or $RampView)){throw 'RigView requires its own Motion render'}
if($FormView -and ($Case -ne 'Motion' -or $NoFrames -or !$ProofGroup -or !$Suffix -or $MotionClip -or $ActionClip -or $RigView -or $ShoulderView -or $RampView -or $CollarView -or $CrowdProfile -or $SingleArm -or $HandMotion)){throw 'FormView requires an isolated Motion render with Suffix and ProofGroup'}
if($ShoulderView -and ($Case -ne 'Motion' -or $NoFrames -or !$ProofGroup -or $MotionClip -or $ActionClip)){throw 'ShoulderView requires an isolated Motion render'}
if($RampView -and ($Case -ne 'Motion' -or $NoFrames -or !$ProofGroup -or $ActionClip -or $ShoulderView)){throw 'RampView requires an isolated Motion render'}
if($RunView -and ($Case -ne 'Motion' -or $NoFrames -or !$ProofGroup -or !$Suffix -or $MotionClip -or $ActionClip -or $RampView -or $ShoulderView -or $RigView -or $CollarView -or $CrowdProfile)){throw 'RunView needs a separate Motion render'}
if($StepView -and ($Case -ne 'Motion' -or $NoFrames -or !$ProofGroup -or !$Suffix -or $MotionClip -or $ActionClip -or $RampView -or $RunView -or $ShoulderView -or $RigView -or $CollarView -or $CrowdProfile)){throw 'StepView needs a separate Motion render'}
if($HandMotion -and ($Case -ne 'Motion' -or $NoFrames -or !$ProofGroup -or !$Suffix -or $MotionClip -or $ActionClip -or $StepView -or $TurnView -or $RunView -or $ShoulderView -or $RigView -or $CollarView -or $CrowdProfile)){throw 'HandMotion needs a separate Motion render, optionally with RampView'}
if(($KneeFire -or $LedgePoint) -and (($KneeFire -and $LedgePoint) -or $Case -ne 'Motion' -or $NoFrames -or !$ProofGroup -or !$Suffix -or $HandMotion -or $RampView -or $MotionClip -or $ActionClip -or $StepView -or $TurnView -or $RunView -or $ShoulderView -or $RigView -or $CollarView -or $CrowdProfile)){throw 'KneeFire and LedgePoint need separate isolated Motion renders'}
if($SingleArm -and ($Case -ne 'Motion' -or $KneeFire -or $LedgePoint -or $NoFrames -or !$ProofGroup -or !$Suffix -or $HandMotion -or $RampView -or $MotionClip -or $ActionClip -or $StepView -or $TurnView -or $RunView -or $ShoulderView -or $RigView -or $CollarView -or $CrowdProfile)){throw 'SingleArm needs a separate isolated Motion render'}
if($TurnView -and ($Case -notin 'Motion','Cabin' -or $NoFrames -or !$ProofGroup -or !$Suffix -or $MotionClip -or $ActionClip -or $RampView -or $RunView -or $ShoulderView -or $RigView -or $CollarView -or $CrowdProfile -or $StepView -or $Mix -or $LaneCheck -or $Bookmark -or $BerthView -or $ReadyView)){throw 'TurnView needs its own Motion or Cabin render'}
if($AidView -and ($Case -ne 'Hands' -or $NoFrames -or !$ProofGroup)){throw 'AidView requires an isolated Hands render'}
if($HitView -and ($Case -ne 'Fallen' -or $NoFrames -or !$ProofGroup)){throw 'HitView requires an isolated Fallen render'}
if($PistolClip -and (!$PistolFit -or $Case -ne 'Service' -or !$Suffix -or !$ProofGroup -or $NoFrames)){throw 'PistolClip requires an isolated rendered Service PistolFit test'}
if($LaneCheck -and ($Case -ne 'Cabin' -or $Bookmark -or $BerthView -or $Mix -or !$Suffix -or !$ProofGroup -or $NoFrames)){throw 'LaneCheck requires an isolated rendered Cabin test'}
if($SightLight -and ($Case -ne 'Visor' -or !$Suffix -or !$ProofGroup -or $NoFrames -or $MotionClip)){throw 'SightLight requires a dedicated rendered Visor test'}
if($PistolFit -and !$FieldFit){throw 'PistolFit requires FieldFit'}
if($FieldFit -and ($Case -notin 'Service','ServiceRead' -or !$Suffix -or !$ProofGroup -or $NoFrames)){throw 'FieldFit requires isolated Service or ServiceRead with an offscreen viewport'}
if($SitePrint -and ($Case -ne 'Cabin' -or $Street -notin 'TigerA','HallA','LabA','CampusA' -or $NoFrames -or $Game -or $Width*9 -ne $Height*16)){throw 'Field card export needs a 16:9 isolated editor street and frames'}
if($Street -and ($Case -notin 'Cabin','CabinRead' -or !$Suffix -or !$ProofGroup -or $Mix -or $Bookmark -or $Duty -or $Origin -or $Bulletin -or $LaneCheck -or $BerthView -or $ReadyView)){throw 'Use Street by itself on an isolated Cabin slot'}
if($Duty -and ($Case -notin 'Cabin','CabinRead' -or !$Suffix -or !$ProofGroup -or $Mix -or $Bookmark -or $Origin -or $Bulletin -or $LaneCheck -or $BerthView -or $ReadyView)){throw 'Use Duty by itself on an isolated Cabin slot'}
if($Origin){
    if($Bulletin){throw 'Use either Origin or Bulletin'}
    $Bulletin=$true
}
if($Bulletin -and ($Case -notin 'Cabin','CabinRead' -or !$Suffix -or !$ProofGroup -or $Mix -or $Bookmark -or $BerthView -or $ReadyView -or $LaneCheck)){throw 'Bulletin requires its own Cabin or CabinRead suffix'}
if($Bookmark -and ($Case -notin 'Cabin','CabinRead' -or !$Suffix -or !$ProofGroup -or $Mix -or $BerthView)){throw 'Bookmark requires an isolated Cabin writer or reader'}
if($DelayedDrop -and ($Case -ne 'Visitor' -or $Rank -ne 0 -or $FixedRate -ne 30)){throw 'DelayedDrop replays the rank zero Visitor scenario at 30 Hz'}
if($ReadyView -and ($Case -ne 'Cabin' -or $NoFrames -or !$ProofGroup -or !$Suffix -or $Mix -or $LaneCheck -or $Bookmark -or $BerthView)){throw 'ReadyView requires its own Cabin render'}
if($BerthView -and ($Case -ne 'Cabin' -or $NoFrames -or !$ProofGroup -or $Mix)){throw 'BerthView requires an isolated Cabin render'}
if($ImpactView -and ($Case -ne 'Ammo' -or $NoFrames -or !$ProofGroup -or $CycleView -or $BladeView -or $MotionClip -or $ActionClip -or $PackingView)){throw 'ImpactView requires an isolated Ammo render'}
if($ActionClip -and ($Case -ne 'Ammo' -or $NoFrames -or !$ProofGroup -or $MotionClip)){throw 'ActionClip requires a rendered Ammo pass and its own named proof group'}
if($MotionClip -and (($Case -notin 'Visor','Ammo' -and !$HitView -and !$BerthView -and !$RampView) -or $NoFrames -or !$ProofGroup)){throw 'MotionClip requires Visor, Ammo, RampView, BerthView or HitView with rendering in a named proof group'}
if($KitBasin -and $Case -notin 'Pair','Kit','Fallen','Repair','Weather','Acoustics','Hands','Ammo','PilotAid','Toss','Motion','Service','ServiceRead','Visor','VisorRead','CallSigns'){throw '-KitBasin requires Kit, Motion, Service, Visor or CallSigns'}
if($StationView -and ($Case -ne 'LineContest' -or !$Suffix -or !$ProofGroup -or $NoFrames -or $FixedRate -ne 30)){throw 'StationView needs a rendered LineContest with a suffix, group and 30 Hz reference clock'}
if($Circuit -and $Case -ne 'LineWalk'){throw '-Circuit requires the LineWalk route'}
if($Mix -and $Case -notin 'Cabin','CabinRead','LineWalk','Call','Answer','CallWalk','CallEast'){throw '-Mix requires a relay or watch route'}
if($Fit -and ($Game -or $Case -ne 'Movement')){throw '-Fit needs the editor Movement check'}
$root=Split-Path -Parent $PSScriptRoot
if($Dodge -and ($Case -notin 'Terrain','BasinClimb' -or !$Suffix)){throw 'Dodge requires an isolated terrain fixture'}
if(!$Game){& "$PSScriptRoot\CheckType.ps1"}
. "$PSScriptRoot\Engine59.ps1"
$logs=Join-Path $root 'Saved\RidgeTests'
$plotSignals=@()
$visitFiles=@()
$coldOwner=$null
if($ColdCache -and (!$FileCache -or $Game -or $Suffix -notmatch '^[a-zA-Z0-9_]{1,16}$')){
    throw 'ColdCache requires a separate FileCache suffix on the editor target'
}
if($FileCache -and !$Game){
    # UE 5.9 FileSystemCacheStore on Windows aborts at 119 characters.
    # Keep the existing warm cache for short checkouts.
    $cachePath=Join-Path $logs 'AssetCache'
    if($cachePath.Length -ge 119){$cachePath=Join-Path $root 'Saved\DDC'}
    if($ColdCache){
        $cachePath=Join-Path $logs ('Cold_'+$Suffix)
        if(Test-Path -LiteralPath $cachePath){throw 'ColdCache cannot reuse an existing directory'}
    }
    if($cachePath.Length -ge 119){
        throw "UE 5.9 needs a file cache path under 119 characters. Omit -FileCache for normal Zen or shorten the checkout path: $cachePath"
    }
}
New-Item -ItemType Directory -Path $logs -Force|Out-Null
if($Suffix -notmatch '^[a-zA-Z0-9_-]*$'){throw 'Invalid log suffix'}
if($GaitView -and ($Case -ne 'Stride' -or !$ProofGroup -or $Stops)){throw 'GaitView requires a separate Stride proof group'}
if($FullStride -and !$GaitView){throw 'FullStride requires -GaitView'}
if($WalkView -and (!$GaitView -or $FullStride -or $CrossStride)){throw 'WalkView requires a separate -GaitView'}
if($BootView -and !$CrossStride){throw 'BootView requires -GaitView -CrossStride'}
if($CrossStride -and (!$GaitView -or $FullStride)){throw 'CrossStride requires a separate -GaitView'}
if($Game){
  $exe=(Get-Item -LiteralPath $Game).FullName
  $project=@()
  $win64=Split-Path -Parent $exe
  $nested=Join-Path $win64 'SurvivalLab\Binaries\Win64\SurvivalLab.exe'
  if(Test-Path -LiteralPath $nested){
      throw 'Supply the Win64 game directly under SurvivalLab\Binaries\Win64 for unattended checks. The outer launcher starts a separate process.'
  }
  Test-FogBinary $exe
  $receipt=Join-Path $win64 'SurvivalLab.target'
  if(Test-Path -LiteralPath $receipt){Test-FogTarget $receipt}
} else {
  $Engine=Resolve-FogEngine -EnginePath $Engine
  & "$PSScriptRoot\BuildEditor.ps1" -Engine $Engine
  $exe=(Get-Item -LiteralPath (Join-Path $Engine 'Binaries\Win64\UnrealEditor-Cmd.exe')).FullName
  $project=@('"'+(Join-Path $root 'SurvivalLab.uproject')+'"')
}
$script:running=[Collections.Generic.List[object]]::new()
function Start-RidgeProcess([string]$Name,[string[]]$Extra,[bool]$Render=$false) {
    $log=Join-Path $logs ($Name+$Suffix+'.log')
    $paramsList=@($project)+$Extra+@('-unattended','-NoSplash','-NoSound','-NoLiveCoding','-NoLogWindow','-NoScreenMessages','-nosourcecontrol','-nop4','-NoSteam','-NoPause','-NoVSync','-NoLoadingScreen','-NoMovies','-Multiprocess','-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',('-abslog="'+$log+'"'))
    if($Case -in 'Audio','CallMix','Acoustics' -or $Mix -or $CycleView -or $Bulletin){
        $paramsList=@($paramsList | Where-Object {$_ -ne '-NoSound'})+@('-DeterministicAudio','-AudioMixer','-AllowAudioInCommandlet','-NoAudioThread','-ini:Engine:[Audio]:UnfocusedVolumeMultiplier=1.0')
    }
    if($FileCache -and !$Game){
        # Opt-in for an isolated editor that cannot reach the per-user Zen
        # service. Reuse installed paks, keep local writes under Saved.
        $paramsList+=@('-DDC=(ProjectPak,InstalledProjectPak,EnginePak=InstalledEnginePak,Local)',
            ('-LocalDataCachePath="'+$cachePath+'"'))
    }
    if($ProofGroup){$paramsList+="-RidgeProofGroup=$ProofGroup"}
    if($TypeAudit){$paramsList+='-RidgeTypeAudit'}
    if($GateView){$paramsList+='-RidgeGateView'}
    if($QuayView){$paramsList+='-RidgeQuay'}
    if($Render){
        if($VisualTier -ge 0){
            # Process-only hardware comparisons. Do not edit GameUserSettings.
            $cmdList=@($paramsList | Where-Object {$_ -like '-ExecCmds=*'} | ForEach-Object {$_.Substring(10).Trim('"')})
            $paramsList=@($paramsList | Where-Object {$_ -notlike '-ExecCmds=*'})
            $cmdList+=@('ViewDistance','AntiAliasing','Shadow','GlobalIllumination','Reflection','PostProcess','Texture','Effects','Foliage','Shading' | ForEach-Object {"sg.$($_)Quality $VisualTier"})
            $paramsList+=@("-RidgeVisualTier=$VisualTier",('-ExecCmds="'+($cmdList -join ',')+'"'))
        }
        $paramsList+=@('-RenderOffscreen','-windowed',"-ResX=$Width","-ResY=$Height",'-ForceRes','-d3d11',
            '-ini:Engine:[DevOptions.Shaders]:NumUnusedShaderCompilingThreads=16,[DevOptions.Shaders]:PercentageUnusedShaderCompilingThreads=68')
    }else{$paramsList+=@('-nullrhi')}
    $proc=Start-Process -FilePath $exe -WorkingDirectory $root -ArgumentList $paramsList -PassThru -WindowStyle Hidden
    $job=[pscustomobject]@{Process=$proc;File=$log;Name=$Name;Started=[datetime]::UtcNow}
    $script:running.Add($job)
    Write-Host "Launched $Name PID $($proc.Id) $log"
    return $job
}
function Wait-RidgeProcess($Job) {
    if (!$Job.Process.WaitForExit($MaxSeconds*1000)){throw "Timeout $($Job.Name)"}
    if(!(Test-Path -LiteralPath $Job.File)){throw "No runtime log for $($Job.Name)"}
    $record=Get-Content -LiteralPath $Job.File
    # UE can substitute its default grid even when every gameplay assertion passed.
    $missingUsage = @($record -match 'LogMaterial: Warning: Material /Game/Ridge/.* missing usage flag ')
    if($missingUsage.Count){throw "Fallback material in $($Job.File) - $($missingUsage[0])"}
    if(!($record -match 'FOGLINE_ENGINE ')){throw "Game stopped before reporting the engine version (exit $($Job.Process.ExitCode)). See $($Job.File)"}
    if(!($record -match 'FOGLINE_ENGINE 5\.9\.\d+\s')){throw "Game was not running under UE 5.9. See $($Job.File)"}
    $record | Select-String -Pattern 'FOGLINE_ENGINE|RIDGE_END|RIDGE_CHECK|RIDGE_FRAME|RIDGE_PERF|RIDGE_RIVAL|RIDGE_AUDIO|FOG_|Ridge mesh bones|Fatal error|Assertion failed|Ensure condition failed|LogWindows: Error: Error' | ForEach-Object {Write-Host $_.Line}
    if($Dodge){
        $map=if($Job.Name -eq 'Terrain'){'ridge'}else{'basin'}
        $proof=@($record -match "RIDGE_CHECK PASS\s+dodge $map \d+ [+-]1 travel ")
        if($proof.Count -ne 26 -or !($record -match "RIDGE_CHECK PASS\s+dodge $map 12 \+1 travel ") -or
            @($record -match 'mid-stride body follows direction').Count -ne 10){
            throw "Incomplete prone dodge checks. See $($Job.File)"
        }
    }
    if($Job.Name -eq 'Display' -and (!($record -match 'Slate\.EnableSyntheticCursorMoves = "false"') -or
        !($record -match 'RIDGE_CHECK PASS\s+one physical item after a drag round trip') -or
        !($record -match 'RIDGE_CHECK PASS\s+ui-23-report') -or !($record -match 'RIDGE_CHECK PASS\s+short flick keeps its original starting point'))){
        throw "Incomplete offscreen input test: $($Job.File)"
    }
    if($Job.Name -eq 'Repair'){
        $map=if($KitBasin){1}else{0}
        foreach($proof in @("repair room on live map $map",'both doorways clear','rival navigation connects',
            'FREIGHT sides','FREIGHT rear','FREIGHT roof','FREIGHT table','FREIGHT doorway',
            'ARMOURY doors','ARMOURY rear wall','ARMOURY walk through','ARMOURY walk out',
            'FREIGHT walk in','FREIGHT walk out','cannot reach the worktop','rival walks inside and loots only one item','F6 restores the picked item','repair room re-entry does not respawn')){
            if(!($record -match ('RIDGE_CHECK PASS\s+'+[regex]::Escape($proof)))){throw "Missing Repair check '$proof'. Inspect $($Job.File)"}
        }
        $fixtures=if($KitBasin){14}else{17}
        foreach($proof in @('F opens only the visible object','taking article clears the 3D shelf','F6 shelf position')){
            if([regex]::Matches(($record -join "`n"),('RIDGE_CHECK PASS\s+'+[regex]::Escape($proof))).Count -ne $fixtures){
                throw "Missing repair room item checks '$proof'. Inspect $($Job.File)"
            }
        }
    }
    if($Job.Name -eq 'Kit' -and !$SlotView){
        $map=if($KitBasin){1}else{0}
        foreach($proof in @('export every physical kind','held run stays first person','low to prone pelvis',
            'prone preview matches field head, torso, hands and both feet','rotating keeps live joints aligned','running snapshot replaces prone pose',
            'short pocket rejects tall item','long pocket preserves deliberate gaps','half-full pocket rejects long item',
            'rejected searched item remains in the world','left-handed field and prone preview','matching label retains exact fittings','field switch finishes',
            'overlapping long tile rejected','removed second object','full pack and both mounts fit',
            'occupied right mount stays right','restored card swaps the correct physical copies once',
            'pack re-equip grants no additional supplies','action lens respects occlusion',
            "real map $map shelter",'runner brakes naturally while preview keeps pace','health screen shows actual stopped runner','field actor continues blinking',
            'plain jump stays in first person','vault camera releases before landing','exit on live map with no player writes',
            'visible injury response precedes precise readings','a near miss conceals the reading',
            'exactly two wound badges','post-treatment inspection confirms the remaining fracture',
            'the live bag shows a bounded new injury response','the report owns its own transition',
            'an incoming strike while in Tab','timeout closes the live bag','inventory cannot fire')){
            if(!($record -match ('RIDGE_CHECK PASS\s+'+[regex]::Escape($proof)))){
                throw "Missing Kit check '$proof'. Verify the module and inspect $($Job.File)"
            }
        }
    }
    if($Job.Name -eq 'PilotAid'){
        foreach($proof in @('low health without an eligible wound','a real hit stops treatment','the injured pilot now closes',
            'only after searching can the runner','bag treatment completes once')){
            if(!($record -match ('RIDGE_CHECK PASS\s+'+[regex]::Escape($proof)))){
                throw "Missing pilot treatment check '$proof' in $($Job.File)"
            }
        }
    }
    if($Job.Name -in 'Visor','VisorRead'){
        if($SightLight -and !($record -match 'RIDGE_CHECK PASS\s+completed both contrast and low light passes')){throw "Incomplete sight lighting. Inspect $($Job.File)"}
        if($SightLight){ & "$PSScriptRoot\TestSightContrast.ps1" -Directory (Join-Path $root "Saved\RidgeProof\$ProofGroup") -Since $Job.Started }
        $visorChecks=if($PreviousClips -and $Job.Name -eq 'VisorRead'){
            $change=if($ReopenClips){'cold reopen finds old partials plus the new full order and valid digest'}else{'migration adds exactly one mixed 30 magazine without replacing old gear'}
            @('v10 extraction restores all three 12-capacity magazines and distinct orders',$change)
        }elseif($Job.Name -eq 'VisorRead'){@('cold start restores both distinct objects')}else{
            @('depot reserves two real objects','right-handed ready pose','hand contact changes glove shape','commit once, return the old item')
        }
        foreach($proof in $visorChecks){
            if(!($record -match ('RIDGE_CHECK PASS\s+'+[regex]::Escape($proof)))){
                throw "Missing optics check '$proof' in $($Job.File)"
            }
        }
    }
    if($LaneCheck){
        foreach($phase in 'all 360 launched projectiles measured','trigger frame sight error','same frame sight error','preserve real muzzle offset'){
            if(!($record -match ("RIDGE_CHECK PASS\s+"+$phase))){throw "Missing range check $phase in $($Job.File)"}
        }
    }
    if($FieldFit){
        $must=if($Job.Name -eq 'ServiceRead'){'field attachments and damaged plates survive cold restart'}else{'field fitting complete with every physical instance accounted for'}
        if(!($record -match ('RIDGE_CHECK PASS\s+'+[regex]::Escape($must)))){throw "Missing refit proof in $($Job.File)"}
    }
    if($PistolFit){
        $proofName=if($Job.Name -eq 'ServiceRead'){'wearable pistol and both rifles survive restart'}else{'pistol uses its own magazine without consuming rifle feed'}
        if(!$FieldFit -or !($record -match ('RIDGE_CHECK PASS\s+'+[regex]::Escape($proofName)))){throw "Missing sidearm proof in $($Job.File)"}
        if(!$Game -and $Job.Name -eq 'Service'){
            foreach($phase in '11-drawn-empty','12-reload','13-hip','14-aim','12a-outgoing','12c-incoming'){
                if(!($record -match ("RIDGE_CHECK PASS\s+support "+$phase+' L palm='))){
                    throw "Missing short pistol contact at $phase in $($Job.File)"
                }
            }
        }
        if($Job.Name -eq 'Service'){
            foreach($phase in 'H transfers the pistol','left hand fires from its own muzzle','H waits while the right glove','delayed hand change completes','reversing a handoff'){
                if(!($record -match ("RIDGE_CHECK PASS\s+"+$phase))){throw "Missing pistol hand change at $phase in $($Job.File)"}
            }
            if(!$Game){
                foreach($phase in '17-left-ready','18-left-aim','19-left-out','20-left-in'){
                    if(!($record -match ("RIDGE_CHECK PASS\s+support "+$phase+' R palm='))){throw "Missing left pistol contact at $phase"}
                }
            }
        }
        if($Job.Name -eq 'ServiceRead' -and !($record -match 'RIDGE_CHECK PASS\s+reopening the solo ledger keeps the belt')){
            throw "Missing solo sidearm round trip in $($Job.File)"
        }
    }
    if($AidView -and !$Game){
        foreach($sample in @('first visible aid grip','aid contact trial=','lifted pinch','pinched part')){
            $count=if($sample.StartsWith('first') -or $sample.StartsWith('aid')){28}else{8}
            $trials=@($record | ForEach-Object {
                if($_ -match ("RIDGE_CHECK PASS\s+"+[regex]::Escape($sample)+"\s*(\d+)\s")){[int]$Matches[1]}
            } | Sort-Object -Unique)
            if($trials.Count -ne $count){throw "$sample has $($trials.Count) of $count trials. Inspect $($Job.File)"}
        }
    }
    if($ReadyView -and !($record -match 'RIDGE_CHECK PASS\s+completed fitting low ready review')){
        throw "Incomplete fitting review. Inspect $($Job.File)"
    }
    if($SlotView -and !($record -match 'RIDGE_CHECK PASS\s+completed live primary slot changes')){
        throw "Incomplete primary changes. Inspect $($Job.File)"
    }
    if($CrowdProfile -and (!($record -match 'RIDGE_CHECK PASS\s+completed live crowd frame profile') -or
        [regex]::Matches($record,'CROWD_FRAME map=[01] block=[0-3] visible=[48] frames=500 ').Count -ne 4)){
        throw "Incomplete crowd rendering profile, see $($Job.Name)"
    }
    if($CollarView -and !($record -match 'RIDGE_CHECK PASS\s+completed collar and shoulder transfer review')){
        throw "Incomplete collar review. Inspect $($Job.File)"
    }
    if($RigView -and !($record -match 'RIDGE_CHECK PASS\s+completed empty and equipped webbing review')){
        throw "Incomplete idle webbing review. Inspect $($Job.File)"
    }
    if($FormView -and !($record -match 'RIDGE_CHECK PASS\s+completed four primary close views')){
        throw "Incomplete primary form review. Inspect $($Job.File)"
    }
    if($ShoulderView -and !($record -match 'RIDGE_CHECK PASS\s+both shoulders and sight alignment verified')){
        throw "Incomplete shoulder review. Inspect $($Job.File)"
    }
    if($RampView -and !($record -match 'RIDGE_CHECK PASS\s+completed both ramp directions')){
        throw "Incomplete ramp review. Inspect $($Job.File)"
    }
    if($HandMotion -and !($record -match 'RIDGE_CHECK PASS\s+completed moving glove review')){
        throw "Incomplete hand motion. Inspect $($Job.File)"
    }
    if($KneeFire -and !($record -match 'RIDGE_CHECK PASS\s+knee fire ends with a fresh supported shot')){
        throw "Incomplete knee fire. Inspect $($Job.File)"
    }
    if($LedgePoint -and !($record -match 'RIDGE_CHECK PASS\s+completed ledge pointing on both sides and a low vault')){
        throw "Incomplete ledge pointing. Inspect $($Job.File)"
    }
    if($SingleArm -and !($record -match 'RIDGE_CHECK PASS\s+completed bilateral one-arm transitions')){
        throw "Incomplete shoulder transitions. Inspect $($Job.File)"
    }
    if($RunView -and !($record -match 'RIDGE_CHECK PASS\s+completed running load comparison')){
        throw "Incomplete running review. Inspect $($Job.File)"
    }
    if($TurnView -and !($record -match 'RIDGE_CHECK PASS\s+completed stationary turn')){
        throw 'Standing turn not completed'
    }
    if($StepView -and !($record -match 'RIDGE_CHECK PASS\s+completed moving reload and step reversals')){
        throw "Incomplete stride review. Inspect $($Job.File)"
    }
    if($ImpactView -and !($record -match 'RIDGE_CHECK PASS\s+surface strikes verified')){
        throw "Incomplete impact review. Inspect $($Job.File)"
    }
    if($BladeView -and !($record -match 'RIDGE_CHECK PASS\s+knife field controls verified')){
        throw "Knife controls not observed. Inspect $($Job.File)"
    }
    if($CycleView -and !($record -match 'RIDGE_CHECK PASS\s+default shoulder cycle verified')){
        throw "Default shoulder cycle not observed. Inspect $($Job.File)"
    }
    if($PackingFov -and @($record -match "RIDGE_CHECK PASS\s+fixed packing lens $PackingFov verified").Count -ne 6){
        throw "Missing interruption or field of view cases at $PackingFov. Inspect $($Job.File)"
    }
    if($PackingView -and (@($record -match 'RIDGE_CHECK PASS\s+all packing angles').Count -ne 6 -or
        !($record -match 'RIDGE_CHECK PASS\s+full pitch single round and interrupt verified'))){
        throw "Missing packing reach checks. Inspect $($Job.File)"
    }
    if($Job.Name -in 'GunDesk','GunDeskRead' -and !($record -match 'RIDGE_CHECK PASS\s+weapon bench verified')){
        throw "Missing rifle and magazine checks. Inspect $($Job.File)"
    }
    if($Job.Name -in 'Staging','StagingRead' -and !($record -match 'RIDGE_CHECK PASS\s+staged bag verified')){
        throw "Missing deployment bag proof. Inspect $($Job.File)"
    }
    if($Job.Name -eq 'Stores' -and (!($record -match 'RIDGE_CHECK PASS\s+full bag permits a direct drop') -or
        (!$NoFrames -and !($record -match 'RIDGE_CHECK PASS\s+correct empty item returns to the requested rig position')))){
        throw "Missing quick-storage checks. Verify the build and inspect $($Job.File)"
    }
    if($Job.Process.ExitCode -ne 0 -or !($record -match 'RIDGE_END checks=[0-9]+ failed=0 ') -or ($record -match 'Ensure condition failed|RIDGE_CHECK FAIL|Fatal error|LogTemp: Error:')){throw "Validation failed: $($Job.File)"}
}
try {
    if($ColdCache){
        $privateCache=New-Item -ItemType Directory -Path $cachePath -ErrorAction Stop
        $coldOwner=$privateCache.CreationTimeUtc
    }
    if ($Case -eq 'Pair') {
        if($Game){throw 'Run the dedicated editor server from an editor build.'}
        $fieldMap=if(!$Rescue){'/Game/Ridge/Maps/Ridge06'}elseif($KitBasin){'/Game/Ridge/Maps/TidalBasin'}else{'/Game/Ridge/Maps/NorthRidge'}
        $shared=@('-MULTIHOME=127.0.0.1')
        if($Rescue){$shared+='-RidgeRescue'}
        if($RescueDrop){$shared+='-RidgeRescueDrop'}
        $server=Start-RidgeProcess 'Server' (@($fieldMap,'-server',"-port=$Port",'-NoBeacon','-NoPacketHandlerLogging')+$shared)
        $started=$false
        for($i=0;$i -lt 150;$i++){
            if ($server.Process.HasExited){throw 'Dedicated process exited before binding'}
            if((Test-Path -LiteralPath $server.File) -and (Select-String -LiteralPath $server.File -Pattern 'listening on port|GameNetDriver.*listening' -Quiet)){$started=$true;break}
            Start-Sleep -Milliseconds 400
        }
        if(!$started){throw 'Dedicated server never reported listening.'}
        $connect=@("127.0.0.1:$Port",'-game','-RidgeNet','-NoSound')+$shared
        $a=Start-RidgeProcess 'ClientA' ($connect+'-RidgeLead') ($Rescue -and !$NoFrames)
        $b=Start-RidgeProcess 'ClientB' $connect ($Rescue -and !$NoFrames)
        Wait-RidgeProcess $a
        Wait-RidgeProcess $b
        $serverLines=Get-Content -LiteralPath $server.File
        if(!($serverLines -match 'FOGLINE_ENGINE 5\.9\.\d+\s')){throw 'Server did not start with UE 5.9.'}
        if(($serverLines|Select-String -Pattern 'Join succeeded:').Count -lt 2){throw 'Missing joins in server log'}
        if($Rescue -and (!(($serverLines -match 'FOG_CREW join=.*practice=0 human=1').Count -eq 2) -or !($serverLines -match 'FOG_RESCUE_OK'))){throw 'Missing two-player field rescue evidence'}
        if($serverLines -match 'Ensure condition failed|Fatal error|LogTemp: Error:'){throw 'Server reported an error'}
    } else {
        $which=@{Clinic='-RidgeClinic';ClinicUI='-RidgeClinicUI';Movement='-RidgeCheck';Climb='-RidgeClimb';Terrain='-RidgeFog';BasinClimb='-RidgeFog';Stride='-RidgeStride';Reel='-RidgeReel';Portrait='-RidgeReel';Route='-RidgeRoute';Profile='-RidgeProfile';Input='-RidgeInput';Audio='-RidgeAudio';Rival='-RidgeRival';Fog='-RidgeFog';Basin='-RidgeFog';Career='-RidgeFog';CareerRead='-RidgeFog';LedgerGuard='-RidgeFog';Migrate='-RidgeFog';MigrateRead='-RidgeFog';Recover='-RidgeRecover';Gates='-RidgeGates';Contest='-RidgeContest';Visitor='-RidgeContest';VisitorPlay='-RidgeFog'}[$Case]
        if($Case -in 'Signal','RouteRace'){$which='-RidgeContest'}
        $lineCase=$Case -in 'Line','LineRead'
        if($Case -eq 'LineWalk'){$which='-RidgeFog'}
        if($Case -eq 'LineContest'){$which='-RidgeFog'}
        $watchCase=$Case -in 'Call','CallRead','Answer','AnswerRead','CallOld','CallOldRead','CallFault','CallWalk','CallEast','CallPractice','CallMix','Fabrication','FabricationRead','FabricationBatch','FabricationBatchRead','Service','ServiceRead','ServiceOld','ServiceOldRead','Visor','VisorRead','VisorOld','VisorOldRead','CallSigns','Cabin','CabinRead'
        if($lineCase -or $watchCase){$which='-RidgeFog'}
        if($Case -in 'Apron','Steps'){$which='-RidgeClimb'}
        if($Case -in 'Display','Kit','Fallen','Repair','Weather','Acoustics','Hands','Ammo','PilotAid','Toss','Motion','Stores','StoresRead','Staging','StagingRead','GunDesk','GunDeskRead'){$which='-RidgeFog'}
        $paramsList=@('-game',$which)
        if($EndView){$paramsList+="-RidgeEndView=$EndView"}
        if($Case -eq 'Steps'){$paramsList+='-RidgeSteps'}
        if($Case -in 'Apron','Display','Kit','Fallen','Repair','Weather','Acoustics','Hands','Ammo','PilotAid','Toss','Motion'){
            if($NoFrames){throw "$Case requires the renderer. Omit -NoFrames to run it offscreen."}
            if($Case -in 'Display','Kit','Fallen','Repair','Weather','Acoustics','Hands','Ammo','PilotAid','Toss','Motion'){
                if(!$Suffix){throw 'Use a new test suffix for the UI'}
                # Offscreen probes call the scene viewport without applying its capture
                # reply to the desktop. Exclude Slate's extra hover at the OS cursor.
                $paramsList+='-ExecCmds="Slate.EnableSyntheticCursorMoves 0"'
            }
            $paramsList+="-Ridge$Case"
        }
        if($Case -in 'Fallen','Repair','Weather','Acoustics','Hands','Ammo','PilotAid','Toss','Motion'){$paramsList+='-RidgeKit'}
        if($KitBasin){$paramsList+='-RidgeKitBasin'}
        if($NightWatch){$paramsList+='-RidgeNightWatch'}
        if($LightHour -ge 0){$paramsList+="-RidgeLightHour=$LightHour"}
        if($YardSeed -and $Case -eq 'Repair'){$paramsList+="-RidgeYardSeed=$YardSeed"}
        if($PackingFov){$paramsList+="-RidgePackingFov=$PackingFov"}
        if($MedStock){
            if($Case -notin 'Fabrication','FabricationRead' -or !$Suffix){throw 'Use -MedStock with Fabrication or FabricationRead and an isolated suffix'}
            $paramsList+='-RidgeMedStock'
        }
 if($BakeDummy){
    if($Case -ne 'Clinic' -or $Game){throw 'Use an editor Clinic test for the mannequin mesh'}
    $paramsList+='-RidgeBakeDummy'
 }
        if($MotionClip){$paramsList+='-RidgeMotionClip'}
        if($ActionClip){$paramsList+='-RidgeActionClip'}
        if($PackingView){$paramsList+='-RidgePackingView'}
        if($SitePrint){$paramsList+='-RidgeSitePrint'}
        if($Street){$paramsList+=@('-RidgeStreet',"-Street=$Street");if($Street -like 'LabMove*'){$paramsList+='-RidgeDuty'}}
        if($Duty){$paramsList+=@('-RidgeDuty',"-Ridge$Duty");if($Duty -like 'Shore*'){$paramsList+='-RidgeShore'};if($Duty -like 'Land*'){$paramsList+='-RidgeReach'}}
        if($Bulletin){$paramsList+='-RidgeBulletin'}
        if($Origin){$paramsList+=@('-RidgeOrigin',"-StoryRoute=$Origin")}
        if($CycleView){$paramsList+='-RidgeCycleView'}
        if($CycleLowLight){$paramsList+='-RidgeCycleLowLight'}
        if($BladeView){$paramsList+='-RidgeBladeView'}
        if($CollarView){$paramsList+='-RidgeCollarView'}
        if($CrowdProfile){$paramsList+='-RidgeCrowdProfile'}
        if($SlotView){$paramsList+='-RidgeSlotView'}
        if($RigView){$paramsList+='-RidgeRigView'}
        if($FormView){$paramsList+='-RidgeFormView'}
        if($ShoulderView){$paramsList+='-RidgeShoulderView'}
        if($RampView){$paramsList+='-RidgeRampView'}
        if($HandMotion){$paramsList+='-RidgeHandMotion'}
        if($KneeFire){$paramsList+='-RidgeKneeFire'}
        if($LedgePoint){$paramsList+='-RidgeLedgePoint'}
        if($SingleArm){$paramsList+='-RidgeSingleArm'}
        if($SightLight){$paramsList+='-RidgeSightLight'}
        if($RunView){$paramsList+='-RidgeRunView'}
        if($StepView){$paramsList+='-RidgeStepView'}
        if($TurnView){$paramsList+='-RidgeTurnView'}
        if($AidView){$paramsList+='-RidgeAidView'}
        if($HitView){$paramsList+='-RidgeHitView'}
        if($BerthView){$paramsList+='-RidgeBerthView'}
        if($ReadyView){$paramsList+='-RidgeReadyView'}
        if($DelayedDrop){$paramsList+='-RidgeDelayedDrop'}
        if($Bookmark){$paramsList+=@('-RidgeBookmark',"-RidgeBookmark$Bookmark")}
        if($FieldFit){$paramsList+='-RidgeFieldFit'}
        if($PistolFit){$paramsList+='-RidgePistolFit'}
        if($PistolClip){$paramsList+='-RidgePistolClip'}
        if($LaneCheck){$paramsList+='-RidgeLaneCheck'}
        if($ImpactView){$paramsList+='-RidgeImpactView'}
        if($Fit){$paramsList+=@('-RidgeFit')}
        if($Appearance){
            if($Case -notin 'Fog','Recover' -or !$Suffix){throw 'Use -Appearance with Fog/Recover and a new matching suffix'}
            $paramsList+=@('-RidgeAppearance')
        }
        if($Case -eq 'Portrait'){
            if($NoFrames){throw 'Portrait requires the renderer'}
            $paramsList+=@('-RidgePortrait')
        }
        if($Mix -and $Case -in 'Cabin','CabinRead'){$paramsList+='-RidgeLineMix'}
        if($watchCase){
            if(!$Suffix){throw 'Use a unique isolated suffix for a watch test'}
            $paramsList+=@('-RidgeWatch',"-Ridge$Case",'-ExecCmds="Slate.EnableSyntheticCursorMoves 0"')
        }
        if($lineCase -or $watchCase -or $Case -in 'Display','Kit','Fallen','Repair','Weather','Acoustics','Hands','Ammo','PilotAid','Toss','Motion','Stores','StoresRead','Staging','StagingRead','GunDesk','GunDeskRead','LineContest','LineWalk','Fog','Recover','Basin','Career','CareerRead','LedgerGuard','Migrate','MigrateRead','Gates','Contest','Visitor','VisitorPlay','Signal','RouteRace','Terrain','BasinClimb'){
            if($Case -eq 'LineWalk'){
                if(!$Suffix){throw 'Use a fresh test suffix'}
                $paramsList+=@('-RidgeLineWalk')
                if($Mix){$paramsList+=@('-RidgeLineMix')}
                if($Circuit){$paramsList+=@('-RidgeCircuit')}
            }
            if($Case -eq 'LineContest'){
                if(!$Suffix){throw 'Use a fresh test suffix'}
                $paramsList+=@('-RidgeLineContest')
                if($StationView){$paramsList+='-RidgeStationView'}
            }
            if($lineCase){
                if(!$Suffix){throw 'Supply a fresh relay test suffix for isolation'}
                $paramsList+=@('-RidgeLine')
                if($Case -eq 'LineRead'){$paramsList+=@('-RidgeLineRead')}
            }
            if($Case -in 'GunDesk','GunDeskRead'){
                if(!$Suffix -or ($Case -eq 'GunDesk' -and $NoFrames)){throw 'Use an isolated GunDesk suffix and a rendered writer'}
                $paramsList+=@('-RidgeStores','-RidgeGunDesk')
                if($Case -eq 'GunDeskRead'){$paramsList+='-RidgeGunDeskRead'}
            }
            if($Case -in 'Staging','StagingRead'){
                if(!$Suffix -or $NoFrames){throw 'Use an isolated Staging suffix with rendered controls'}
                $paramsList+=@('-RidgeStores','-RidgeStaging')
                if($Case -eq 'StagingRead'){$paramsList+='-RidgeStagingRead'}
            }
            if($Case -in 'Stores','StoresRead'){
                if(!$Suffix){throw 'Use a matching writer and reader suffix for the kit test'}
                $paramsList+=@('-RidgeStores')
                if($Case -eq 'StoresRead'){$paramsList+=@('-RidgeStoresRead')}
            }
            if($Case -in 'Migrate','MigrateRead'){
                if(!$Suffix){throw 'Provide a test suffix for the isolated 0.7 Line fixture'}
                $paramsList+=@('-RidgeCareer','-RidgeMigrate')
                if($Case -eq 'MigrateRead'){$paramsList+=@('-RidgeMigrateRead')}
            }
            if($Case -in 'Career','CareerRead','LedgerGuard'){
                $paramsList+=@('-RidgeCareer')
                if($Case -eq 'LedgerGuard'){$paramsList+=@('-RidgeGuardLedger')}
                if($Case -eq 'CareerRead'){$paramsList+=@('-RidgeReviewLedger')}
            }
            if($Case -eq 'Basin'){$paramsList+=@('-RidgeBasin')}
            if($Case -eq 'BasinClimb'){$paramsList=@('/Game/Ridge/Maps/TidalBasin','-RidgeTerrain')+$paramsList}
            if($Case -eq 'Terrain'){$paramsList=@('/Game/Ridge/Maps/NorthRidge','-RidgeTerrain')+$paramsList}
            if($Dodge){$paramsList+='-RidgeDodge'}
            if($Case -eq 'Signal'){$paramsList+=@('-RidgeSignal')}
            if($Case -eq 'RouteRace'){$paramsList+=@('-RidgeObserve')}
            if($ReopenClips -and !$PreviousClips){throw 'ReopenClips requires PreviousClips.'}
    if($PreviousClips){
        if($Case -ne 'VisorRead'){throw 'PreviousClips expects VisorRead and a copy of the v10 post-extraction Visor basin fixture.'}
        $paramsList+='-RidgePreviousClips'
    }
    # Each reader reopens only its own matching writer's proof slots.
            $testSlot=if($Case -in 'Fog','Recover','VisitorPlay'){"Proof_$Suffix"}elseif($Case -in 'Career','CareerRead'){"Career_$Suffix"}elseif($Case -in 'GunDesk','GunDeskRead'){"GunDesk_$Suffix"}elseif($Case -in 'Staging','StagingRead'){"Staging_$Suffix"}elseif($Case -in 'Stores','StoresRead'){"Stores_$Suffix"}elseif($Case -in 'Migrate','MigrateRead'){"Migrate_$Suffix"}elseif($lineCase){"Line_$Suffix"}elseif($watchCase){($Case -replace 'Read$','')+"_$Suffix"}else{"${Case}_$Suffix"}
            if($testSlot.Length -gt 48){throw 'Use a shorter test suffix to keep slot names unique.'}
            $paramsList+=@("-RidgeSlot=$testSlot","-RidgeGrade=$Rank")
            if($Case -in 'Visitor','VisitorPlay'){$paramsList+=@('-RidgeVisitor')}
            if($NoFrames){$paramsList+=@('-RidgeNoFrames')}
        }
        else {$paramsList=@('/Game/Ridge/Maps/Ridge06')+$paramsList}
        if($Case -in 'Climb','Terrain','BasinClimb' -and $Geometry){if($Game){throw 'Geometry requires the editor CPU buffers'};$paramsList+=@('-RidgeGeometry')}
        if($Case -in 'Stride','Climb','Steps' -and $NoFrames){$paramsList+=@('-RidgeNoFrames')}
        if($Case -eq 'Stride' -and $Stops){$paramsList+=@('-RidgeStops')}
        if($GaitView){$paramsList+='-RidgeGaitView'}
        if($WalkView){$paramsList+='-RidgeWalkView'}
        if($FullStride){$paramsList+='-RidgeFullStride'}
        if($CrossStride){$paramsList+='-RidgeCrossStride'}
        if($BootView){$paramsList+='-RidgeBootView'}
        if($Case -ne 'Profile' -and !$CrowdProfile){$paramsList+=@('-UseFixedTimeStep',"-FPS=$FixedRate")}
        if($Duty -in 'Visit','Party','PartyFull','Loot','Brief'){
            if($Duty -in 'Loot','Brief'){$paramsList+='-RidgeParty'}
            if($testSlot -notmatch '^Cabin_[a-zA-Z0-9_]+$' -or $testSlot.Length -gt 41 -or $Port -lt 1024 -or $Port -gt 65534){throw 'Use isolated short visit profiles and a local game port.'}
            $tag=if($Duty -ne 'Visit'){if($Case -eq 'CabinRead'){'Duel'}else{'Team'}}elseif($Case -eq 'CabinRead'){'Return'}else{'Visit'}
            $ok=if($Duty -ne 'Visit'){'PARTY_OK .*separate=1'}else{'VISIT_OK .*plot=13 shared=1 private=1'}
            $visitFiles=@(foreach($kind in 'card1','card2','walked','observed','viewed'){
                $path=Join-Path $logs "Test_Fog_${testSlot}_Flats$tag$kind.ready"
                if(Test-Path -LiteralPath $path){throw 'A previous visit signal exists; use a fresh suffix'}
                $path
            })
            $sides=@('West','East')
            if($Duty -eq 'PartyFull'){
                if(!$NoFrames -or $Port -gt 65532){throw 'Four isolated seats require -NoFrames and four local ports'}
                $sides+=@('Port','AftX')
                $paramsList+='-RidgeParty'
            }
            $jobs=foreach($side in $sides){
                $options=@($paramsList | Where-Object {$_ -notlike '-RidgeSlot=*' -and $_ -ne '-UseFixedTimeStep' -and $_ -notlike '-FPS=*'})
                $localPort=$Port+[array]::IndexOf($sides,$side)
                Start-RidgeProcess ($tag+$side) ($options+@("-RidgeSlot=${testSlot}_$side","-Reach$side",'-MULTIHOME=127.0.0.1',"-port=$localPort",'-ExecCmds="t.MaxFPS 40"')) (!$NoFrames)
            }
            foreach($job in $jobs){
                Wait-RidgeProcess $job
                if(!(Select-String -LiteralPath $job.File -Pattern $ok -Quiet)){throw "Missing paired visit proof $($job.Name)"}
                if($Duty -eq 'Brief' -and !(Select-String -LiteralPath $job.File -Pattern 'LAN_NOTES .*separate=1' -Quiet)){throw "Missing private notes proof $($job.Name)"}
                if($Duty -eq 'Loot' -and !(Select-String -LiteralPath $job.File -Pattern 'LAN_SHARE .*single=1 saved=1' -Quiet)){throw "Missing loot receipt $($job.Name)"}
            }
            return
        }
        if($Duty -eq 'LandPair'){
            if($testSlot.Length -gt 43 -or !$NoFrames){throw 'LandPair uses two isolated no-frame profiles with short suffixes.'}
            $tag=if($Case -eq 'CabinRead'){'PlotRead'}else{'Plot'}
            if($Case -eq 'Cabin'){
                if($testSlot -notmatch '^Cabin_[a-zA-Z0-9_]+$'){throw 'Invalid race group'}
                $paths=foreach($signal in 'race-east','race-west','raceEnd-east','raceEnd-west'){
                    $path=Join-Path $logs "Test_Fog_${testSlot}_Flats$signal.ready"
                    if(Test-Path -LiteralPath $path){throw 'Use a fresh race suffix'}
                    $path
                }
                $plotSignals=@($paths)
            }
            $jobs=foreach($side in 'West','East'){
                $options=@($paramsList | Where-Object { $_ -notlike '-RidgeSlot=*' })
                Start-RidgeProcess ($tag+$side) ($options+@("-RidgeSlot=${testSlot}_$side","-Reach$side")) $false
            }
            foreach($job in $jobs){Wait-RidgeProcess $job}
            $owners=foreach($job in $jobs){
                $end=Select-String -LiteralPath $job.File -Pattern 'LAND_OK owner=(4|13) pair=1' -ErrorAction Stop
                if(@($end).Count -ne 1){throw "Missing result for $($job.Name)"}
                $end.Matches[0].Groups[1].Value
            }
            if(($owners|Sort-Object -Unique).Count -ne 2){throw 'The two profiles must finish on different plots.'}
            return
        }
        # Cabin samples both skinned gloves. CabinRead clicks rendered slots even when captures are disabled.
        $drawCabin=$Case -in 'Cabin','CabinRead' -and !$Street -and !$Duty -and !$Bulletin -and !$Origin -and !$Bookmark -and !$Mix
        $caseName=if($Duty -like 'Move*'){$Duty}else{$Case}
        $single=Start-RidgeProcess $caseName $paramsList (($drawCabin -or !$NoFrames) -and ($watchCase -or $Case -in 'ClinicUI','Apron','Steps','Display','Kit','Fallen','Repair','Weather','Acoustics','Hands','Ammo','PilotAid','Toss','Motion','Stores','Staging','StagingRead','GunDesk','Reel','Portrait','Profile','Route','Rival','Climb','Terrain','BasinClimb','Stride','Fog','Basin','Career','Gates','Contest','Signal','Visitor','VisitorPlay','Line','LineRead','LineWalk','LineContest'))
        Wait-RidgeProcess $single
    }
} finally {
    $cleanCache=$true
    foreach($j in $script:running) {
        if(!$j.Process.HasExited){$j.Process.Kill();$null=$j.Process.WaitForExit(12000)}
        if(!$j.Process.HasExited){$cleanCache=$false}
        $j.Process.Dispose()
    }
    if($coldOwner -and $cleanCache -and (Test-Path -LiteralPath $cachePath -PathType Container)){
        $item=Get-Item -LiteralPath $cachePath -Force
        $expected=Join-Path $root "Saved\RidgeTests\Cold_$Suffix"
        if($item.FullName -ne $expected -or $item.CreationTimeUtc -ne $coldOwner -or
           (($item.Attributes -bor $item.Parent.Attributes -bor $item.Parent.Parent.Attributes) -band [IO.FileAttributes]::ReparsePoint) -or
           (Get-ChildItem -LiteralPath $expected -Recurse -Force -Attributes ReparsePoint | Select-Object -First 1)){
            throw "Cannot verify isolated cold cache ownership: $cachePath"
        }
        Remove-Item -LiteralPath $item.FullName -Recurse -Force -ErrorAction Stop
    }
    foreach($signal in $visitFiles){
        if(Test-Path -LiteralPath $signal -PathType Leaf){
            $file=Get-Item -LiteralPath $signal
            if(!($file.Attributes -band [IO.FileAttributes]::ReparsePoint) -and $file.DirectoryName -eq (Get-Item -LiteralPath $logs).FullName -and $file.Length -le 100 -and [IO.File]::ReadAllText($signal) -cmatch '^(ok|(?:FOG1|RAID1\|[01]\|[01])\|127\.0\.0\.1:[0-9]+\|[0-9A-Fa-f]{32})$'){
                Remove-Item -LiteralPath $signal -ErrorAction Stop
            }
        }
    }
    foreach($signal in $plotSignals){
        if(Test-Path -LiteralPath $signal -PathType Leaf){
            $file=Get-Item -LiteralPath $signal
            if(!($file.Attributes -band [IO.FileAttributes]::ReparsePoint) -and $file.DirectoryName -eq (Get-Item -LiteralPath $logs).FullName -and $file.Length -eq 7 -and [IO.File]::ReadAllText($signal) -ceq 'waiting'){
                Remove-Item -LiteralPath $signal -ErrorAction Stop
            }
        }
    }
}
