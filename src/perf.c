#include "perf.h"
#include "pool.h"
#include "player.h"
#include "bullet.h"
#include "enemy.h"
#include "collision.h"
#include "sprites.h"
#include "danmaku.h"
#include "ui_text.h"
#include "raylib.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* 压力场景：所有子弹都由场上的机体发射，不凭空生成。
   1 只 Boss + 6 只小恐龙从上方入场后悬停，按冷却轮流开火；
   场上子弹不足 PERF_TARGET_BULLETS 时才继续开火，使满屏弹量稳定在目标附近。
   玩家小鸡三级火力自动连发羽毛；不按方向键时自动左右巡航。
   碰撞照常检测，被撞掉的敌机从上方重新入场。 */

enum { SHOOTER_COUNT = 7 };

typedef struct {
    int slot;
    EnemyKind kind;
    float homeX, hoverY, cooldown;
    int volley;
} Shooter;

static Shooter shooters[SHOOTER_COUNT];
static float playerFireTimer;
static int featherCursor;
static float sceneTime;

#define PLAYER_Y 470.0f

static int CountActiveBullets(const Pools *pools)
{
    int count = 0;
    for (int i = 0; i < BULLET_CAP; i++) {
        if (pools->bullets[i].active) count++;
    }
    return count;
}

/* ---------------- 发射者 ---------------- */

static void SpawnShooter(GameSession *game, int i)
{
    Shooter *s = &shooters[i];
    int boss = s->kind == ENEMY_BOSS;
    float y = boss ? -60.0f : -30.0f - 20.0f * (float)(i % 3);
    s->slot = EnemySpawn(&game->pools, s->kind, s->homeX, y, boss ? 120.0f : 140.0f);
    if (s->slot == NO_SLOT) return;
    Enemy *e = &game->pools.enemies[s->slot];
    e->hp = e->maxHp = 1000000;          /* 打不完，保证整段采样都有发射者 */
    e->points = 0;
    e->drop = DROP_NONE;
    s->cooldown = 0.4f + 0.07f * (float)i;
    s->volley = 0;
}

static Enemy *ShooterEnemy(GameSession *game, const Shooter *s)
{
    if (s->slot == NO_SLOT) return NULL;
    Enemy *e = &game->pools.enemies[s->slot];
    if (!e->active || e->pending || e->kind != s->kind) return NULL;
    return e;
}

static void InitShooters(GameSession *game)
{
    shooters[0] = (Shooter){NO_SLOT, ENEMY_BOSS, 240.0f, 0.0f, 0.0f, 0};
    for (int i = 1; i < SHOOTER_COUNT; i++) {
        EnemyKind kind = (i % 2) ? ENEMY_SHOOT : ENEMY_LINE;   /* 不耐烦 / 开心小恐龙交替 */
        float hoverY = (i % 2) ? 262.0f : 300.0f;
        shooters[i] = (Shooter){NO_SLOT, kind, 45.0f + 78.0f * (float)(i - 1), hoverY, 0.0f, 0};
    }
    for (int i = 0; i < SHOOTER_COUNT; i++) SpawnShooter(game, i);
}

/* 小恐龙飞到悬停高度后停住并轻微上下浮动；Boss 自带入场与横移。 */
static void HoldShooters(GameSession *game)
{
    for (int i = 1; i < SHOOTER_COUNT; i++) {
        Enemy *e = ShooterEnemy(game, &shooters[i]);
        if (e && e->y >= shooters[i].hoverY) {
            e->y = shooters[i].hoverY + 5.0f * sinf(sceneTime * 2.0f + (float)i);
        }
    }
}

static int ShooterReady(const Shooter *s, const Enemy *e)
{
    if (s->kind == ENEMY_BOSS) return e->arrived;
    return e->y >= s->hoverY - 6.0f;
}

/* 可见弹不足这个数就让开心小恐龙补射，保证整段采样可见弹 >= 200。 */
enum { PERF_GATE_VISIBLE = 260 };

/* 开心小恐龙：一圈斑点蛋，轮流顺/逆时针弯曲，和 Boss 螺旋交织成花纹。
   Boss 与不耐烦小恐龙（SHOOT）走正式关卡同一套 enemy.c 弹幕，这里不额外开火。 */
static void ShooterVolley(GameSession *game, Shooter *s, const Enemy *e)
{
    int v = s->volley++;
    ShotStyle egg = {.speed = 120.0f, .turn = (v % 2) ? 45.0f : -45.0f,
                     .spin = 200.0f, .radius = 5.0f,
                     .spriteFirst = SPR_EGG_FIRST, .spriteCount = EGG_COUNT};
    DanmakuRing(&game->pools, e->x, e->y + e->radius, 10, (float)v * 0.31f, &egg);
}

static void ShootersFire(GameSession *game, float dt)
{
    for (int i = 0; i < SHOOTER_COUNT; i++) {
        Shooter *s = &shooters[i];
        Enemy *e = ShooterEnemy(game, s);
        if (e == NULL) { SpawnShooter(game, i); continue; }   /* 被撞掉：重新入场 */
        if (s->kind == ENEMY_BOSS) {
            /* 每 12 秒切换常态 / 狂暴，两套弹幕都纳入采样 */
            e->raging = ((int)(sceneTime / 12.0f)) % 2;
            continue;
        }
        if (s->kind != ENEMY_LINE || !ShooterReady(s, e)) continue;

        if (s->cooldown > 0.0f) s->cooldown -= dt;
        if (s->cooldown > 0.0f) continue;
        if (PerfVisibleBullets(&game->pools) >= PERF_GATE_VISIBLE) continue;
        ShooterVolley(game, s, e);
        s->cooldown = 0.55f;
    }
}

/* ---------------- 玩家 ---------------- */

static void PlayerAutoPilot(Player *p, float dt)
{
    if (p->lives <= 0) return;
    if (IsKeyDown(KEY_LEFT) || IsKeyDown(KEY_RIGHT) ||
        IsKeyDown(KEY_UP) || IsKeyDown(KEY_DOWN)) return;   /* 有按键时交给玩家操作 */
    float tx = 240.0f + 170.0f * sinf(sceneTime * 0.9f);
    float step = 220.0f * dt;
    float dx = tx - p->x, dy = PLAYER_Y - p->y;
    if (dx > step) dx = step;
    if (dx < -step) dx = -step;
    if (dy > step) dy = step;
    if (dy < -step) dy = -step;
    p->x += dx;
    p->y += dy;
}

static void PlayerFeather(GameSession *game, float vx, float vy, int rainbow)
{
    Player *p = &game->player;
    int slot = PoolTakeBullet(&game->pools);
    if (slot == NO_SLOT) return;
    Bullet *b = &game->pools.bullets[slot];
    b->x = b->previousX = p->x;
    b->y = b->previousY = p->y - p->radius - 5.0f;
    b->vx = vx;
    b->vy = vy;
    b->radius = 4.0f;
    b->side = SIDE_PLAYER;
    b->sprite = rainbow ? SPR_FEATHER_FIRST + FEATHER_COUNT - 1
                        : SPR_FEATHER_FIRST + (featherCursor++ % (FEATHER_COUNT - 1));
    game->stats.shots++;
}

static void PlayerAutoFire(GameSession *game, float dt)
{
    if (game->player.lives <= 0) return;
    playerFireTimer -= dt;
    if (playerFireTimer > 0.0f) return;
    PlayerFeather(game, -110.0f, -430.0f, 0);
    PlayerFeather(game,    0.0f, -450.0f, 1);
    PlayerFeather(game,  110.0f, -430.0f, 0);
    playerFireTimer = 0.1f;
}

/* ---------------- 场景接口 ---------------- */

void PerfReset(PerfStats *stats, GameSession *game)
{
    memset(stats, 0, sizeof *stats);
    stats->visibleMin = -1;
    sceneTime = 0.0f;
    playerFireTimer = 0.0f;
    featherCursor = 0;

    memset(game, 0, sizeof *game);
    game->levelIndex = 0;
    game->state = LEVEL_RUNNING;
    PoolInit(&game->pools);
    DropPoolInit(&game->drops);
    PlayerReset(&game->player);
    game->player.y = game->player.previousY = PLAYER_Y;
    game->player.fireLevel = 3;

    EnemySetHardMode(1);          /* 压力测试：满屏弹幕 */
    BulletSetEnemyTimeScale(1.0f); /* 清掉关卡里可能残留的时间缓流 */
    InitShooters(game);
}

void PerfUpdate(GameSession *game, float dt)
{
    if (!isfinite(dt) || dt <= 0.0f) return;

    sceneTime += dt;
    game->stats.seconds += dt;
    PlayerUpdate(&game->player, &game->pools, &game->stats, dt);
    PlayerAutoPilot(&game->player, dt);
    EnemyUpdateAll(&game->pools, &game->player, dt);
    HoldShooters(game);
    BulletUpdateAll(&game->pools, dt);
    DropUpdateAll(&game->drops, dt);

    CollisionResolve(&game->pools, &game->drops, &game->player, &game->stats);

    PoolEndFrame(&game->pools);
    DropPoolEndFrame(&game->drops);

    /* 压力场景不判负：生命归零原地复位，保证跑满采样。 */
    if (game->player.lives <= 0) {
        game->player.lives = 3;
        game->player.fireLevel = 3;
        game->player.shield = 0;
        game->player.x = game->player.previousX = 240.0f;
        game->player.y = game->player.previousY = PLAYER_Y;
        game->player.invincibleTime = 1.0f;
    }

    /* 回收之后再发射：新弹本帧就出现在炮口，看得出是谁打的 */
    PlayerAutoFire(game, dt);
    ShootersFire(game, dt);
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

    if (stats->workCount > 0) {
        int n = stats->workCount;
        float *w = (float *)malloc(sizeof(float) * (size_t)n);
        if (w != NULL) {
            float sum = 0.0f;
            for (int i = 0; i < n; i++) { w[i] = stats->work[i]; sum += w[i]; }
            qsort(w, (size_t)n, sizeof(float), CompareFloat);
            int p = (int)ceil(0.95 * (double)n) - 1;
            if (p < 0) p = 0;
            if (p >= n) p = n - 1;
            stats->workAvgMs = sum / (float)n * 1000.0f;
            stats->workP95Ms = w[p] * 1000.0f;
            stats->workMaxMs = w[n - 1] * 1000.0f;
            free(w);
        }
    }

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

void PerfRecordWork(PerfStats *stats, float workSeconds)
{
    if (stats->finished || stats->elapsed <= (float)PERF_WARMUP_SECONDS) return;
    if (stats->workCount < PERF_SAMPLE_CAP) stats->work[stats->workCount++] = workSeconds;
}

int PerfSaveCsv(const PerfStats *stats, const char *path)
{
    FILE *file = fopen(path, "w");
    if (file == NULL) return 0;
    fprintf(file, "# Plane Game performance test (all bullets fired by ships)\n");
    fprintf(file, "# frames %d, measured %.3f s\n", stats->count, stats->measuredSeconds);
    fprintf(file, "# avg_fps %.2f, p95_ms %.3f, max_ms %.3f, over_16_67_ratio %.2f%%\n",
            stats->avgFps, stats->p95Ms, stats->maxMs, stats->slowRatio);
    fprintf(file, "# visible_bullets min %d, max %d\n",
            stats->visibleMin < 0 ? 0 : stats->visibleMin, stats->visibleMax);
    fprintf(file, "# work_ms avg %.3f, p95 %.3f, max %.3f (update+draw, excluding vsync wait)\n",
            stats->workAvgMs, stats->workP95Ms, stats->workMaxMs);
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

/* 面板放在屏幕底部，不挡住上方的 Boss 和小恐龙。 */
void PerfDrawHud(const GameSession *game, const PerfStats *stats)
{
    const int top = SCREEN_H - 94;
    int visible = PerfVisibleBullets(&game->pools);
    DrawRectangle(8, top, 464, 88, (Color){255, 255, 255, 215});
    DrawRectangleLines(8, top, 464, 88, GRAY);
    UiDrawText("性能测试  （F10 返回主菜单）", 16, top + 4, 16, DARKBLUE);
    UiDrawText(TextFormat("可见子弹 %d / 目标 %d   活跃 %d",
                        visible, PERF_TARGET_BULLETS, CountActiveBullets(&game->pools)),
               16, top + 24, 14, DARKGRAY);

    if (stats->elapsed <= (float)PERF_WARMUP_SECONDS) {
        UiDrawText(TextFormat("预热中 %.1f / %d 秒", stats->elapsed, PERF_WARMUP_SECONDS),
                   16, top + 42, 14, MAROON);
    } else if (!stats->finished) {
        UiDrawText(TextFormat("采样中 %.1f / %d 秒",
                            stats->elapsed - (float)PERF_WARMUP_SECONDS,
                            PERF_SAMPLE_SECONDS), 16, top + 42, 14, DARKGREEN);
    } else {
        UiDrawText("采样完成，结果文件 data/perf.csv", 16, top + 42, 14, DARKGREEN);
    }

    if (stats->finished) {
        UiDrawText(TextFormat("平均帧率 %.1f   P95 %.2f毫秒   最慢 %.2f毫秒",
                            stats->avgFps, stats->p95Ms, stats->maxMs),
                   16, top + 58, 13, DARKGRAY);
    } else {
        UiDrawText(TextFormat("平均帧率 %.1f   最慢 %.2f毫秒   P95 采样后显示",
                            stats->avgFps, stats->maxMs), 16, top + 58, 13, DARKGRAY);
    }
    UiDrawText(TextFormat("超时帧 %.1f%%   可见子弹 最少 %d / 最多 %d",
                        stats->slowRatio,
                        stats->visibleMin < 0 ? 0 : stats->visibleMin,
                        stats->visibleMax), 16, top + 72, 13, DARKGRAY);
}
