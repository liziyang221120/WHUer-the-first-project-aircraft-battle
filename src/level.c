#include "level.h"
#include "pool.h"
#include "waves.h"
#include "player.h"
#include "bullet.h"
#include "enemy.h"
#include "collision.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static const char *levelPaths[LEVEL_COUNT] = {
    "assets/levels/level1.txt", "assets/levels/level2.txt",
    "assets/levels/level3.txt", "assets/levels/boss.txt",
    "assets/levels/custom.txt"
};
static const char *levelNames[LEVEL_COUNT] = {
    "第 1 关 · 初次起飞", "第 2 关 · 交叉火力",
    "第 3 关 · 编队突袭", "第 4 关 · 首领决战", "第 5 关 · 自定义关卡"
};

const char *LevelName(int index)
{
    return index >= 0 && index < LEVEL_COUNT ? levelNames[index] : "未知关卡";
}

const char *LevelPath(int index)
{
    return index >= 0 && index < LEVEL_COUNT ? levelPaths[index] : "";
}

int LevelStart(GameSession *game, int index, char *error, size_t errorSize)
{
    if (index < 0 || index >= LEVEL_COUNT) {
        snprintf(error, errorSize, "关卡编号无效。");
        return 0;
    }
    int bossLevel = (index == 3) ? 1 : 0;
    WaveSet loaded;
    if (!WaveLoad(&loaded, LevelPath(index), bossLevel, error, errorSize)) return 0;

    memset(game, 0, sizeof *game);
    game->levelIndex = index;
    game->state = LEVEL_RUNNING;
    game->waves = loaded;
    PoolInit(&game->pools);
    DropPoolInit(&game->drops);
    PlayerReset(&game->player);
    EnemySetHardMode(0);          /* 正式关卡：稀疏弹幕 */
    error[0] = '\0';
    return 1;
}

/* 单步推进一帧，严格按《三人对接手册》第三节的顺序：
   计时 -> 生成 -> 玩家/敌机/子弹更新 -> 道具下落 -> 三类碰撞+拾取
   -> 帧末回收 -> 胜负判定。 */
static void UpdateStep(GameSession *game, float dt)
{
    game->stats.seconds += dt;
    if (game->stats.pickupNoticeTime > 0.0f) {
        game->stats.pickupNoticeTime -= dt;
    }
    /* 连击计时：2.5 秒内没有新击落则断连 */
    if (game->stats.comboTimer > 0.0f) {
        game->stats.comboTimer -= dt;
        if (game->stats.comboTimer <= 0.0f) game->stats.combo = 0;
    }

    WaveSpawnDue(&game->waves, game->stats.seconds, &game->pools);
    PlayerUpdate(&game->player, &game->pools, &game->stats, dt);
    EnemyUpdateAll(&game->pools, &game->player, dt);
    PlayerSkillsApply(&game->player, &game->pools, dt);
    BulletUpdateAll(&game->pools, dt);
    DropUpdateAll(&game->drops, dt);

    CollisionResolve(&game->pools, &game->drops, &game->player, &game->stats);

    PoolEndFrame(&game->pools);
    DropPoolEndFrame(&game->drops);

    /* 生命归零优先失败；普通关波次用完且无敌机，Boss 关用击杀标记。 */
    if (game->player.lives <= 0) {
        game->state = LEVEL_FAILED;
    } else if (game->waves.hasBoss) {
        if (game->stats.bossDefeated) game->state = LEVEL_CLEARED;
    } else if (game->waves.next >= game->waves.count &&
               PoolCountEnemies(&game->pools) == 0) {
        game->state = LEVEL_CLEARED;
    }
}

void LevelUpdate(GameSession *game, float dt)
{
    if (game->state != LEVEL_RUNNING || !isfinite(dt) || dt <= 0.0f) return;
    while (dt > 0.0f && game->state == LEVEL_RUNNING) {
        float step = dt > 1.0f / 60 ? 1.0f / 60 : dt;
        UpdateStep(game, step);
        dt -= step;
    }
}

void LevelTogglePause(GameSession *game)
{
    if (game->state == LEVEL_RUNNING) game->state = LEVEL_PAUSED;
    else if (game->state == LEVEL_PAUSED) game->state = LEVEL_RUNNING;
}
