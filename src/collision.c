#include "collision.h"

#include <math.h>

/* 用相对运动线段做圆与圆的连续检测，避免高速子弹穿过敌机。
   返回 1 表示线段相交，*hitTime 给出 [0,1] 区间内的第一次接触时刻。 */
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
    if (c <= 0) {
        *hitTime = 0;
        return 1;
    }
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

/* 第一类：玩家弹撞敌机。
   每颗弹只处理最近的一次命中，命中后标待回收并结束本弹的敌机循环。
   只有 EnemyDamage 返回击杀时才加分、按敌机坐标放掉落；Boss 死亡置击败标记。 */
static void ResolvePlayerBullets(EnemySystem *enemies, BulletPool *bullets,
                                 DropPool *drops, CombatStats *stats)
{
    for (int i = 0; i < BULLET_CAP; i++) {
        Bullet *bullet = &bullets->items[i];
        if (!bullet->active || bullet->pending || bullet->side != SIDE_PLAYER) continue;

        int nearest = -1;
        float nearestTime = 2.0f;
        for (int j = 0; j < ENEMY_CAP; j++) {
            Enemy *enemy = &enemies->enemies[j];
            if (!enemy->active || enemy->pending) continue;
            float time;
            if (SweptCircles(bullet->previousX, bullet->previousY, bullet->x, bullet->y,
                             bullet->radius, enemy->previousX, enemy->previousY,
                             enemy->x, enemy->y, enemy->radius, &time) &&
                time < nearestTime) {
                nearest = j;
                nearestTime = time;
            }
        }
        if (nearest == -1) continue;

        BulletMarkRemove(bullets, i);
        stats->hits++;                       /* 命中就计数，不要求击杀 */
        EnemyHit hit = EnemyDamage(enemies, nearest, 1);
        if (hit.killed) {
            stats->kills++;
            stats->score += hit.points;
            if (hit.bossKilled) stats->bossDefeated = 1;
            DropSpawn(drops, hit.drop, hit.x, hit.y);
        }
    }
}

/* 第二类：敌机撞玩家。
   PlayerTryHit 返回 1 才算有效受击；普通敌机待回收，Boss 保留在场。
   撞机不给分、不掉落。 */
static void ResolveEnemyRam(EnemySystem *enemies, Player *player)
{
    float time;
    for (int i = 0; i < ENEMY_CAP; i++) {
        Enemy *enemy = &enemies->enemies[i];
        if (!enemy->active || enemy->pending) continue;
        if (SweptCircles(enemy->previousX, enemy->previousY, enemy->x, enemy->y,
                         enemy->radius, player->previousX, player->previousY,
                         player->x, player->y, player->radius, &time) &&
            PlayerTryHit(player)) {
            EnemyMarkRemove(enemies, i);     /* 内部对 Boss 不做处理 */
        }
    }
}

/* 第三类：敌弹撞玩家。
   只查 SIDE_ENEMY 的有效弹；命中即待回收并交给 PlayerTryHit。
   无敌时间由 A 的模块判定，所以同帧多颗弹只消耗一次盾或一条命。 */
static void ResolveEnemyBullets(BulletPool *bullets, Player *player)
{
    float time;
    for (int i = 0; i < BULLET_CAP; i++) {
        Bullet *bullet = &bullets->items[i];
        if (!bullet->active || bullet->pending || bullet->side != SIDE_ENEMY) continue;
        if (SweptCircles(bullet->previousX, bullet->previousY, bullet->x, bullet->y,
                         bullet->radius, player->previousX, player->previousY,
                         player->x, player->y, player->radius, &time)) {
            BulletMarkRemove(bullets, i);
            PlayerTryHit(player);
        }
    }
}

/* 拾取：三类伤害碰撞之后，玩家仍有生命才检查。
   先清道具槽再应用效果，保证同一个道具只生效一次。 */
static void ResolvePickups(DropPool *drops, BulletPool *bullets,
                           Player *player, CombatStats *stats)
{
    if (player->lives <= 0) return;
    for (int i = 0; i < DROP_CAP; i++) {
        Drop *drop = &drops->items[i];
        if (!drop->active || drop->pending) continue;
        float time;
        if (SweptCircles(drop->previousX, drop->previousY, drop->x, drop->y,
                         drop->radius, player->previousX, player->previousY,
                         player->x, player->y, player->radius, &time)) {
            drop->pending = 1;
            PlayerApplyDrop(player, bullets, drop->kind);
            stats->lastDrop = drop->kind;
            stats->pickupNoticeTime = 2.0f;
        }
    }
}

void CollisionResolve(EnemySystem *enemies, BulletPool *bullets,
                      DropPool *drops, Player *player, CombatStats *stats)
{
    ResolvePlayerBullets(enemies, bullets, drops, stats);
    ResolveEnemyRam(enemies, player);
    ResolveEnemyBullets(bullets, player);
    ResolvePickups(drops, bullets, player, stats);
}