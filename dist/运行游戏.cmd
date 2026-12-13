@echo off
rem 双击启动已编译好的 Windows 版：先回到项目根目录，再运行 dist\game.exe
setlocal
cd /d "%~dp0.." || exit /b 1
dist\game.exe
if errorlevel 1 (
    pause
    exit /b 1
)
