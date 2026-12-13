# A 成员练习包 · 对象池

这是 A 在对接第 2 天交来的练习版，用来验证对象池的取槽、标记待回收和帧末回收，**不参与正式游戏编译**。

- 池容量按练习设定：`BULLET_CAP = 4`、`ENEMY_CAP = 4`，正式工程的池在 `src/enemy.c`、`src/bullet.c` 里
- 自带一个独立的 `src/main.c`，可以直接编译成小窗口看四颗子弹和方块敌机

## 编译与运行

```
gcc -std=c99 -Wall -Wextra -Isrc test_pool.c src/pool.c -o test_pool.exe
.\test_pool.exe
```

窗口版（需要 raylib，按本机路径改 `-I` 和库路径）：

```
gcc -std=c99 -Isrc -I..\..\raylib\include src\main.c src\pool.c src\player.c src\bullet.c ^
    ..\..\raylib\lib\libraylib.a -lopengl32 -lgdi32 -lwinmm -o practice_a.exe
```

## C 侧验收结果

在 C 的机器上用 gcc 16.1.0 编译并运行 `test_pool.exe`，输出：

```
Bullet pool OK
Enemy pool OK
```

覆盖的三条约定与《三人对接手册》第 2 天一致：

1. 连续取槽依次得到 0、1、2、3，第 5 次满池返回 `NO_SLOT`
2. 标记 `pending` 后同一帧内仍拿不到该槽，帧末之前不会提前复用
3. `PoolEndFrame` 连续调用两次，同一格只回收一次，回收后能立刻再取

## 与正式工程的差异

正式工程的玩家、子弹、敌机用的是 B 交来的实现：`PlayerUpdate(Player*, BulletPool*, CombatStats*, PlayerInput, float, int, int)`，敌机走 `EnemySystem`，池容量 512 和 128。A 这份练习的签名是 `PlayerUpdate(Player*, Pools*, Stats*, float)`，直接替换会编译不过，所以只作为对接留档，正式构建不包含 `practice/` 下的文件。