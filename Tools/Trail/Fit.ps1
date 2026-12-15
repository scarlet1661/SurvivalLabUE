# Local fitting room. Reuse the movement pass until the rig or motion changes.
[CmdletBinding()]
param(
    [ValidateSet('head','jacket','harness','legs','pack')][string[]]$Only,
    [switch]$Finish,
    [switch]$Capture,
    [string]$Blender="${env:ProgramFiles}\Blender Foundation\Blender 5.2\blender.exe"
)
$ErrorActionPreference='Stop'
$tools=Split-Path -Parent $PSScriptRoot
$root=Split-Path -Parent $tools
$poses=Join-Path $root 'Saved\RidgeTests\TrailFit.csv'
$out=Join-Path $root 'Saved\Fitting'
if(!(Test-Path -LiteralPath $Blender -PathType Leaf)){throw "Set -Blender to the Blender 5.2 executable."}
if($Capture){& "$tools/Check.ps1" -Case Movement -NoFrames -Fit -Suffix Fitting}
if(!(Test-Path -LiteralPath $poses -PathType Leaf)){
    throw 'Build SurvivalLabEditor and run Fit.ps1 -Capture once to sample the skeleton.'
}
$start=Get-Date
$flags=@('-b','--factory-startup','--disable-autoexec','-noaudio','-t','6','--python-exit-code','7')
$draft=@('--draft')
if($Only){$draft+='--only='+($Only -join ',')}
if($Finish){$draft+='--finish'}
& $Blender @flags -P "$PSScriptRoot/build.py" -- $out @draft
if($LASTEXITCODE){throw 'Draft failed'}
& $Blender @flags "$out/Trail06.blend" -P "$PSScriptRoot/web_export.py" -- "$PSScriptRoot/vendor" $poses "$out/Review.html"
if($LASTEXITCODE){throw 'Viewer export failed'}
"TRAIL_PREVIEW {0:N1}s {1}" -f ((Get-Date)-$start).TotalSeconds,(Join-Path $out 'Review.html')
