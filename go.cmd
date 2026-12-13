@echo off
rem 编译并启动：先跑 release 编译，成功后直接进游戏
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
