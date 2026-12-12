@echo off
setlocal
cd /d "%~dp0" || exit /b 1
call build.cmd release
if errorlevel 1 (
    pause
    exit /b 1
)
game.exe
if errorlevel 1 (
    pause
    exit /b 1
)
