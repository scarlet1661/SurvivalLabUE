# Compare packaged Win64 Development builds. Render through D3D11 with no screenshots.
# Keep both the save slot and all engine output in a fresh, local proof directory.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Game,
    [Parameter(Mandatory)][ValidateSet('Relay','Walk','Mix')][string]$Mode,
    [Parameter(Mandatory)][ValidatePattern('^[A-Za-z0-9_-]{1,26}$')][string]$Sample,
    [ValidateRange(1200,9000)][int]$Frames=2510
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
. "$PSScriptRoot\Engine59.ps1"
$binary=Get-Item -LiteralPath $Game
if ($binary.Name -ne 'SurvivalLab.exe' -or $binary.Directory.Name -ne 'Win64' -or
    $binary.Directory.Parent.Name -ne 'Binaries') {throw 'Use the inner Win64 game executable.'}
Test-FogBinary -Path $binary.FullName
$dest=Join-Path $root "Saved\RidgeTests\RouteFrames\$Sample"
if (Test-Path -LiteralPath $dest){throw "Need a fresh sample name. Existing evidence: $dest"}
$null=New-Item -ItemType Directory -Path $dest
$log=Join-Path $dest 'check.log'
$flags=@('-game','-unattended','-NoSplash','-NoLiveCoding','-NoLogWindow','-NoScreenMessages',
         '-nosourcecontrol','-nop4','-NoSteam','-NoPause','-NoVSync','-NoLoadingScreen','-NoMovies',
         '-Multiprocess','-RenderOffscreen','-windowed','-d3d11','-ResX=1440','-ResY=810','-ForceRes',
         ('-UserDir="'+$dest+'"'),('-abslog="'+$log+'"'))
if($Mode -eq 'Relay'){
    $flags=@('/Game/Ridge/Maps/Ridge06')+$flags+@('-RidgeProfile','-NoSound')
}else{
    $flags+=@('-RidgeFog','-RidgeLineWalk',"-RidgeSlot=LineWalk_$Sample",'-RidgeGrade=0',
              '-RidgeNoFrames','-UseFixedTimeStep','-FPS=60')
    if($Mode -eq 'Walk'){
        # Only numerical timings. Wall time at the end of each complete frame,
        # not the fixed 1/60 used by the gameplay simulation.
        $flags+=@('-NoSound',"-csvCaptureFrames=$Frames",'-csvCompression=0','-csvNoProcessingThread')
    }else{
        $flags+=@('-RidgeLineMix','-DeterministicAudio','-AudioMixer','-AllowAudioInCommandlet',
                  '-NoAudioThread','-ini:Engine:[Audio]:UnfocusedVolumeMultiplier=1.0')
    }
}
$process=Start-Process -FilePath $binary.FullName -ArgumentList $flags -WorkingDirectory $root -WindowStyle Hidden -PassThru
if(!$process.WaitForExit(140000)){
    if(!$process.HasExited){$process.Kill();$process.WaitForExit()}
    throw "Test session timed out. See $log"
}
$report=Get-Content -LiteralPath $log
Write-Output "Exit $($process.ExitCode) for $Sample"
$report|Where-Object {$_ -match 'RIDGE_CHECK FAIL|RIDGE_END|RIDGE_PERF|FOG_MIX |FOG_WALK stop|Fatal error|Assertion failed'}
if($process.ExitCode -or !($report -match 'FOGLINE_ENGINE 5\.9\.') -or
   !($report -match 'RIDGE_END checks=[1-9]\d* failed=0') -or ($report -match 'RIDGE_FRAME |RIDGE_CHECK FAIL|Fatal error')){
    throw "Incomplete or non-isolated sample. Inspect $log"
}
if($Mode -eq 'Relay'){
    if(!($report -match 'RIDGE_PERF') -or @($report -match 'RIDGE_ROUTE \d+ tour-').Count -ne 10){
        throw "Incomplete round trip. See $log"
    }
}else{
    if(!($report -match 'FOG_WALK finish') -or !($report -match 'FOG_READY.*seed=44131') -or
       !(Get-ChildItem -LiteralPath $dest -File -Recurse -Filter "Test_Fog_LineWalk_${Sample}_*.sav")){
        throw "No verified isolated expedition. See $log"
    }
    if($Mode -eq 'Walk' -and @(Get-ChildItem -LiteralPath $dest -File -Recurse -Filter *.csv).Count -ne 1){throw 'Missing frame timings'}
    if($Mode -eq 'Mix' -and !($report -match 'FOG_MIX extraction ')){throw 'No extraction mix'}
}
$Mode | Set-Content -LiteralPath (Join-Path $dest 'verified.txt') -Encoding ascii
"ROUTE_SAMPLE_OK $Mode $Sample"
