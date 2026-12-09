# Plane Game（飞机大战练习）

基于 raylib 的 C 语言小组练习工程。

## 启动命令

- 编译（调试版，带调试信息 `-g`）：在仓库根目录执行 `.\build.cmd`
- 发布版编译：`.\build.cmd release`（`-O2 -DNDEBUG`）
- 运行：看到 `Build OK: game.exe` 后执行 `.\game.exe`

> 编译失败时先修正第一条报错，不要直接运行上一次留下的 `game.exe`。
> 每新增一个 `.c` 源文件，把文件名加到 `build.cmd` 里 `set "sources=..."` 那一行；
> 头文件 `.h` 由对应 `.c` 文件 `#include` 引入，不需要写进编译命令。

## 操作按键

- ↑ / ↓ / ← / →：移动己方飞机（蓝色圆形）
- 红色方块为敌机，持续向下移动
- （后续版本再补充发射子弹等按键）

## 关卡目录

- `src/`：C 语言源码目录
- `data/`：关卡与运行时数据目录（排行榜等）

## 结算记录路径

- 排行榜记录：`data/ranking.txt`
- 运行时临时文件：`data/ranking.tmp`（均已在 `.gitignore` 中忽略，不入库）

## 性能测试入口

- `SetTargetFPS(60)` 锁定帧率
- 后续可用 `GetFPS()`、`GetFrameTime()` 观察帧率与单帧耗时
