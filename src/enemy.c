#include "enemy.h"
#include "pool.h"
#include "raylib.h"

#include <math.h>
#include <string.h>

/* B：四类敌机 + Boss，出场/移动/攻击/阶段与受击掉落。
   全部用 A 的池槽位；死亡只标 pending，由 C 在帧末统一 PoolEndFrame。 */

static const char *kindNames[5] = {
    "LINE", "SINE", "CHASE", "SHOOT", "BOSS"
};
static const int kindHp[5] = {1, 2, 3, 4, 120};
static const int kindPoints[5] = {100, 150, 220, 300, 5000};
static const float kindRadius[5] = {12, 14, 15, 17, 38};
static const DropKind kindDrops[5] = {
    DROP_FIRE, DROP_SHIELD, DROP_LIFE, DROP_BOMB, DROP_NONE
};
/* 六列波次用的默认速度；七列波次的第 7 列可逐波覆盖。 */
static const float kindSpeed[5] = {60.0f, 60.0f, 60.0f, 60.0f, 100.0f};

static float ClampFloat(float value, float minimum, float maximum)
{
    if (value < minimum) return minimum;
    if (value > maximum) return maximum;
    return value;
}

int EnemyKindFromName(const char *name, EnemyKind *kind)
{
    for (int i = 0; i < 5; i++) {
        if (strcmp(name, kindNames[i]) == 0) {
            *kind = (EnemyKind)i;
            return 1;
        }
    }
    return 0;
}

int EnemySpawn(Pools *pools, EnemyKind kind, float x, float y, float speed)
{
    int slot = PoolTakeEnemy(pools);
    if (slot == NO_SLOT || kind < ENEMY_LINE || kind > ENEMY_BOSS) return NO_SLOT;

    Enemy *e = &pools->enemies[slot];
    e->kind = kind;
    e->x = e->previousX = e->baseX = x;
    e->y = e->previousY = y;
    e->radius = kindRadius[kind];
    e->speed = speed > 0.0f ? ClampFloat(speed, 10.0f, 400.0f) : kindSpeed[kind];
    e->fireTimer = 0.8f;
    e->hp = e->maxHp = kindHp[kind];
    e->points = kindPoints[kind];
    e->drop = kindDrops[kind];
    e->age = 0.0f;
    e->moveTime = 0.0f;
    e->attackStep = 0;
    e->raging = 0;
    e->arrived = 0;
    return slot;
}

EnemyHit EnemyDamage(Enemy *e, int damage)
{
    EnemyHit result = {0};
    if (e == NULL || damage <= 0 || !e->active || e->pending) return result;

    e->hp = damage >= e->hp ? 0 : e->hp - damage;
    if (e->kind == ENEMY_BOSS && !e->raging && e->hp <= e->maxHp / 2) {
        e->raging = 1;
        if (e->fireTimer > 0.9f) e->fireTimer = 0.9f;
    }
    if (e->hp > 0) return result;

    /* B 自己标记死亡对象待回收；返回击杀标记、分值、掉落给 C。 */
    e->pending = 1;
    result.killed = 1;
    result.points = e->points;
    result.drop = e->drop;
    return result;
}

/* ---------- Boss 攻击：散射 + 瞄准，半血更多弹 ---------- */
static void BossAttack(Enemy *boss, Pools *pools, const Player *p)
{
    float speed = boss->raging ? 160.0f : 125.0f;
    float originY = boss->y + boss->radius + 6.0f;
    if (boss->attackStep % 2 == 0) {
        int count = boss->raging ? 11 : 7;
        float step = boss->raging ? 0.14f : 0.22f;
        for (int i = 0; i < count; i++) {
            float angle = (i - (count - 1) * 0.5f) * step;
            int slot = PoolTakeBullet(pools);
            if (slot == NO_SLOT) return;
            Bullet *b = &pools->bullets[slot];
            b->x = boss->x;
            b->y = originY;
            b->vx = sinf(angle) * speed;
            b->vy = cosf(angle) * speed;
            b->radius = 5.0f;
            b->side = SIDE_ENEMY;
        }
    } else if (p != NULL) {
        float dx = p->x - boss->x;
        float dy = p->y - originY;
        float length = sqrtf(dx * dx + dy * dy);
        if (length < 0.001f) { dx = 0.0f; dy = 1.0f; length = 1.0f; }
        dx /= length;
        dy /= length;
        int count = boss->raging ? 3 : 1;
        for (int i = 0; i < count; i++) {
            float angle = (i - (count - 1) * 0.5f) * 0.12f;
            float vx = dx * cosf(angle) - dy * sinf(angle);
            float vy = dx * sinf(angle) + dy * cosf(angle);
            int slot = PoolTakeBullet(pools);
            if (slot == NO_SLOT) return;
            Bullet *b = &pools->bullets[slot];
            b->x = boss->x;
            b->y = originY;
            b->vx = vx * speed;
            b->vy = vy * speed;
            b->radius = 5.0f;
            b->side = SIDE_ENEMY;
        }
    }
    boss->attackStep++;
}

static void UpdateBoss(Enemy *boss, Pools *pools, const Player *p, float dt)
{
    if (!boss->arrived) {
        boss->y += boss->speed * dt;
        if (boss->y < BOSS_HOLD_Y) return;
        boss->y = BOSS_HOLD_Y;
        boss->arrived = 1;
        boss->baseX = ClampFloat(boss->baseX, 115.0f, SCREEN_W - 115.0f);
    }
    boss->moveTime += dt;
    boss->x = boss->baseX + 65.0f * sinf(boss->moveTime * 0.7f);
    boss->fireTimer -= dt;
    if (boss->fireTimer <= 0.0f) {
        BossAttack(boss, pools, p);
        boss->fireTimer = boss->raging ? 0.9f : 1.5f;
    }
}

void EnemyUpdateAll(Pools *pools, const Player *p, float dt)
{
    for (int i = 0; i < ENEMY_CAP; i++) {
        Enemy *e = &pools->enemies[i];
        if (!e->active || e->pending) continue;

        e->previousX = e->x;
        e->previousY = e->y;
        e->age += dt;

        if (e->kind == ENEMY_BOSS) {
            UpdateBoss(e, pools, p, dt);
            continue;
        }

        e->y += e->speed * dt;
        switch (e->kind) {
            case ENEMY_LINE:
                break;
            case ENEMY_SINE:
                e->x = e->baseX + 50.0f * sinf(e->age * 3.0f);
                break;
            case ENEMY_CHASE:
                if (p != NULL) {
                    float vx = ClampFloat((p->x - e->x) * 2.0f, -80.0f, 80.0f);
                    e->x += vx * dt;
                }
                break;
            case ENEMY_SHOOT:
                if (e->y - e->radius >= 0.0f && e->y - e->radius <= SCREEN_H) {
                    e->fireTimer -= dt;
                    if (e->fireTimer <= 0.0f) {
                        int slot = PoolTakeBullet(pools);
                        if (slot != NO_SLOT) {
                            Bullet *b = &pools->bullets[slot];
                            b->x = e->x;
                            b->y = e->y + e->radius + 6.0f;
                            b->vx = 0.0f;
                            b->vy = 190.0f;
                            b->radius = 5.0f;
                            b->side = SIDE_ENEMY;
                        }
                        e->fireTimer = 1.2f;
                    }
                }
                break;
            default:
                break;
        }
        e->x = ClampFloat(e->x, e->radius, SCREEN_W - e->radius);
    }
}

void EnemyDrawAll(const Pools *pools)
{
    for (int i = 0; i < ENEMY_CAP; i++) {
        const Enemy *e = &pools->enemies[i];
        if (!e->active || e->pending) continue;

        Color color;
        switch (e->kind) {
            case ENEMY_LINE:  color = RED;       break;
            case ENEMY_SINE:  color = DARKGREEN; break;
            case ENEMY_CHASE: color = ORANGE;    break;
            case ENEMY_SHOOT: color = PURPLE;    break;
            case ENEMY_BOSS:  color = e->raging ? RED : VIOLET; break;
            default:          color = GRAY;      break;
        }

        switch (e->kind) {
            case ENEMY_LINE:
                DrawRectangle((int)e->x - 12, (int)e->y - 12, 24, 24, color);
                break;
            case ENEMY_SINE:
                DrawCircle((int)e->x, (int)e->y, (int)e->radius, color);
                break;
            case ENEMY_CHASE:
                DrawTriangle((Vector2){e->x, e->y + 15},
                             (Vector2){e->x + 15, e->y - 15},
                             (Vector2){e->x - 15, e->y - 15}, color);
                break;
            case ENEMY_SHOOT:
                DrawCircle((int)e->x, (int)e->y, (int)e->radius, color);
                DrawCircleLines((int)e->x, (int)e->y, (int)e->radius + 3, color);
                DrawRectangle((int)e->x - 4, (int)e->y + 10, 8, 14, color);
                break;
            case ENEMY_BOSS:
                DrawRectangle((int)e->x - 54, (int)e->y - 12, 108, 25, color);
                DrawCircle((int)e->x, (int)e->y, (int)e->radius, color);
                DrawCircle((int)e->x, (int)e->y, 17, DARKPURPLE);
                DrawCircle((int)e->x, (int)e->y, 8, GOLD);
                DrawRectangle((int)e->x - 5, (int)e->y + 22, 10, 22, color);
                break;
            default:
                break;
        }

        if (e->kind == ENEMY_BOSS) continue;
        int barWidth = (int)(e->radius * 2);
        int barX = (int)(e->x - e->radius);
        int barY = (int)(e->y - e->radius - 8);
        DrawRectangle(barX, barY, barWidth, 3, LIGHTGRAY);
        if (e->maxHp > 0) {
            DrawRectangle(barX, barY, barWidth * e->hp / e->maxHp, 3, color);
        }
    }
}

const Enemy *EnemyFindBoss(const Pools *pools)
{
    for (int i = 0; i < ENEMY_CAP; i++) {
        const Enemy *e = &pools->enemies[i];
        if (e->active && !e->pending && e->kind == ENEMY_BOSS) return e;
    }
    return NULL;
}
