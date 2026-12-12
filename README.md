# Plane Game（飞机大战）

raylib + C99 的四人小组课程项目。480×640 竖屏，四个关卡 + 一个 Boss，含菜单、选关、暂停、结算、排行榜和性能测试六个界面。

## 一、准备环境

每个人自己准备一份 raylib 发布包，**不随仓库分发**（`.gitignore` 已忽略 `/raylib/`）。

把 raylib 5.x 的 Windows 版解压后，目录结构必须是：

```
PlaneGame/
├─ raylib/
│  ├─ include/raylib.h ...
│  └─ lib/libraylib.a
├─ src/
├─ assets/levels/
├─ data/
├─ build.cmd
└─ README.md
```

编译器用 MinGW-w64 的 `gcc`（命令要在 `PATH` 里）。

## 二、启动命令

在仓库根目录（`build.cmd` 所在目录）执行：

```
.\build.cmd           调试版，-O0 -g
.\build.cmd release   发布版，-O2 -DNDEBUG
.\game.exe            运行
```

只有看到 `Build OK: game.exe` 才运行 `game.exe`；编译失败先修第一条报错，别跑上一次留下的旧 exe。

### 窗口大小

逻辑分辨率固定 480×640（碰撞、波次、界面全部按这个坐标写），窗口在启动时自动按显示器高度放大到约 8~9 成，并居中摆放；窗口可以拖动缩放，比例不对时上下或左右留黑边，不会拉伸变形。

换显示器或觉得太大/太小，改 `src/main.c` 里 `windowScale` 的上下限即可（当前 1.0~2.5 倍）。

新增 `.c` 后必须把它加到 `build.cmd` 的 `set "sources=..."` 那一行；`.h` 靠 `#include` 引入，不用写进命令。

当前源码清单（10 个 .c）：`main.c level.c waves.c enemy.c bullet.c player.c drops.c collision.c ranking.c perf.c`。

## 三、按键

| 界面 | 按键 | 作用 |
| --- | --- | --- |
| 菜单 | ENTER | 进入选关 |
| 菜单 | R | 打开排行榜 |
| 菜单 | F9 | 进入性能测试 |
| 选关 | 1 / 2 / 3 / 4 | 开始对应关卡 |
| 选关 | ESC | 回菜单 |
| 游戏中 | ↑ ↓ ← → | 移动飞机 |
| 游戏中 | SPACE | 开火 |
| 游戏中 | P 或 ESC | 暂停 |
| 暂停 | P 或 ESC | 继续（计时、波次、碰撞全部冻结） |
| 暂停 | M | 回菜单 |
| 结算 | R | 重开本关 |
| 结算 | ENTER | 回菜单 |
| 排行榜 | ESC | 回菜单 |
| 性能测试 | F10 | 退出测试回菜单 |

窗口关闭按钮是唯一的退出方式（`SetExitKey(KEY_NULL)`，ESC 不退出）。

## 四、关卡目录

关卡配置在 `assets/levels/`：

| 文件 | 关卡 | 波数 |
| --- | --- | --- |
| `level1.txt` | Level 1 - First Flight | 8 |
| `level2.txt` | Level 2 - Crossfire | 10 |
| `level3.txt` | Level 3 - Formation | 12 |
| `boss.txt` | Level 4 - Boss | 5（含 Boss） |

波次文件每行 7 列，`#` 开头为注释、空行忽略：

```
时间(秒) 类型 x坐标 y坐标 速度 数量 间距
```

类型只有 `LINE / SINE / CHASE / SHOOT / BOSS`。示例：

```
0  LINE  120  -30  80  3  90
```

配置文件写坏时不会崩，选关界面底部会显示 `Config error` 和具体行号原因，修好后重新选关即可。

## 五、结算与排行榜

- 排行榜：`data/ranking.txt`，最多 10 条，每行 5 列 `关卡 分数 发射数 命中数 用时秒`
- 临时文件：`data/ranking.tmp`，写榜时先写临时文件再原子替换，防止中途失败把榜写坏
- 排序：分数降序；分数相同按用时升序（快者在前）
- 坏行自动跳过，不会导致读取失败；文件不存在时按空榜处理
- 每次结算只写入一次，停在结算界面不会重复记录
- 两个文件都在 `.gitignore` 里，不入库

## 六、性能测试

菜单按 F9 进入：

1. 预热 5 秒，不计入统计
2. 采样 60 秒，画面固定 220 发子弹（20 列 × 11 行网格交替上/下），碰撞照常参与计算
3. 生命归零自动复位，保证跑满一分钟
4. 结束后写出 `data/perf.csv`，前几行是汇总，后面是逐帧毫秒数

HUD 显示可见子弹数、目标数、平均 FPS、最大帧耗时、超 16.67 ms 帧占比、可见子弹数区间。采样过程中平均 FPS 与最大耗时实时刷新，P95 在 60 秒结束时给出。

`data/perf.csv` 已在 `.gitignore` 中忽略（每台机器结果不同，不提交）。

## 七、模块分工

| 成员 | 负责 | 文件 |
| --- | --- | --- |
| A | 玩家、子弹 | `player.c/.h`、`bullet.c/.h` |
| B | 关卡、敌机、波次、掉落 | `level.c/.h`、`waves.c/.h`、`enemy.c/.h`、`drops.c/.h`、`assets/levels/*.txt` |
| C | 公共类型、主循环与六状态界面、碰撞、排行榜、性能测试 | `game_types.h`、`main.c`、`collision.c/.h`、`ranking.c/.h`、`perf.c/.h` |
| 共同 | 构建脚本、说明、验收 | `build.cmd`、`README.md`、`.gitignore` |

## 八、协作流程

1. 改动前先 `git pull`，改完先 `.\build.cmd` 确认 `Build OK`
2. 只提交源码、配置、说明和 `data/.gitkeep`；不提交 `raylib/`、`*.exe`、`*.o`、排行榜、性能数据
3. 提交信息写清楚改了哪个模块，例如 `碰撞：修复 Boss 撞击被回收`
4. 合并冲突时以 `game_types.h` 为准，接口改动先在小群说一声