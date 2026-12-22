[CmdletBinding()]
param(
    [Parameter(Mandatory)][ValidatePattern('^[a-zA-Z0-9_-]{1,28}$')][string]$Suffix,
    [switch]$PIE,
    [string]$Engine=''
)
$ErrorActionPreference='Stop'
. "$PSScriptRoot\Engine59.ps1"
$Engine=Resolve-FogEngine -EnginePath $Engine
$root=Split-Path -Parent $PSScriptRoot
$caseName=if($PIE){'EscapePIE'}else{'EscapeGame'}
$stamp=$caseName+$Suffix
New-Item -ItemType Directory -Force -Path (Join-Path $root 'Saved\RidgeTests')|Out-Null
$base=Get-Item -LiteralPath (Join-Path $root 'Saved\RidgeTests')
if($base.LinkType -or $base.Parent.LinkType){throw 'Expected a local test folder'}
$dir=Join-Path $base.FullName ($stamp+'-'+[guid]::NewGuid().ToString('N'))
$log=Join-Path $base.FullName ($stamp+'.log')
if((Test-Path -LiteralPath $dir) -or (Test-Path -LiteralPath $log)){throw 'Use a fresh escape check suffix'}
& "$PSScriptRoot\CheckType.ps1"
& "$PSScriptRoot\BuildEditor.ps1" -Engine $Engine
$exe=Join-Path $Engine 'Binaries\Win64\UnrealEditor-Cmd.exe'
$argv=@(('"'+$root+'\SurvivalLab.uproject"'),'/Game/Ridge/Maps/Fogline','-unattended','-NoSplash','-NoSound','-NoLiveCoding',
    '-NoLogWindow','-NoScreenMessages','-nosourcecontrol','-nop4','-NoSteam','-NoPause','-NoVSync','-NoLoadingScreen','-NoMovies',
    '-Multiprocess','-NoSaveConfig','-NoAutoRestore','-RenderOffscreen','-windowed','-ResX=1280','-ResY=720','-ForceRes','-d3d11',
    '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
    '-RidgeFog','-RidgeWatch','-RidgeCabin','-RidgeEscapeView',"-RidgeSlot=Cabin_$stamp",'-RidgeNoFrames',
    '-DDC=(ProjectPak,InstalledProjectPak,EnginePak=InstalledEnginePak,Local)',('-LocalDataCachePath="'+$root+'\Saved\RidgeTests\AssetCache"'),
    ('-UserDir="'+$dir+'"'),('-abslog="'+$log+'"'))
if($PIE){
    $argv+='-ExecCmds="py __import__(''runpy'').run_path(__import__(''unreal'').Paths.project_dir()+''Tools/check_escape_pie.py'')"'
}else{$argv+='-game'}
$proc=$null
try {
    $proc=Start-Process -FilePath $exe -WorkingDirectory $root -ArgumentList $argv -WindowStyle Hidden -PassThru
    Write-Output "Escape check $stamp PID $($proc.Id)"
    if(!$proc.WaitForExit(180000)){
        # Only the editor created by this script. No other window or editor.
        if(!$proc.HasExited){$proc.Kill();$proc.WaitForExit(20000)|Out-Null}
        throw "Timeout in $log"
    }
    $data=Get-Content -LiteralPath $log -Encoding UTF8
    $data | Select-String 'RIDGE_(ESC|CHECK|END)|LogPython: Error:|Fatal error|Assertion failed'|ForEach-Object {$_.Line}
    $expect=[int]$PIE.IsPresent
    if($proc.ExitCode -or !($data -match "RIDGE_ESC PIE=$expect ") -or !($data -match 'RIDGE_END checks=8 failed=0 ') -or
        !($data -match 'RIDGE_CHECK PASS  last Escape closes the locker') -or ($data -match 'RIDGE_CHECK FAIL|LogPython: Error:|Fatal error|Assertion failed')){
        throw "Incomplete Esc route: $log"
    }
} finally {
    # Keep the small log, never retain the editor's temporary profile.
    if((!$proc -or $proc.HasExited) -and (Test-Path -LiteralPath $dir -PathType Container)){
        $scratch=Get-Item -LiteralPath $dir
        if($scratch.FullName -ne $dir -or $scratch.Parent.FullName -ne $base.FullName -or $scratch.LinkType -or
           (Get-ChildItem -Force -LiteralPath $dir -Recurse | Where-Object {$_.Attributes -band [IO.FileAttributes]::ReparsePoint})){
            throw "Unexpected test directory: $dir"
        }
        Remove-Item -LiteralPath $scratch.FullName -Recurse -Force
    }
}
