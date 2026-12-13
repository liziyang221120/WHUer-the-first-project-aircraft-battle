@echo off
setlocal
cd /d "%~dp0"
set "sources=src/main.c src/ui_text.c src/editor.c src/level.c src/waves.c src/enemy.c src/bullet.c src/player.c src/pool.c src/drops.c src/collision.c src/ranking.c src/perf.c"
set "flags=-O0 -g"
if /I "%~1"=="release" set "flags=-O2 -DNDEBUG"
gcc -std=c99 -Wall -Wextra %flags% -Isrc -Iraylib/include %sources% ^
    raylib/lib/libraylib.a -lopengl32 -lgdi32 -lwinmm -o game.exe
if errorlevel 1 exit /b 1
echo Build OK: game.exe
