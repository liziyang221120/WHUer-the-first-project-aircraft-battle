# 飞机大战（整合版）

> 课程项目：纵版弹幕射击，三人组队。对象池管理子弹与敌机，文本配置驱动关卡。

以《三人对接手册》为接口契约整合的项目：

- **A 的内容**（来自 `PlaneGamePracticeA.zip`，已按手册扩充到正式规模）：`player.c/.h`、`pool.c/.h`、`bullet.c/.h`
- **库中内容**（来自 GitHub 仓库 `liziyang221120/WHUer-the-first-project-aircraft-battle`）：`enemy`、`waves`、`drops`、`collision`、`ranking`、`level`、`perf`、`editor`、`ui_text`、`main`，以及 raylib 5.5（Windows 版库和头文件）

整合原则：**字段与函数原型以《三人对接手册》为准**。库代码里与手册冲突的类型已改写为手册版本：

| 库中原名 | 手册契约名 |
| --- | --- |
| `BulletSide` / `EnemyType` / `CombatStats` | `Side` / `EnemyKind` / `Stats` |
| `BulletPool` + `EnemySystem`（两套池） | 统一的 `Pools`（内含 bullets[] 与 enemies[]） |
| `BulletSpawn` / `EnemySpawn(EnemySystem*,type,x,y,speed)` | `PoolTakeBullet` / `EnemySpawn(Pools*,kind,x,y)` |
| 波次文件 7 列（含速度） | 手册的 6 列：秒数 类型 起始X 起始Y 数量 横向间距 |
| `WaveLoad(waves,path,error,n)` | `WaveLoad(WaveSet*,path,bossLevel,error,errorSize)` |

新增字段（经整合说明：`previousX/previousY`、`arrived/moveTime`、`kills/bossDefeated` 等）只用于连续碰撞、Boss 阶段和结算展示，由写入方模块维护、C 的碰撞与绘制读取，不改变手册规定的字段名与函数签名。

## 编译运行

在仓库根目录（有 `build.cmd` 的那层）：

```
.\build.cmd           调试版（-O0 -g）
.\build.cmd release   发布版（-O2 -DNDEBUG）
.\game.exe            运行
```

看到 `Build OK: game.exe` 再运行。编译器需 MinGW-w64 的 `gcc` 在 PATH 中，目标为 `x86_64-w64-mingw32`。

## 按键

| 界面 | 按键 | 作用 |
| --- | --- | --- |
| 菜单 | Enter / R / E / F9 | 选关 / 排行榜 / 关卡编辑器 / 性能测试 |
| 选关 | 1-5 / Esc | 开始对应关卡（第 4 关为 Boss，第 5 关为自定义关）/ 返回 |
| 游戏中 | 方向键 / 空格 / P 或 Esc | 移动 / 开火 / 暂停 |
| 暂停 | P 或 Esc / M | 继续 / 返回菜单 |
| 结算 | R / N / Enter | 重开 / 下一关 / 返回菜单 |
| 性能测试 | F10 | 退出测试 |

窗口关闭按钮是唯一退出方式。

## 关卡配置（6 列 / 可选第 7 列）

`assets/levels/` 下 `level1.txt`、`level2.txt`、`level3.txt`、`boss.txt`：

```
秒数 类型 起始X 起始Y 数量 横向间距
1 LINE 240 100 1 0
```

想给某一波单独指定速度，就在 Y 后面加第 7 列：

```
秒数 类型 起始X 起始Y 速度 数量 横向间距
1 LINE 240 100 80 3 60
```

六列用该机型默认速度（普通机 60、首领 100），七列以第 7 列为准（10~400）。两种写法可以混用，改完保存即可，不用改代码。

类型：`LINE / SINE / CHASE / SHOOT / BOSS`。`#` 开头为注释，空行忽略。前三关为普通关（不能含 BOSS），boss.txt 为 Boss 关（恰好一条 BOSS 记录，放在最后）。编辑器保存的自定义关在 `assets/levels/custom.txt`，按 5 试玩。

进度与实测记录见 [成员C日志.md](成员C日志.md)，逐文件说明见 [文件结构说明.md](文件结构说明.md)。

## 分工对应

| 成员 | 文件 |
| --- | --- |
| A | `player.c/.h`、`pool.c/.h`、`bullet.c/.h` |
| B | `enemy.c/.h`、`waves.c/.h`、`assets/levels/*.txt` |
| C | `game_types.h`、`main.c`、`collision.c/.h`、`ranking.c/.h`、`drops.c/.h`、`level.c/.h`、`perf.c/.h`、`editor.c/.h`、`ui_text.c/.h`、`build.cmd` |

## 排行榜与性能数据

- 榜单：`data/ranking.txt`，最多 10 条，每行 `关卡 分数 发射数 命中数 用时秒`，先写 `.tmp` 再原子替换。
- 性能：`data/perf.csv`（F9 场景，预热 5 秒后采样 60 秒，含平均 FPS、P95、最大帧耗时与超时帧占比）。
- 这些运行生成的文件都在 `.gitignore` 中。
