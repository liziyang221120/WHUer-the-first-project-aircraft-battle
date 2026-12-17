#include "collision.h"
#include "player.h"
#include "enemy.h"
#include "raylib.h"

#include <math.h>

/* 用相对运动线段做圆与圆连续检测，避免高速子弹穿过目标。
   命中返回 1，*hitTime 为 [0,1] 内首次接触时刻。 */
static int SweptCircles(float ax0, float ay0, float ax1, float ay1, float ar,
                        float bx0, float by0, float bx1, float by1, float br,
                        float *hitTime)
{
    float x = ax0 - bx0;
    float y = ay0 - by0;
    float dx = (ax1 - ax0) - (bx1 - bx0);
    float dy = (ay1 - ay0) - (by1 - by0);
    float radius = ar + br;
    float c = x * x + y * y - radius * radius;
    if (c <= 0) { *hitTime = 0; return 1; }
    float a = dx * dx + dy * dy;
    if (a <= 0.000001f) return 0;
    float b = x * dx + y * dy;
    float discriminant = b * b - a * c;
    if (discriminant < 0) return 0;
    float t = (-b - sqrtf(discriminant)) / a;
    if (t < 0 || t > 1) return 0;
    *hitTime = t;
    return 1;
}

/* ---------------- 均匀网格：加速玩家弹 x 敌机 ----------------
   每帧把敌机按"扫掠包围盒"挂进所覆盖的格子；子弹只查询自身扫掠包围盒
   覆盖的格子。复杂度从 O(弹 x 敌) 降到约 O(弹 + 敌)。
   画面外的物体夹到边缘格，保证不会漏检。 */

enum {
    GRID_CELL = 48,
    GRID_COLS = (SCREEN_W + GRID_CELL - 1) / GRID_CELL,
    GRID_ROWS = (SCREEN_H + GRID_CELL - 1) / GRID_CELL,
    GRID_ENTRY_CAP = ENEMY_CAP * 16
};

typedef struct {
    int head[GRID_COLS * GRID_ROWS];
    int next[GRID_ENTRY_CAP];
    short enemy[GRID_ENTRY_CAP];
    int count;
    int overflow;
} EnemyGrid;

static EnemyGrid grid;
static int seenStamp[ENEMY_CAP];
static int stampCounter;

static int ClampInt(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

static void CellRange(float minX, float minY, float maxX, float maxY,
                      int *c0, int *r0, int *c1, int *r1)
{
    *c0 = ClampInt((int)floorf(minX / GRID_CELL), 0, GRID_COLS - 1);
    *c1 = ClampInt((int)floorf(maxX / GRID_CELL), 0, GRID_COLS - 1);
    *r0 = ClampInt((int)floorf(minY / GRID_CELL), 0, GRID_ROWS - 1);
    *r1 = ClampInt((int)floorf(maxY / GRID_CELL), 0, GRID_ROWS - 1);
}

static void GridBuild(const Pools *pools)
{
    for (int i = 0; i < GRID_COLS * GRID_ROWS; i++) grid.head[i] = NO_SLOT;
    grid.count = 0;
    grid.overflow = 0;

    for (int j = 0; j < ENEMY_CAP; j++) {
        const Enemy *e = &pools->enemies[j];
        if (!e->active || e->pending) continue;
        float r = e->radius;
        int c0, r0, c1, r1;
        CellRange(fminf(e->previousX, e->x) - r, fminf(e->previousY, e->y) - r,
                  fmaxf(e->previousX, e->x) + r, fmaxf(e->previousY, e->y) + r,
                  &c0, &r0, &c1, &r1);
        for (int row = r0; row <= r1; row++) {
            for (int col = c0; col <= c1; col++) {
                if (grid.count >= GRID_ENTRY_CAP) { grid.overflow = 1; return; }
                int cell = row * GRID_COLS + col;
                int k = grid.count++;
                grid.enemy[k] = (short)j;
                grid.next[k] = grid.head[cell];
                grid.head[cell] = k;
            }
        }
    }
}

static void TestEnemy(const Bullet *bullet, Pools *pools, int j,
                      int *nearest, float *nearestTime)
{
    Enemy *enemy = &pools->enemies[j];
    if (!enemy->active || enemy->pending) return;
    float time;
    if (SweptCircles(bullet->previousX, bullet->previousY,
                     bullet->x, bullet->y, bullet->radius,
                     enemy->previousX, enemy->previousY,
                     enemy->x, enemy->y, enemy->radius, &time) &&
        time < *nearestTime) {
        *nearest = j;
        *nearestTime = time;
    }
}

/* 玩家弹撞敌机：每颗弹至多命中一次；命中即计数，只有 EnemyDamage
   返回击杀才加分、按敌机坐标放道具；Boss 被击败置标记。 */
static void ResolvePlayerBullets(Pools *pools, DropPool *drops, Stats *stats)
{
    GridBuild(pools);

    for (int i = 0; i < BULLET_CAP; i++) {
        Bullet *bullet = &pools->bullets[i];
        if (!bullet->active || bullet->pending || bullet->side != SIDE_PLAYER) continue;

        int nearest = NO_SLOT;
        float nearestTime = 2.0f;
        if (grid.overflow) {
            for (int j = 0; j < ENEMY_CAP; j++) TestEnemy(bullet, pools, j, &nearest, &nearestTime);
        } else {
            float r = bullet->radius;
            int c0, r0, c1, r1;
            CellRange(fminf(bullet->previousX, bullet->x) - r, fminf(bullet->previousY, bullet->y) - r,
                      fmaxf(bullet->previousX, bullet->x) + r, fmaxf(bullet->previousY, bullet->y) + r,
                      &c0, &r0, &c1, &r1);
            int stamp = ++stampCounter;
            if (stamp == 0x7fffffff) {           /* 极长时间运行后的计数回绕 */
                for (int k = 0; k < ENEMY_CAP; k++) seenStamp[k] = 0;
                stampCounter = stamp = 1;
            }
            for (int row = r0; row <= r1; row++) {
                for (int col = c0; col <= c1; col++) {
                    for (int k = grid.head[row * GRID_COLS + col]; k != NO_SLOT; k = grid.next[k]) {
                        int j = grid.enemy[k];
                        if (seenStamp[j] == stamp) continue;
                        seenStamp[j] = stamp;
                        TestEnemy(bullet, pools, j, &nearest, &nearestTime);
                    }
                }
            }
        }
        if (nearest == NO_SLOT) continue;

        bullet->pending = 1;
        stats->hits++;                       /* 命中就计数，不要求击杀 */

        Enemy *target = &pools->enemies[nearest];
        int wasBoss = target->kind == ENEMY_BOSS;
        EnemyHit hit = EnemyDamage(target, 1);
        if (hit.killed) {
            stats->kills++;
            /* 连击倍率：每层 +0.1，最高 x3.0 */
            int layers = stats->combo < 20 ? stats->combo : 20;
            stats->score += (int)((float)hit.points * (1.0f + 0.1f * (float)layers));
            stats->combo++;
            if (stats->combo > stats->maxCombo) stats->maxCombo = stats->combo;
            stats->comboTimer = 2.5f;
            if (wasBoss) stats->bossDefeated = 1;
            /* Boss 召唤的小怪 drop 被设为 DROP_NONE，以此区分 */
            int summoned = !wasBoss && hit.drop == DROP_NONE;
            /* 普通道具（火/盾/炸/命）：10% 概率；召唤小怪不掉 */
            if (!summoned && GetRandomValue(1, 100) <= 10) {
                DropSpawn(drops, hit.drop, target->x, target->y);
            }
            /* 限时技能：普通敌机 5%，召唤小怪 30%，Boss 不掉；放在旁边避免和普通道具重叠 */
            int skillChance = summoned ? 30 : 5;
            if (!wasBoss && GetRandomValue(1, 100) <= skillChance) {
                DropSpawn(drops, (DropKind)(DROP_RAPID + GetRandomValue(0, SKILL_COUNT - 1)),
                          target->x + 16.0f, target->y - 6.0f);
            }
        }
    }
}

/* 敌机撞玩家：PlayerTryHit 返回 1 才算有效受击；普通敌机待回收，Boss 保留。
   撞机不给分、不掉落。 */
static void ResolveEnemyRam(Pools *pools, Player *player, Stats *stats)
{
    float time;
    for (int i = 0; i < ENEMY_CAP; i++) {
        Enemy *enemy = &pools->enemies[i];
        if (!enemy->active || enemy->pending) continue;
        if (SweptCircles(enemy->previousX, enemy->previousY, enemy->x, enemy->y,
                         enemy->radius,
                         player->previousX, player->previousY, player->x, player->y,
                         player->radius, &time) &&
            PlayerTryHit(player)) {
            stats->combo = 0;                /* 中弹断连 */
            if (enemy->kind != ENEMY_BOSS) enemy->pending = 1;
        }
    }
}

/* 敌弹撞玩家：无敌时间由 A 判定，同帧多颗弹只消耗一次盾或一条命。
   先用扫掠包围盒快速排除远处子弹，再做精确连续检测。 */
#define GRAZE_MARGIN 14.0f   /* 擦弹判定：判定点外再放宽这么多像素 */

static void ResolveEnemyBullets(Pools *pools, Player *player, Stats *stats)
{
    float m = player->radius + GRAZE_MARGIN;
    float pMinX = fminf(player->previousX, player->x) - m;
    float pMaxX = fmaxf(player->previousX, player->x) + m;
    float pMinY = fminf(player->previousY, player->y) - m;
    float pMaxY = fmaxf(player->previousY, player->y) + m;
    float time;
    for (int i = 0; i < BULLET_CAP; i++) {
        Bullet *bullet = &pools->bullets[i];
        if (!bullet->active || bullet->pending || bullet->side != SIDE_ENEMY) continue;
        float r = bullet->radius;
        if (fmaxf(bullet->previousX, bullet->x) + r < pMinX ||
            fminf(bullet->previousX, bullet->x) - r > pMaxX ||
            fmaxf(bullet->previousY, bullet->y) + r < pMinY ||
            fminf(bullet->previousY, bullet->y) - r > pMaxY) continue;
        if (SweptCircles(bullet->previousX, bullet->previousY,
                         bullet->x, bullet->y, bullet->radius,
                         player->previousX, player->previousY,
                         player->x, player->y, player->radius, &time)) {
            bullet->pending = 1;
            if (PlayerTryHit(player)) stats->combo = 0;
        } else if (!bullet->grazed && player->lives > 0) {
            /* 擦弹：贴身飞过而未命中，每颗弹只计一次 */
            float dx = bullet->x - player->x, dy = bullet->y - player->y;
            float gr = player->radius + r + GRAZE_MARGIN;
            if (dx * dx + dy * dy < gr * gr) {
                bullet->grazed = 1;
                stats->grazes++;
                stats->score += 10;
            }
        }
    }
}

/* 拾取：三种伤害之后、玩家仍有生命才检查。先清道具槽再应用效果。
   炸弹在拾取瞬间清掉仍在场的敌弹（PoolClearEnemyBullets）。 */
static void ResolvePickups(DropPool *drops, Pools *pools,
                           Player *player, Stats *stats)
{
    if (player->lives <= 0) return;
    float time;
    for (int i = 0; i < DROP_CAP; i++) {
        Drop *drop = &drops->items[i];
        if (!drop->active || drop->pending) continue;
        if (SweptCircles(drop->previousX, drop->previousY, drop->x, drop->y,
                         drop->radius,
                         player->previousX, player->previousY,
                         player->x, player->y, player->radius, &time)) {
            drop->pending = 1;
            PlayerApplyDrop(player, pools, drop->kind);
            stats->lastDrop = drop->kind;
            stats->pickupNoticeTime = 2.0f;
        }
    }
}

void CollisionResolve(Pools *pools, DropPool *drops,
                      Player *player, Stats *stats)
{
    ResolvePlayerBullets(pools, drops, stats);
    ResolveEnemyRam(pools, player, stats);
    ResolveEnemyBullets(pools, player, stats);
    ResolvePickups(drops, pools, player, stats);
}
