@echo off
rem 一键编译：.\build.cmd 出调试版，.\build.cmd release 出优化版，看到 Build OK 再运行 game.exe
setlocal
cd /d "%~dp0"
set "sources=src/main.c src/ui_text.c src/editor.c src/level.c src/waves.c src/enemy.c src/bullet.c src/player.c src/pool.c src/drops.c src/collision.c src/ranking.c src/perf.c src/sprites.c src/sprites_enemy.c src/sprites_boss.c src/danmaku.c"
set "flags=-O0 -g"
if /I "%~1"=="release" set "flags=-O2 -DNDEBUG"
gcc -std=c99 -Wall -Wextra %flags% -Isrc -Iraylib/include %sources% ^
    raylib/lib/libraylib.a -lopengl32 -lgdi32 -lwinmm -o game.exe
if errorlevel 1 exit /b 1
echo Build OK: game.exe
