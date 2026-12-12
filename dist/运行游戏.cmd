@echo off
setlocal
cd /d "%~dp0.." || exit /b 1
dist\game.exe
if errorlevel 1 (
    pause
    exit /b 1
)
