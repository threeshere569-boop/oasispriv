@echo off
:: OasisScreen.bat - Launch Rec Room in flat monitor (non-VR) mode with Oasis patch.
:: Runs RecRoom.exe directly (not through Steam or EasyAntiCheat launcher).
::
:: Usage: Double-click, or run from command line.
::   OasisScreen.bat
::
:: Prerequisites: version.dll and oasis.ini must be next to RecRoom.exe.

setlocal

:: Determine the game folder (where this bat file lives).
set "GAME_DIR=%~dp0"
:: Remove trailing backslash for consistency.
if "%GAME_DIR:~-1%"=="\" set "GAME_DIR=%GAME_DIR:~0,-1%"

echo ============================================
echo Oasis Screen Launcher (flat monitor, non-VR)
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
echo Starting RecRoom.exe in non-VR (screen) mode...
echo Mode: flat monitor (+forcemode:screen)
echo Note: oasis.log will be written next to version.dll.
echo.

cd /d "%GAME_DIR%"
start "" "RecRoom.exe" +forcemode:screen

echo.
echo Launched. Check %GAME_DIR%\oasis.log for patch probe results.
pause
