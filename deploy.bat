@echo off
:: deploy.bat - Build oasis-client and copy the DLL + ini + launchers to the game folder.
:: Windows only. Runs plain cmd (no WSL).
::
:: CONFIGURATION: set GAME_DIR to your Rec Room game folder. Only this one line
:: contains a machine-specific path.
::
set "GAME_DIR=C:\dev\Recora2023"

if not exist "%GAME_DIR%\RecRoom.exe" (
    echo ERROR: GAME_DIR does not look like the Rec Room game folder: %GAME_DIR%
    echo Set GAME_DIR at the top of deploy.bat.
    pause
    exit /b 1
)

:: Build directory must be outside the game folder and outside the repo root to avoid
:: committing build artifacts.
set "BUILD_DIR=%~dp0build"

echo [1/5] Configuring CMake (x64, Release)...
cmake -S "%~dp0" -B "%BUILD_DIR%" -A x64 -DCMAKE_BUILD_TYPE=Release >nul 2>&1
if errorlevel 1 (
    echo ERROR: CMake configure failed. Install Visual Studio 2022 with C++ workload.
    pause
    exit /b 1
)

echo [2/5] Building version.dll...
cmake --build "%BUILD_DIR%" --config Release >nul 2>&1
if errorlevel 1 (
    echo ERROR: Build failed.
    pause
    exit /b 1
)

:: Locate the built DLL (output name is version.dll).
set "DLL_PATH=%BUILD_DIR%\bin\Release\version.dll"
if not exist "%DLL_PATH%" (
    echo ERROR: Built DLL not found at %DLL_PATH%
    pause
    exit /b 1
)

echo [3/5] Copying version.dll and oasis.ini to game folder...
copy /Y "%DLL_PATH%" "%GAME_DIR%\version.dll" >nul
copy /Y "%~dp0oasis.ini" "%GAME_DIR%\oasis.ini" >nul

echo [4/5] Copying launcher scripts to game folder...
copy /Y "%~dp0OasisScreen.bat" "%GAME_DIR%\OasisScreen.bat" >nul
copy /Y "%~dp0OasisVR.bat" "%GAME_DIR%\OasisVR.bat" >nul

echo [5/5] Done. Files deployed to %GAME_DIR%:
dir "%GAME_DIR%\version.dll" "%GAME_DIR%\oasis.ini" "%GAME_DIR%\OasisScreen.bat" "%GAME_DIR%\OasisVR.bat"
echo.
echo Launch Rec Room using OasisScreen.bat (non-VR) or OasisVR.bat (VR/default).
echo Then check %GAME_DIR%\oasis.log for probe results.
pause
