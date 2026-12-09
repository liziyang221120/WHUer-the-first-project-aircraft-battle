@echo off
setlocal
cd /d "%~dp0"
set "sources=src/main.c"
set "flags=-O0 -g"
if /I "%~1"=="release" set "flags=-O2 -DNDEBUG"
gcc -std=c99 -Wall -Wextra %flags% -Isrc -Iraylib/include %sources% ^
    raylib/lib/libraylib.a -lopengl32 -lgdi32 -lwinmm -o game.exe
if errorlevel 1 exit /b 1
echo Build OK: game.exe
