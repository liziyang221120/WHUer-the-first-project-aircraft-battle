#include "perf.h"
#include "collision.h"
#include "raylib.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static int spawnCursor;

/* 顶部维持 11 架普通敌机，血量给足，保证压力场景里碰撞真实发生但不会打完。 */
static void PerfSpawnEnemies(GameSession *game)
{
    const int want = PERF_GRID_ROWS;
    while (game->enemies.enemyCount < want) {
        int slot = game->enemies.enemyCount;
        float x = 40.0f + (float)slot * 40.0f;
        float y = -40.0f - (float)(slot % 3) * 25.0f;
        int index = EnemySpawn(&game->enemies, ENEMY_LINE, x, y, 45.0f);
        if (index == -1) break;
        Enemy *enemy = &game->enemies.enemies[index];
        enemy->hp = 1000000;
        enemy->maxHp = 1000000;
        enemy->points = 0;
        enemy->drop = DROP_NONE;
    }
}

static int CountActiveBullets(const BulletPool *pool)
{
    int count = 0;
    for (int i = 0; i < BULLET_CAP; i++) {
        if (pool->items[i].active) count++;
    }
    return count;
}

/* 按 20 列 x 11 行网格错开出生位置，玩家弹向上、敌弹向下，速度都非零。 */
static void PerfTopUpBullets(GameSession *game)
{
    int active = CountActiveBullets(&game->bullets);
    int guard = 0;
    while (active < PERF_TARGET_BULLETS && guard++ < BULLET_CAP) {
        int cell = spawnCursor % (PERF_GRID_COLS * PERF_GRID_ROWS);
        spawnCursor++;
        int col = cell % PERF_GRID_COLS;
        int row = cell / PERF_GRID_COLS;
        float x = 24.0f + (float)col * 22.0f;
        float y = 150.0f + (float)row * 42.0f;
        BulletSide side = (cell % 2 == 0) ? SIDE_PLAYER : SIDE_ENEMY;
        float vy = (side == SIDE_PLAYER) ? -150.0f : 90.0f;
        if (BulletSpawn(&game->bullets, side, x, y, 0.0f, vy, 4.0f) == -1) break;
        active++;
    }
}

void PerfReset(PerfStats *stats, GameSession *game)
{
    *stats = (PerfStats){0};
    stats->visibleMin = -1;
    spawnCursor = 0;

    *game = (GameSession){0};
    game->levelIndex = 0;
    game->state = LEVEL_RUNNING;
    EnemySystemInit(&game->enemies);
    BulletPoolInit(&game->bullets);
    DropPoolInit(&game->drops);
    PlayerReset(&game->player);
    game->player.x = 240.0f;
    game->player.y = 560.0f;
    game->player.previousX = 240.0f;
    game->player.previousY = 560.0f;

    PerfSpawnEnemies(game);
    PerfTopUpBullets(game);
}

void PerfUpdate(GameSession *game, float dt)
{
    if (!isfinite(dt) || dt <= 0) return;

    game->stats.seconds += dt;
    PlayerInput input = {0};
    PlayerUpdate(&game->player, &game->bullets, &game->stats, input, dt,
                 GAME_WIDTH, GAME_HEIGHT);
    EnemySystemUpdate(&game->enemies, &game->bullets, game->player.x, game->player.y,
                      dt, GAME_WIDTH, GAME_HEIGHT);
    BulletUpdateAll(&game->bullets, dt);
    DropUpdateAll(&game->drops, dt);

    CollisionResolve(&game->enemies, &game->bullets, &game->drops,
                     &game->player, &game->stats);

    EnemySystemEndFrame(&game->enemies, GAME_HEIGHT);
    BulletPoolEndFrame(&game->bullets, GAME_WIDTH, GAME_HEIGHT);
    DropPoolEndFrame(&game->drops, GAME_HEIGHT);

    /* 压力场景不判负：生命归零就原地恢复，继续跑满采样时长。 */
    if (game->player.lives <= 0) {
        game->player.lives = 3;
        game->player.fireLevel = 1;
        game->player.shield = 0;
        game->player.x = 240.0f;
        game->player.y = 560.0f;
        game->player.previousX = 240.0f;
        game->player.previousY = 560.0f;
        game->player.invincibleTime = 1.0f;
    }

    PerfSpawnEnemies(game);
    PerfTopUpBullets(game);
    game->state = LEVEL_RUNNING;
}

int PerfVisibleBullets(const BulletPool *pool)
{
    int count = 0;
    for (int i = 0; i < BULLET_CAP; i++) {
        const Bullet *bullet = &pool->items[i];
        if (!bullet->active || bullet->pending) continue;
        if (bullet->x + bullet->radius < 0 ||
            bullet->x - bullet->radius > GAME_WIDTH) continue;
        if (bullet->y + bullet->radius < 0 ||
            bullet->y - bullet->radius > GAME_HEIGHT) continue;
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
        if (sorted[i] > 0.016667f) slow++;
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
    int visible = PerfVisibleBullets(&game->bullets);
    DrawRectangle(8, 128, 464, 136, (Color){255, 255, 255, 235});
    DrawRectangleLines(8, 128, 464, 136, GRAY);
    DrawText("PERFORMANCE TEST  (F10 exit)", 16, 134, 18, DARKBLUE);
    DrawText(TextFormat("Visible bullets %d / target %d   Active %d",
                        visible, PERF_TARGET_BULLETS, game->bullets.count),
             16, 158, 16, DARKGRAY);

    if (stats->elapsed <= (float)PERF_WARMUP_SECONDS) {
        DrawText(TextFormat("Warm-up %.1f / %d s", stats->elapsed, PERF_WARMUP_SECONDS),
                 16, 180, 16, MAROON);
    } else if (!stats->finished) {
        DrawText(TextFormat("Sampling %.1f / %d s",
                            stats->elapsed - (float)PERF_WARMUP_SECONDS,
                            PERF_SAMPLE_SECONDS),
                 16, 180, 16, DARKGREEN);
    } else {
        DrawText("Done. Raw data saved to data/perf.csv", 16, 180, 16, DARKGREEN);
    }

    if (stats->finished) {
        DrawText(TextFormat("Avg FPS %.1f   P95 %.2f ms   Max %.2f ms",
                            stats->avgFps, stats->p95Ms, stats->maxMs),
                 16, 202, 15, DARKGRAY);
    } else {
        DrawText(TextFormat("Avg FPS %.1f   Max %.2f ms   P95 after 60 s",
                            stats->avgFps, stats->maxMs),
                 16, 202, 15, DARKGRAY);
    }
    DrawText(TextFormat("Over 16.67 ms %.1f%%   Visible min/max %d / %d",
                        stats->slowRatio,
                        stats->visibleMin < 0 ? 0 : stats->visibleMin,
                        stats->visibleMax),
             16, 224, 15, DARKGRAY);
    DrawText("Arrows move. Collisions stay active. No win/lose, no ranking.",
             16, 246, 12, GRAY);
}