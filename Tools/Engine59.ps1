# Resolve only the 5.9 engine family. Never substitute an older installed editor.
function Resolve-FogEngine {
    [CmdletBinding()]
    param([string]$EnginePath,[switch]$SourceOnly)
    $descriptor=Get-Content -LiteralPath (Join-Path $PSScriptRoot '..\SurvivalLab.uproject') -Raw|ConvertFrom-Json
    if($descriptor.EngineAssociation -ne '5.9'){throw 'SurvivalLab.uproject must target UE 5.9.'}
    if($EnginePath){ $roots=@($EnginePath) }
    elseif($env:UE59_ROOT){ $roots=@($env:UE59_ROOT) }
    else {
        $roots=@()
        $builds='HKCU:\Software\Epic Games\Unreal Engine\Builds'
        if(Test-Path -LiteralPath $builds){
            $registered=(Get-Item -LiteralPath $builds).GetValue('5.9')
            if($registered){$roots+=$registered}
        }
        $roots+=@("$env:USERPROFILE\UE59","$env:ProgramFiles\Epic Games\UE_5.9")
    }
    foreach($candidate in $roots){
        $path=[IO.Path]::GetFullPath($candidate)
        if(Test-Path -LiteralPath "$path\Engine\Build\Build.version"){$path=Join-Path $path 'Engine'}
        $versionPath=Join-Path $path 'Build\Build.version'
        if(!(Test-Path -LiteralPath $versionPath)){continue}
        $v=Get-Content -LiteralPath $versionPath -Raw|ConvertFrom-Json
        if($v.MajorVersion -ne 5 -or $v.MinorVersion -ne 9){throw "Expected UE 5.9, found $($v.MajorVersion).$($v.MinorVersion) in $path"}
        if(!(Test-Path -LiteralPath "$path\Build\BatchFiles\Build.bat")){throw "Incomplete UE 5.9 install in $path"}
        if(!$SourceOnly -and !(Test-Path -LiteralPath "$path\Binaries\Win64\UnrealEditor.exe")){
            throw "Finish building the UE 5.9 Win64 editor in $path before opening the project."
        }
        return $path
    }
    throw 'UE 5.9 is required. Set UE59_ROOT or supply your UE 5.9 folder as -Engine.'
}

function Test-FogTarget {
    [CmdletBinding()]
    param([Parameter(Mandatory)][string]$Receipt)
    if(!(Test-Path -LiteralPath $Receipt)){throw "Build required. Receipt missing at $Receipt"}
    $target=Get-Content -LiteralPath $Receipt -Raw|ConvertFrom-Json
    $version=$target.Version
    if($version.MajorVersion -ne 5 -or $version.MinorVersion -ne 9 -or $target.Platform -ne 'Win64' -or $target.Configuration -ne 'Development'){
        throw "Rebuild $($target.TargetName) using UE 5.9 Win64 Development. Receipt reports $($version.MajorVersion).$($version.MinorVersion).$($version.PatchVersion) $($target.Platform) $($target.Configuration)."
    }
    Write-Output "Verified $($target.TargetName) UE $($version.MajorVersion).$($version.MinorVersion).$($version.PatchVersion) Win64 $($target.Configuration)"
}
