#requires -Version 7.0
# Give an exact, tested SHA. Without -Push this command can only install the current remote main.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][ValidatePattern('^[a-f0-9]{40}$')][string]$Commit,
    [string]$Checkout=(Split-Path -Parent $PSScriptRoot),
    [ValidatePattern('^(0|[1-9][0-9]{0,8})(\.(0|[1-9][0-9]{0,8})){2}$')][string]$ReleaseVersion,
    [switch]$Push
)
$ErrorActionPreference='Stop'
$root=(Resolve-Path -LiteralPath $Checkout).ProviderPath
$repo='https://github.com/scarlet1661/SurvivalLabUE.git'
$short=$Commit.Substring(0,12)
$id=$short+'-'+[guid]::NewGuid().ToString('N').Substring(0,8)
$desk=[Environment]::GetFolderPath('DesktopDirectory')
$launchDir=Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'Codex\SurvivalLabDesktop'
$profileDir=Join-Path $launchDir 'Profile'
$releases=Join-Path $launchDir 'Releases'
$drop=Join-Path $releases $short
$windows=Join-Path $drop 'Windows'
$launcher=Join-Path $windows 'SurvivalLab.exe'
$icon=Join-Path $drop 'Fogline.ico'
$shell=New-Object -ComObject WScript.Shell

function Invoke-FogGit {
    $lines=git -C $root @args
    if($LASTEXITCODE){throw "git $args failed ($LASTEXITCODE)"}
    $lines
}
function Confirm-FogSource {
    if((Invoke-FogGit rev-parse --show-toplevel) -ine $root.Replace('\','/') -or
       (Invoke-FogGit rev-parse HEAD) -cne $Commit -or (Invoke-FogGit status --porcelain --untracked-files=all)){
        throw 'Choose a clean checkout at the exact tested commit.'
    }
    foreach($urlArgs in @(@('--all','origin'),@('--push','--all','origin'))){
        $urls=@(Invoke-FogGit remote get-url @urlArgs)
        if($urls.Count -ne 1 -or $urls[0] -cne $repo){throw 'Incorrect SurvivalLabUE origin.'}
    }
}
function Get-FogMain {
    $ref=Invoke-FogGit ls-remote --exit-code origin refs/heads/main
    if($ref -cnotmatch '^([a-f0-9]{40})\trefs/heads/main$'){throw 'Cannot identify main.'}
    $Matches[1]
}

function New-FogDesktopArgs([string]$UserDirectory) {
    return '-UserDir="'+$UserDirectory+'" -d3d11'
}
function Get-FogLinkDescription([string]$Folder) {
    # Read the version from this particular build, including when switching
    # away from a previous release. Pre-numbering receipts used a short SHA.
    $key=Split-Path -Leaf $Folder
    $record=Get-Content -LiteralPath (Join-Path $Folder 'release.json') -Raw | ConvertFrom-Json
    if($record.commit -cnotmatch '^[a-f0-9]{40}$' -or $record.commit.Substring(0,12) -cne $key){
        throw 'Invalid desktop release identity.'
    }
    if($null -ne $record.version){
        if($record.version -isnot [string] -or $record.version -cnotmatch '^(0|[1-9][0-9]{0,8})(\.(0|[1-9][0-9]{0,8})){2}$'){
            throw 'Invalid desktop release number.'
        }
        $key=$record.version
    }
    return "雾线撤离 | UE 5.9 | $key"
}
function New-FogShortcut([string]$Path,[string]$LaunchArgs) {
    if(Test-Path -LiteralPath $Path){throw "Shortcut already exists: $Path"}
    $candidate=$shell.CreateShortcut($Path)
    $candidate.TargetPath=$launcher
    $candidate.Arguments=$LaunchArgs
    $candidate.WorkingDirectory=$windows
    $candidate.IconLocation="$icon,0"
    $candidate.Description=$linkDescription
    $candidate.Save()
    Test-FogShortcut $Path $LaunchArgs
}
function Test-FogShortcut([string]$Path,[string]$LaunchArgs) {
    if(!(Test-Path -LiteralPath $Path -PathType Leaf)){throw "Missing shortcut: $Path"}
    $check=$shell.CreateShortcut($Path)
    if($check.TargetPath -ine $launcher -or $check.Arguments -cne $LaunchArgs -or
       $check.WorkingDirectory -ine $windows -or $check.Description -cne $linkDescription -or ($check.IconLocation -replace ',\s*0$','') -ine $icon){
        throw "Shortcut does not match the tested release: $Path"
    }
}

function Set-FogDesktopLink {
    $link=Join-Path $desk '雾线撤离.lnk'
    $launchArgs=New-FogDesktopArgs $profileDir
    $old=Test-Path -LiteralPath $link
    if($old){
        if((Get-Item -LiteralPath $link -Force).LinkType){throw 'Desktop entry is a reparse point'}
        $oldHash=(Get-FileHash -LiteralPath $link).Hash
        $previous=$shell.CreateShortcut($link)
        if($previous.TargetPath -ieq $launcher){
            Test-FogShortcut $link $launchArgs
            Write-Output "DESKTOP_CURRENT $link"
            return
        }
        $ownedRoot=[regex]::Escape((Join-Path $launchDir 'Releases'))
        $oldWindows=Split-Path -Parent $previous.TargetPath
        $oldRelease=Split-Path -Parent $oldWindows
        if($previous.TargetPath -notmatch "^$ownedRoot\\[a-f0-9]{12}\\Windows\\SurvivalLab\.exe$" -or $previous.Arguments -cne $launchArgs -or
           $previous.WorkingDirectory -ine $oldWindows -or $previous.Description -cne (Get-FogLinkDescription $oldRelease) -or
           ($previous.IconLocation -replace ',\s*0$','') -ine (Join-Path $oldRelease 'Fogline.ico')){
            throw 'Unrecognized shortcut or custom arguments. Existing desktop link preserved.'
        }
    }
    $temp=Join-Path $drop ("launch-$id.lnk")
    $backup=Join-Path $drop ("previous-$id.lnk")
    if((Test-Path -LiteralPath $temp) -or (Test-Path -LiteralPath $backup)){throw 'Existing shortcut staging path'}
    try{
        New-FogShortcut $temp $launchArgs
        if($old){
            if((Get-FileHash -LiteralPath $link).Hash -cne $oldHash){throw 'Shortcut changed during release.'}
            [IO.File]::Replace($temp,$link,$backup)
        }else{
            [IO.File]::Move($temp,$link)
        }
        try {Test-FogShortcut $link $launchArgs}
        catch {
            if($old -and (Test-Path -LiteralPath $backup)){[IO.File]::Replace($backup,$link,$temp)}
            throw
        }
        Write-Output "DESKTOP_READY $link"
    }finally{
        if(Test-Path -LiteralPath $temp){Remove-Item -LiteralPath $temp}
    }
}

# Exercise the real Windows bootstrap, shortcut and save/reopen flow in a unique test profile.
function Test-FogClient([string]$Trial,[string]$Case,[string]$Flags,[string]$Expected) {
    $testLog=Join-Path $Trial "$Case.log"
    $testLink=Join-Path $Trial "$Case.lnk"
    # CabinRead reopens Cabin. Blade requires a fresh, empty inventory.
    $slot=if($Case -eq 'Blade'){"Blade_$id"}else{"Cabin_$id"}
    $testArgs=(New-FogDesktopArgs $Trial)+" -game -RidgeFog $Flags -RidgeSlot=$slot -RidgeGrade=0 -RidgeProofGroup=Link"
    $testArgs+=' -UseFixedTimeStep -FPS=60 -unattended -NoSplash -NoSound -NoLiveCoding -NoLogWindow -NoScreenMessages -NoSteam -NoPause -NoVSync -NoMovies -Multiprocess -RenderOffscreen -windowed -ResX=1280 -ResY=720 -ForceRes -ExecCmds="Slate.EnableSyntheticCursorMoves 0" -abslog="'+$testLog+'"'
    New-FogShortcut $testLink $testArgs
    $bootstrap=Start-Process -FilePath $testLink -WindowStyle Hidden -WorkingDirectory $windows -PassThru
    $until=[datetime]::UtcNow.AddMinutes(3)
    do {
        Start-Sleep -Milliseconds 600
        if((Test-Path -LiteralPath $testLog) -and (Select-String -LiteralPath $testLog -Quiet -Pattern 'Log file closed|Fatal error')){break}
    }while([datetime]::UtcNow -lt $until)
    # Wait even when a check failed so the owned trial can be cleaned up safely.
    if($bootstrap -and !$bootstrap.WaitForExit(15000)){throw "Test bootstrap still running. See $testLog"}
    if(!(Test-Path -LiteralPath $testLog)){throw "No client log for packaged $Case. Check $testLink"}
    $log=Get-Content -LiteralPath $testLog -Raw
    if($log -match 'Fatal error|Ensure condition failed|RIDGE_CHECK FAIL|LogTemp: Error:' -or
       $log -notmatch 'FOGLINE_ENGINE 5\.9\.\d+ ' -or $log -notmatch 'Log file closed' -or
       $log -notmatch $Expected -or $log -notmatch 'RIDGE_END checks=([1-9]\d*) failed=0 '){
        throw "Packaged $Case failed. See $testLog"
    }
    $checks=[int]$Matches[1]
    Write-Host "DESKTOP_TEST $Case checks=$checks"
    $checks
}
function Get-FogPayload([string]$Folder) {
    $files=@('Windows\SurvivalLab.exe','Windows\SurvivalLab\Binaries\Win64\SurvivalLab.exe','Fogline.ico')
    $paks='Windows\SurvivalLab\Content\Paks'
    $files+=@('global.ucas','global.utoc','SurvivalLab-Windows.pak','SurvivalLab-Windows.ucas','SurvivalLab-Windows.utoc') |
        ForEach-Object {Join-Path $paks $_}
    $hashes=[ordered]@{}
    foreach($file in $files){
        $item=Get-Item -LiteralPath (Join-Path $Folder $file)
        if($item.LinkType -or !$item.Length){throw "Invalid packaged file: $file"}
        $hashes[$file]=(Get-FileHash -LiteralPath $item.FullName).Hash
    }
    $hashes
}
function Confirm-FogReceipt {
    $receipt=Get-Content -LiteralPath "$drop\release.json" -Raw | ConvertFrom-Json -AsHashtable
    if(($ReleaseVersion -and $receipt.version -cne $ReleaseVersion) -or
       $receipt.commit -cne $Commit -or $receipt.engine -notmatch '^5\.9\.\d+$' -or
       $receipt.launcher -ine $launcher -or $receipt.arguments -cne (New-FogDesktopArgs $profileDir) -or
       $receipt.tests.Count -lt 3 -or ($receipt.tests.Values | Where-Object {$_ -le 0} | Measure-Object).Count){
        throw 'Desktop receipt does not match the selected release.'
    }
    $actual=Get-FogPayload $drop
    foreach($path in $actual.Keys){
        if($actual[$path] -cne $receipt.payload[$path]){throw "Desktop release changed: $path"}
    }
}

function New-FogPackage([string]$Stage) {
    # Keep the old version and link live until a complete candidate can be promoted.
    $windows=Join-Path $stage 'Windows'
    $launcher=Join-Path $windows 'SurvivalLab.exe'
    $icon=Join-Path $stage 'Fogline.ico'
    # The isolated launch tests run before this build has a receipt.
    $linkDescription='雾线撤离 | UE 5.9 | '+$(if($ReleaseVersion){$ReleaseVersion}else{$short})
    $trial=Join-Path $stage 'Trial'
    $report=Join-Path $stage 'package.log'
    [IO.Directory]::CreateDirectory($trial)|Out-Null
    [IO.File]::Copy((Join-Path $root 'Build\Windows\Application.ico'),$icon,$false)
    Push-Location -LiteralPath $root
    try{
        & .\Tools\Package.ps1 -Destination $stage *>&1 | Tee-Object -FilePath $report |
            Where-Object {[string]$_ -match 'Error:|error C[0-9]|error LNK|Result: |BUILD SUCCESSFUL|RIDGE_'}
        if($LASTEXITCODE){throw "Packaging failed. See $report"}
    }finally{Pop-Location}
    $log=Get-Content -LiteralPath $report
    if(!($log -match "^Revision $Commit ") -or !($log -match '^BUILD SUCCESSFUL') -or !($log -match '^RIDGE_PACKAGE_OK ')){
        throw "Missing build evidence. See $report"
    }
    $results=[ordered]@{}
    $results.Cabin=Test-FogClient $trial Cabin '-RidgeWatch -RidgeCabin' 'RIDGE_FRAME .*cabin-entry\.png'
    $results.CabinRead=Test-FogClient $trial CabinRead '-RidgeWatch -RidgeCabinRead' 'same actor in live raid receives one ration and one ammo packet with chosen rifle'
    $results.Blade=Test-FogClient $trial Blade '-RidgeKit -RidgeAmmo -RidgeBladeView' 'knife field controls verified'
    foreach($image in 'cabin-entry.png','blade-right.png'){
        if(!(Test-Path -LiteralPath "$trial\Saved\RidgeProof\Link\$image" -PathType Leaf)){throw "Missing isolated frame: $image"}
    }
    $engine=[regex]::Match((Get-Content -LiteralPath "$trial\Blade.log" -Raw),'FOGLINE_ENGINE (5\.9\.\d+) ').Groups[1].Value
    $receipt=[ordered]@{
        commit=$Commit;engine=$engine;builtUtc=[datetime]::UtcNow.ToString('o');tests=$results
        launcher=(Join-Path $drop 'Windows\SurvivalLab.exe');arguments=(New-FogDesktopArgs $profileDir)
        payload=(Get-FogPayload $stage)
    }
    if($receipt.payload['Windows\SurvivalLab\Binaries\Win64\SurvivalLab.exe'] -cne (Get-FileHash -LiteralPath "$root\Binaries\Win64\SurvivalLab.exe").Hash){
        throw 'Staged binary differs from the verified build.'
    }
    if($ReleaseVersion){$receipt.version=$ReleaseVersion}
    $receipt|ConvertTo-Json -Depth 4|Set-Content -LiteralPath "$stage\release.json" -Encoding utf8
    Confirm-FogSource
    Confirm-FogStage $stage
    $testFolder=Get-Item -LiteralPath $trial -Force
    if($testFolder.FullName -ine $trial -or $testFolder.LinkType){throw 'Unexpected trial directory.'}
    Remove-Item -LiteralPath $trial -Recurse -Force
    [IO.Directory]::Move($stage,$drop)
}
function Confirm-FogStage([string]$Stage) {
    $folder=Get-Item -LiteralPath $Stage -Force
    if(!$folder.PSIsContainer -or $folder.LinkType -or $folder.FullName -ine $Stage -or
       $folder.Parent.FullName -ine $releases -or $folder.Name -cne ".build-$id" -or
       (Get-Item -LiteralPath $releases -Force).LinkType){throw 'Unexpected staging location.'}
}

Confirm-FogSource
$remote=Get-FogMain
if($remote -cne $Commit){
    if(!$Push){throw "Remote main is $remote. Desktop unchanged."}
    Invoke-FogGit merge-base --is-ancestor $remote $Commit
    Invoke-FogGit push --atomic --no-follow-tags origin ($Commit+':refs/heads/main')
    if((Get-FogMain) -cne $Commit){throw 'Remote did not confirm the tested commit.'}
}
Write-Output "RIDGE_REMOTE_READY $Commit"
foreach($path in $launchDir,$releases,$drop,$profileDir){
    if((Test-Path -LiteralPath $path) -and (Get-Item -LiteralPath $path -Force).LinkType){throw "Unexpected link: $path"}
}
[IO.Directory]::CreateDirectory($releases)|Out-Null
if(!(Test-Path -LiteralPath $drop)){
    $stage=Join-Path $releases ".build-$id"
    if(Test-Path -LiteralPath $stage){throw 'Output directory already exists.'}
    if((Get-Item -LiteralPath $releases).PSDrive.Free -lt 16GB){throw 'Insufficient free space for staging.'}
    New-Item -Path $stage -ItemType Directory -ErrorAction Stop | Out-Null
    try{New-FogPackage $stage}
    finally{
        if(Test-Path -LiteralPath $stage){
            Confirm-FogStage $stage
            $busy=Get-Process -Name SurvivalLab -ErrorAction SilentlyContinue |
                Where-Object {!$_.Path -or $_.Path.StartsWith($stage+'\',[StringComparison]::OrdinalIgnoreCase)}
            if($busy){Write-Warning "Check the unfinished client in $stage before removing it."}
            else{
                $diagnostic=Join-Path $releases "failed-$id.log"
                foreach($file in 'package.log','Trial\Cabin.log','Trial\CabinRead.log','Trial\Blade.log'){
                    if(Test-Path -LiteralPath "$stage\$file"){
                        Get-Content -LiteralPath "$stage\$file" -Tail 60 | Add-Content -LiteralPath $diagnostic
                    }
                }
                Write-Warning "Candidate discarded. Log excerpts, if any, in $diagnostic"
                Remove-Item -LiteralPath $stage -Recurse -Force
            }
        }
    }
}
Confirm-FogReceipt
$linkDescription=Get-FogLinkDescription $drop
Confirm-FogSource
if((Get-FogMain) -cne $Commit){throw 'Remote main changed during packaging. Existing link preserved.'}
if(!(Test-Path -LiteralPath $profileDir)){[IO.Directory]::CreateDirectory($profileDir)|Out-Null}
Set-FogDesktopLink
Write-Output "RIDGE_DESKTOP_READY $Commit"
