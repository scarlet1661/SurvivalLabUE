@echo off
setlocal
cd /d "%~dp0"
set "rc=1"
set "GIT_OPTIONAL_LOCKS=0"
for /d %%G in ("%LOCALAPPDATA%\GitHubDesktop\app-*") do if exist "%%G\resources\app\git\cmd\git.exe" set "DesktopGit=%%G\resources\app\git\cmd"
if defined DesktopGit set "PATH=%DesktopGit%;%PATH%"
if not exist ".git" goto missing
echo Fogline requires Unreal Engine 5.9 for editing. File validation does not launch Unreal.
git log -1 --format="Revision %%H"
if errorlevel 1 goto missing
git status -sb
if errorlevel 1 goto missing
powershell.exe -NoProfile -NonInteractive -Command "if((git remote get-url origin) -notmatch '^((https://github\.com/)|(git@github\.com:))scarlet1661/SurvivalLabUE(\.git)?/?$'){exit 1}"
if errorlevel 1 goto missing
for /f "delims=" %%G in ('git status --porcelain') do goto dirty
git lfs version
if errorlevel 1 goto missing
powershell.exe -NoProfile -NonInteractive -Command "$ErrorActionPreference='Stop'; $files=@(git lfs ls-files --long); if($LASTEXITCODE -or !$files.Count){exit 1}; foreach($line in $files){if($line -notmatch '^([0-9a-f]{64}) \* (.+)$'){ Write-Output $line; exit 1 }; $item=$Matches[2]; $sha=$Matches[1]; $stream=[IO.File]::OpenRead([IO.Path]::GetFullPath($item)); $hasher=[Security.Cryptography.SHA256]::Create(); try{$actual=[BitConverter]::ToString($hasher.ComputeHash($stream)).Replace('-','')}finally{$hasher.Dispose();$stream.Dispose()}; if($actual -ne $sha){Write-Output $item; exit 1}}; Write-Output ('Checked LFS assets: '+$files.Count)"
if errorlevel 1 goto incomplete
echo Local files verified. Compare branch and Revision after pulling in GitHub Desktop.
echo Editor code has not been built by this check. OpenEditor.cmd updates it before launch.
set "rc=0"
goto done
:missing
echo Open the scarlet1661/SurvivalLabUE checkout. GitHub Desktop or Git with LFS is required.
goto done
:dirty
echo Local changes found. Preserve your work before comparing revisions.
goto done
:incomplete
echo Large files are missing or differ. Confirm access to this repo and the LFS download.
:done
if /i not "%~1"=="--no-pause" pause
exit /b %rc%
