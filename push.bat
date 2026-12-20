@echo off
:: push.bat - Commit and push oasis-client to GitHub (Windows, plain git, no WSL).
:: Runs from the oasis-client repo root.
::
:: Usage: push.bat "your commit message"
::

setlocal

if "%~1"=="" (
    echo Usage: push.bat "your commit message"
    pause
    exit /b 1
)

set "COMMIT_MSG=%~1"

echo [1/3] Checking git status...
git status --porcelain
if errorlevel 1 (
    echo ERROR: Not a git repository or git not available.
    pause
    exit /b 1
)

echo [2/3] Staging changes...
git add .
git commit -m "%COMMIT_MSG%"
if errorlevel 1 (
    echo INFO: Nothing to commit (working tree clean).
    goto push
)

:push
echo [3/3] Pushing to GitHub...
git push
if errorlevel 1 (
    echo ERROR: Push failed. Check your remote and credentials.
    pause
    exit /b 1
)

echo Done. Pushed to GitHub.
pause
