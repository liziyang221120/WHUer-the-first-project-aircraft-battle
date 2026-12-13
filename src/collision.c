#include "collision.h"
#include "player.h"
#include "enemy.h"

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

/* 玩家弹撞敌机：每颗弹至多命中一次；命中即计数，只有 EnemyDamage
   返回击杀才加分、按敌机坐标放道具；Boss 被击败置标记。 */
static void ResolvePlayerBullets(Pools *pools, DropPool *drops, Stats *stats)
{
    for (int i = 0; i < BULLET_CAP; i++) {
        Bullet *bullet = &pools->bullets[i];
        if (!bullet->active || bullet->pending || bullet->side != SIDE_PLAYER) continue;

        int nearest = NO_SLOT;
        float nearestTime = 2.0f;
        for (int j = 0; j < ENEMY_CAP; j++) {
            Enemy *enemy = &pools->enemies[j];
            if (!enemy->active || enemy->pending) continue;
            float time;
            if (SweptCircles(bullet->previousX, bullet->previousY,
                             bullet->x, bullet->y, bullet->radius,
                             enemy->previousX, enemy->previousY,
                             enemy->x, enemy->y, enemy->radius, &time) &&
                time < nearestTime) {
                nearest = j;
                nearestTime = time;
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
            stats->score += hit.points;
            if (wasBoss) stats->bossDefeated = 1;
            DropSpawn(drops, hit.drop, target->x, target->y);
        }
    }
}

/* 敌机撞玩家：PlayerTryHit 返回 1 才算有效受击；普通敌机待回收，Boss 保留。
   撞机不给分、不掉落。 */
static void ResolveEnemyRam(Pools *pools, Player *player)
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
            if (enemy->kind != ENEMY_BOSS) enemy->pending = 1;
        }
    }
}

/* 敌弹撞玩家：无敌时间由 A 判定，同帧多颗弹只消耗一次盾或一条命。 */
static void ResolveEnemyBullets(Pools *pools, Player *player)
{
    float time;
    for (int i = 0; i < BULLET_CAP; i++) {
        Bullet *bullet = &pools->bullets[i];
        if (!bullet->active || bullet->pending || bullet->side != SIDE_ENEMY) continue;
        if (SweptCircles(bullet->previousX, bullet->previousY,
                         bullet->x, bullet->y, bullet->radius,
                         player->previousX, player->previousY,
                         player->x, player->y, player->radius, &time)) {
            bullet->pending = 1;
            PlayerTryHit(player);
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
    ResolveEnemyRam(pools, player);
    ResolveEnemyBullets(pools, player);
    ResolvePickups(drops, pools, player, stats);
}
