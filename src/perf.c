#include "perf.h"
#include "pool.h"
#include "player.h"
#include "bullet.h"
#include "enemy.h"
#include "collision.h"
#include "ui_text.h"
#include "raylib.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int spawnCursor;

/* 顶部维持 11 架高血量普通敌机，碰撞照常发生但不会打完。 */
static void PerfSpawnEnemies(GameSession *game)
{
    const int want = PERF_GRID_ROWS;
    while (PoolCountEnemies(&game->pools) < want) {
        int slot = PoolCountEnemies(&game->pools);
        float x = 40.0f + (float)slot * 40.0f;
        float y = -40.0f - (float)(slot % 3) * 25.0f;
        int index = EnemySpawn(&game->pools, ENEMY_LINE, x, y, 45.0f);
        if (index == NO_SLOT) break;
        Enemy *e = &game->pools.enemies[index];
        e->hp = e->maxHp = 1000000;
        e->points = 0;
        e->drop = DROP_NONE;
    }
}

static int CountActiveBullets(const Pools *pools)
{
    int count = 0;
    for (int i = 0; i < BULLET_CAP; i++) {
        if (pools->bullets[i].active) count++;
    }
    return count;
}

/* 20 列 x 11 行网格错开位置，玩家弹向上、敌弹向下，速度都非零。 */
static void PerfTopUpBullets(GameSession *game)
{
    int active = CountActiveBullets(&game->pools);
    int guard = 0;
    while (active < PERF_TARGET_BULLETS && guard++ < BULLET_CAP) {
        int cell = spawnCursor % (PERF_GRID_COLS * PERF_GRID_ROWS);
        spawnCursor++;
        int col = cell % PERF_GRID_COLS;
        int row = cell / PERF_GRID_COLS;
        float x = 24.0f + (float)col * 22.0f;
        float y = 150.0f + (float)row * 42.0f;
        Side side = (cell % 2 == 0) ? SIDE_PLAYER : SIDE_ENEMY;
        float vy = (side == SIDE_PLAYER) ? -150.0f : 90.0f;
        int slot = PoolTakeBullet(&game->pools);
        if (slot == NO_SLOT) break;
        Bullet *b = &game->pools.bullets[slot];
        b->x = b->previousX = x;
        b->y = b->previousY = y;
        b->vx = 0.0f;
        b->vy = vy;
        b->radius = 4.0f;
        b->side = side;
        active++;
    }
}

void PerfReset(PerfStats *stats, GameSession *game)
{
    memset(stats, 0, sizeof *stats);
    stats->visibleMin = -1;
    spawnCursor = 0;

    memset(game, 0, sizeof *game);
    game->levelIndex = 0;
    game->state = LEVEL_RUNNING;
    PoolInit(&game->pools);
    DropPoolInit(&game->drops);
    PlayerReset(&game->player);

    PerfSpawnEnemies(game);
    PerfTopUpBullets(game);
}

void PerfUpdate(GameSession *game, float dt)
{
    if (!isfinite(dt) || dt <= 0.0f) return;

    game->stats.seconds += dt;
    PlayerUpdate(&game->player, &game->pools, &game->stats, dt);
    EnemyUpdateAll(&game->pools, &game->player, dt);
    BulletUpdateAll(&game->pools, dt);
    DropUpdateAll(&game->drops, dt);

    CollisionResolve(&game->pools, &game->drops, &game->player, &game->stats);

    PoolEndFrame(&game->pools);
    DropPoolEndFrame(&game->drops);

    /* 压力场景不判负：生命归零原地复位，保证跑满采样。 */
    if (game->player.lives <= 0) {
        game->player.lives = 3;
        game->player.fireLevel = 1;
        game->player.shield = 0;
        game->player.x = game->player.previousX = 240.0f;
        game->player.y = game->player.previousY = 560.0f;
        game->player.invincibleTime = 1.0f;
    }

    PerfSpawnEnemies(game);
    PerfTopUpBullets(game);
    game->state = LEVEL_RUNNING;
}

int PerfVisibleBullets(const Pools *pools)
{
    int count = 0;
    for (int i = 0; i < BULLET_CAP; i++) {
        const Bullet *b = &pools->bullets[i];
        if (!b->active || b->pending) continue;
        if (b->x + b->radius < 0 || b->x - b->radius > SCREEN_W) continue;
        if (b->y + b->radius < 0 || b->y - b->radius > SCREEN_H) continue;
        count++;
    }
    return count;
}

static int CompareFloat(const void *a, const void *b)
{
    float x = *(const float *)a;
    float y = *(const float *)b;
    return (x > y) - (x < y);
}

void PerfFinish(PerfStats *stats)
{
    if (stats->finished) return;
    stats->finished = 1;
    if (stats->count <= 0) return;

    float total = 0.0f;
    for (int i = 0; i < stats->count; i++) total += stats->frames[i];
    stats->measuredSeconds = total;
    stats->avgFps = (float)stats->count / (total > 0.0f ? total : 1.0f);

    float *sorted = (float *)malloc(sizeof(float) * (size_t)stats->count);
    if (sorted == NULL) return;
    for (int i = 0; i < stats->count; i++) sorted[i] = stats->frames[i];
    qsort(sorted, (size_t)stats->count, sizeof(float), CompareFloat);

    int p95Index = (int)ceil(0.95 * (double)stats->count) - 1;
    if (p95Index < 0) p95Index = 0;
    if (p95Index >= stats->count) p95Index = stats->count - 1;
    stats->p95Ms = sorted[p95Index] * 1000.0f;
    stats->maxMs = sorted[stats->count - 1] * 1000.0f;

    int slow = 0;
    for (int i = 0; i < stats->count; i++) {
        if (sorted[i] > 0.01667f) slow++;
    }
    stats->slowRatio = 100.0f * (float)slow / (float)stats->count;
    free(sorted);
}

int PerfRecordFrame(PerfStats *stats, float frameTime, int visibleBullets)
{
    if (stats->finished || frameTime <= 0.0f) return 0;
    stats->elapsed += frameTime;
    if (stats->elapsed <= (float)PERF_WARMUP_SECONDS) return 0;

    if (stats->count < PERF_SAMPLE_CAP) stats->frames[stats->count++] = frameTime;
    stats->measuredSeconds += frameTime;
    if (stats->measuredSeconds > 0.0f) {
        stats->avgFps = (float)stats->count / stats->measuredSeconds;
    }
    if (frameTime * 1000.0f > stats->maxMs) stats->maxMs = frameTime * 1000.0f;
    if (stats->visibleMin < 0 || visibleBullets < stats->visibleMin) {
        stats->visibleMin = visibleBullets;
    }
    if (visibleBullets > stats->visibleMax) stats->visibleMax = visibleBullets;

    if (stats->elapsed >= (float)(PERF_WARMUP_SECONDS + PERF_SAMPLE_SECONDS)) {
        PerfFinish(stats);
        return 1;
    }
    return 0;
}

int PerfSaveCsv(const PerfStats *stats, const char *path)
{
    FILE *file = fopen(path, "w");
    if (file == NULL) return 0;
    fprintf(file, "# Plane Game performance test\n");
    fprintf(file, "# frames %d, measured %.3f s\n", stats->count, stats->measuredSeconds);
    fprintf(file, "# avg_fps %.2f, p95_ms %.3f, max_ms %.3f, over_16_67_ratio %.2f%%\n",
            stats->avgFps, stats->p95Ms, stats->maxMs, stats->slowRatio);
    fprintf(file, "frame,ms\n");
    int ok = 1;
    for (int i = 0; i < stats->count; i++) {
        if (fprintf(file, "%d,%.4f\n", i + 1, stats->frames[i] * 1000.0f) < 0) {
            ok = 0;
            break;
        }
    }
    if (fclose(file) != 0) ok = 0;
    return ok;
}

void PerfDrawHud(const GameSession *game, const PerfStats *stats)
{
    int visible = PerfVisibleBullets(&game->pools);
    DrawRectangle(8, 128, 464, 136, (Color){255, 255, 255, 235});
    DrawRectangleLines(8, 128, 464, 136, GRAY);
    UiDrawText("性能测试  （F10 返回主菜单）", 16, 134, 18, DARKBLUE);
    UiDrawText(TextFormat("可见子弹 %d / 目标 %d   活跃 %d",
                        visible, PERF_TARGET_BULLETS, CountActiveBullets(&game->pools)),
               16, 158, 16, DARKGRAY);

    if (stats->elapsed <= (float)PERF_WARMUP_SECONDS) {
        UiDrawText(TextFormat("预热中 %.1f / %d 秒", stats->elapsed, PERF_WARMUP_SECONDS),
                   16, 180, 16, MAROON);
    } else if (!stats->finished) {
        UiDrawText(TextFormat("采样中 %.1f / %d 秒",
                            stats->elapsed - (float)PERF_WARMUP_SECONDS,
                            PERF_SAMPLE_SECONDS), 16, 180, 16, DARKGREEN);
    } else {
        UiDrawText("采样完成，结果文件 data/perf.csv", 16, 180, 16, DARKGREEN);
    }

    if (stats->finished) {
        UiDrawText(TextFormat("平均帧率 %.1f   P95 %.2f毫秒   最慢 %.2f毫秒",
                            stats->avgFps, stats->p95Ms, stats->maxMs),
                   16, 202, 14, DARKGRAY);
    } else {
        UiDrawText(TextFormat("平均帧率 %.1f   最慢 %.2f毫秒   P95 采样后显示",
                            stats->avgFps, stats->maxMs), 16, 202, 14, DARKGRAY);
    }
    UiDrawText(TextFormat("超时帧 %.1f%%   可见子弹 最少 %d / 最多 %d",
                        stats->slowRatio,
                        stats->visibleMin < 0 ? 0 : stats->visibleMin,
                        stats->visibleMax), 16, 224, 14, DARKGRAY);
    UiDrawText("自动压力场景，碰撞持续运行，成绩不计入排行榜",
               16, 246, 12, GRAY);
}
