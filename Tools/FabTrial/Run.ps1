[CmdletBinding()]
param([switch]$Base,[switch]$High,[Parameter(Mandatory=$true)][ValidatePattern('^[a-zA-Z0-9]{1,20}$')][string]$Label)
# Local-only comparison. Always launch the actual packaged executable on isolated settings and saves.
$ErrorActionPreference='Stop'
$root=Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$variant=if($Base){'Base'}else{'Sample'}
$bin=Join-Path $root "Saved\FabTrial\$variant\Windows\SurvivalLab\Binaries\Win64\SurvivalLab.exe"
$log=Join-Path $root "Saved\Logs\Fab$Label.log"
$userDir=Join-Path $root "Saved\FabTrial\Profiles\$Label"
if((Test-Path -LiteralPath $userDir) -or (Test-Path -LiteralPath $log)){throw 'Use a fresh trial label.'}
$tier=if($High){3}else{0}
$opts=@('-RidgeFog','-RidgeDisplay','-RidgeFabTrial',"-RidgeSlot=Fab_$Label","-RidgeProofGroup=Fab$Label",
    '-unattended','-NoSplash','-NoSound','-NoLogWindow','-NoScreenMessages','-NoP4','-NoSteam','-NoPause',
    '-NoVSync','-NoMovies','-NoSaveConfig','-Multiprocess','-UseFixedTimeStep','-FPS=30',
    '-RenderOffscreen','-windowed','-ResX=1280','-ResY=720','-ForceRes','-d3d11',"-RidgeVisualTier=$tier",
    ('-UserDir="'+$userDir+'"'),('-abslog="'+$log+'"'))
if($Base){$opts+='-RidgeFabBase'}
$low=@('ViewDistance','AntiAliasing','Shadow','GlobalIllumination','Reflection','PostProcess','Texture','Effects','Foliage','Shading' | ForEach-Object {"sg.$($_)Quality $tier"})
$opts+=('-ExecCmds="'+($low -join ',')+'"')
$proc=Start-Process -FilePath $bin -ArgumentList $opts -WorkingDirectory (Split-Path -Parent $bin) -WindowStyle Hidden -PassThru
if(!$proc.WaitForExit(150000)){throw "Check local trial $($proc.Id) before restarting"}
$lines=Get-Content -LiteralPath $log
$lines|Select-String 'RIDGE_END|Relay_TEXTURE_BYTES|Relay_NO_SAMPLE|RIDGE_FRAME|RIDGE_FAIL|ART_TIER|RHI Selected'
$marker=if($Base){'Relay_NO_SAMPLE'}else{'Relay_TEXTURE_BYTES'}
if($proc.ExitCode -ne 0 -or !($lines -match 'RIDGE_END checks=\d+ failed=0 ') -or !($lines -match $marker) -or
    !($lines -match 'LogD3D11RHI:') -or ($lines -match 'Failed to compile Material|Fatal error|LogStreaming: Error:|LogMaterial: Error:')){
    throw "Fab trial failed, inspect $log"
}
