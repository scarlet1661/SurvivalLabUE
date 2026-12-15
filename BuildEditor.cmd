@echo off
setlocal
cd /d "%~dp0"
set "Engine=%ProgramFiles%\Epic Games\UE_5.8\Engine"
if not "%~1"=="" set "Engine=%~1"
if not exist "%Engine%\Build\BatchFiles\Build.bat" (
    echo Unreal Engine 5.8.4 is required. Use BuildEditor.cmd "D:\YourUEFolder\Engine" for a custom path.
    pause
    exit /b 2
)
set "player=%~dp0Content\Ridge\Silver\SK_SilverH.uasset"
if not exist "%player%" goto missing
for %%G in ("%player%") do if %%~zG LSS 1000000 goto missing
call "%Engine%\Build\BatchFiles\Build.bat" SurvivalLabEditor Win64 Development "-Project=%~dp0SurvivalLab.uproject" -WaitMutex -NoHotReloadFromIDE -MaxParallelActions=6
if errorlevel 1 (
    echo Check the first build error and the MSVC and Windows SDK installations.
    pause
    exit /b 1
)
echo Build finished. Open SurvivalLab.uproject in UE 5.8.4.
exit /b 0
:missing
echo Missing game assets. Finish the Git LFS download first.
pause
exit /b 3
