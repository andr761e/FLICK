@echo off
setlocal

set "PROJECT_ROOT=%~dp0"
set "PROJECT=%PROJECT_ROOT%FLICK.uproject"
set "ENGINE_ROOT=%FLICK_UNREAL_ENGINE_ROOT%"
if "%ENGINE_ROOT%"=="" set "ENGINE_ROOT=C:\Program Files\Epic Games\UE_5.8"
set "RUN_UAT=%ENGINE_ROOT%\Engine\Build\BatchFiles\RunUAT.bat"
set "OUTPUT=%PROJECT_ROOT%Builds\Development"
set "STAGING_ROOT=%FLICK_STAGING_DIR%"
if "%STAGING_ROOT%"=="" set "STAGING_ROOT=%PROJECT_ROOT%Saved\StagedBuilds"
set "uebp_LogFolder=%PROJECT_ROOT%Saved\AutomationToolLogs"
set "uebp_FinalLogFolder=%uebp_LogFolder%"
set "STEAM_APP_ID=%PROJECT_ROOT%Build\Steam\steam_appid.txt"

if not exist "%RUN_UAT%" (
    echo Unreal Automation Tool was not found at:
    echo   %RUN_UAT%
    echo Set FLICK_UNREAL_ENGINE_ROOT to your Unreal Engine installation folder.
    exit /b 1
)

if not exist "%PROJECT%" (
    echo FLICK.uproject was not found beside this command.
    exit /b 1
)

if not exist "%STEAM_APP_ID%" (
    echo Steam test App ID file was not found at:
    echo   %STEAM_APP_ID%
    exit /b 1
)

echo Packaging FLICK Development for Windows...
echo Output: %OUTPUT%
echo Temporary staging: %STAGING_ROOT%
echo.

call "%RUN_UAT%" BuildCookRun ^
    -project="%PROJECT%" ^
    -noP4 ^
    -platform=Win64 ^
    -clientconfig=Development ^
    -build ^
    -cook ^
    -map=/Engine/Maps/Entry ^
    -stage ^
    -stagingdirectory="%STAGING_ROOT%" ^
    -pak ^
    -prereqs ^
    -archive ^
    -archivedirectory="%OUTPUT%" ^
    -utf8output

if not "%errorlevel%"=="0" (
    echo.
    echo FLICK packaging failed. Review the Unreal Automation Tool errors above.
    exit /b 1
)

set "PACKAGE_ROOT=%OUTPUT%\Windows"
set "GAME_BIN=%PACKAGE_ROOT%\FLICK\Binaries\Win64"

if not exist "%PACKAGE_ROOT%\FLICK.exe" (
    echo.
    echo Packaging completed, but the expected executable was not found:
    echo   %PACKAGE_ROOT%\FLICK.exe
    exit /b 1
)

if not exist "%GAME_BIN%\FLICK.exe" (
    echo.
    echo Packaging completed, but the expected game binary was not found:
    echo   %GAME_BIN%\FLICK.exe
    exit /b 1
)

copy /Y "%STEAM_APP_ID%" "%PACKAGE_ROOT%\steam_appid.txt" >nul
copy /Y "%STEAM_APP_ID%" "%GAME_BIN%\steam_appid.txt" >nul
copy /Y "%PROJECT_ROOT%Build\Review\START_HERE.txt" "%PACKAGE_ROOT%\START_HERE.txt" >nul
if errorlevel 1 (
    echo Could not include the review instructions in the package.
    exit /b 1
)

findstr /I /L /C:"FLICK/Content/Audio/FLICK.sfx" "%PACKAGE_ROOT%\Manifest_UFSFiles_Win64.txt" >nul
if errorlevel 1 (
    echo Missing FLICK sound bank in the packaged content manifest.
    exit /b 1
)

if /I "%FLICK_SKIP_PACKAGE_STARTUP_TEST%"=="1" goto startup_check_skipped
echo.
echo Verifying tutorial films, startup, BOB onboarding and menu actions...
for %%F in (Opening Bob) do (
    findstr /I /L /C:"FLICK/Content/FirstContact/%%F.film" "%PACKAGE_ROOT%\Manifest_UFSFiles_Win64.txt" >nul
    if errorlevel 1 (
        echo Missing tutorial film in the packaged content manifest: %%F.film
        exit /b 1
    )
)
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%PROJECT_ROOT%Tools\Test-FlickPackagedStartup.ps1" -PackageRoot "%PACKAGE_ROOT%" -TimeoutSeconds 120
if not "%errorlevel%"=="0" (
    echo.
    echo Package was built, but its startup check failed. Do not distribute it.
    echo Review Saved\PackageStartupQA for the failing log.
    exit /b 1
)
goto startup_check_complete

:startup_check_skipped
echo WARNING: packaged startup test explicitly skipped by FLICK_SKIP_PACKAGE_STARTUP_TEST=1.

:startup_check_complete
echo.
echo FLICK Development package is ready:
echo   %PACKAGE_ROOT%
echo.
echo Zip the entire Windows folder when sharing the build.
exit /b 0
