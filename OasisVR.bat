@echo off
:: OasisVR.bat - Launch Rec Room in normal VR mode with Oasis patch.
:: Runs RecRoom.exe directly (not through Steam or EasyAntiCheat launcher).
::
:: Usage: Double-click, or run from command line.
::   OasisVR.bat
::
:: Prerequisites: version.dll and oasis.ini must be next to RecRoom.exe.
::
:: VR mode: no additional command-line flags. The game defaults to VR mode
:: (boot.config has xrsdk-pre-init-library=XRSDKOpenVR). The +forcemode:screen
:: flag is NOT used, so the launcher will start in whatever mode the game
:: defaults to (typically VR when a headset is detected).
::
:: This "not yet tested at runtime" - the exact VR launch behavior has not
:: been confirmed by running the game.

setlocal

:: Determine the game folder (where this bat file lives).
set "GAME_DIR=%~dp0"
:: Remove trailing backslash for consistency.
if "%GAME_DIR:~-1%"=="\" set "GAME_DIR=%GAME_DIR:~0,-1%"

echo ============================================
echo Oasis VR Launcher (normal start)
echo ============================================
echo Game folder: %GAME_DIR%
echo.

:: Check prerequisites.
if not exist "%GAME_DIR%\RecRoom.exe" (
    echo ERROR: RecRoom.exe not found in %GAME_DIR%
    echo       Place this bat file in the Rec Room game folder.
    pause
    exit /b 1
)

if not exist "%GAME_DIR%\version.dll" (
    echo ERROR: version.dll not found next to RecRoom.exe
    echo       Deploy the Oasis patch first (deploy.bat).
    pause
    exit /b 1
)

if not exist "%GAME_DIR%\oasis.ini" (
    echo ERROR: oasis.ini not found next to RecRoom.exe
    echo       Deploy the Oasis patch first (deploy.bat).
    pause
    exit /b 1
)

echo [OK] RecRoom.exe found
echo [OK] version.dll found
echo [OK] oasis.ini found
echo.
echo Starting RecRoom.exe in normal (VR/default) mode...
echo Mode: normal start (no +forcemode:screen flag)
echo Note: VR mode selection is handled by the game itself (OpenVR pre-init).
echo       This has NOT been tested at runtime - if a headset is not detected,
echo       the game may fall back to screen mode or fail to start.
echo Note: oasis.log will be written next to version.dll.
echo.

cd /d "%GAME_DIR%"
start "" "RecRoom.exe"

echo.
echo Launched. Check %GAME_DIR%\oasis.log for patch probe results.
pause
