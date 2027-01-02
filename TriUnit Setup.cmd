@echo off
setlocal
cd /d "%~dp0" || exit /b 1
title TriUnit Recomp Setup
if exist triunit-release.json goto open
if "%RECOMPLAUNCHER%"=="1" goto open

"%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe" -NoLogo -NoProfile -ExecutionPolicy RemoteSigned -File "%~dp0tools\setup\portable.ps1" -Launcher
if errorlevel 1 goto failed

:open
if not exist triunit.exe (
    echo Incomplete installation. Check the release download before opening TriUnit.
    goto failed
)
start "" "%~dp0triunit.exe"
exit /b 0

:failed
echo Setup stopped. See README.md for manual installation.
pause
exit /b 1
