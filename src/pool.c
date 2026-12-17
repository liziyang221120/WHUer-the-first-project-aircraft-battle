#include "pool.h"

/* A 的对象池：空闲链表，512 弹 / 128 敌。
   取槽返回有效下标或 NO_SLOT；调用方取到后才填业务字段，
   不整格覆盖 active / pending / nextFree 三个池字段。 */

void PoolInit(Pools *pools)
{
    for (int i = 0; i < BULLET_CAP; i++) {
        Bullet *b = &pools->bullets[i];
        b->active = 0;
        b->pending = 0;
        b->nextFree = (i + 1 < BULLET_CAP) ? i + 1 : NO_SLOT;
        b->x = b->y = b->vx = b->vy = b->radius = 0.0f;
        b->previousX = b->previousY = 0.0f;
        b->side = SIDE_PLAYER;
        b->sprite = -1;
        b->angle = b->spin = 0.0f;
        b->age = b->turn = b->accel = b->waveAmp = b->waveFreq = 0.0f;
        b->grazed = 0;
    }
    pools->bulletFreeHead = 0;

    for (int i = 0; i < ENEMY_CAP; i++) {
        Enemy *e = &pools->enemies[i];
        e->active = 0;
        e->pending = 0;
        e->nextFree = (i + 1 < ENEMY_CAP) ? i + 1 : NO_SLOT;
        e->x = e->y = e->baseX = e->radius = e->speed = e->age = e->fireTimer = 0.0f;
        e->previousX = e->previousY = e->moveTime = 0.0f;
        e->kind = ENEMY_LINE;
        e->drop = DROP_NONE;
        e->hp = e->maxHp = e->points = e->attackStep = e->raging = 0;
        e->arrived = 0;
    }
    pools->enemyFreeHead = 0;
}

int PoolTakeBullet(Pools *pools)
{
    int slot = pools->bulletFreeHead;
    if (slot == NO_SLOT) return NO_SLOT;

    Bullet *b = &pools->bullets[slot];
    pools->bulletFreeHead = b->nextFree;
    b->x = b->y = b->vx = b->vy = b->radius = 0.0f;
    b->previousX = b->previousY = 0.0f;
    b->side = SIDE_PLAYER;
    b->sprite = -1;
    b->angle = b->spin = 0.0f;
    b->age = b->turn = b->accel = b->waveAmp = b->waveFreq = 0.0f;
    b->grazed = 0;
    b->active = 1;
    b->pending = 0;
    return slot;
}

int PoolTakeEnemy(Pools *pools)
{
    int slot = pools->enemyFreeHead;
    if (slot == NO_SLOT) return NO_SLOT;

    Enemy *e = &pools->enemies[slot];
    pools->enemyFreeHead = e->nextFree;
    e->x = e->y = e->baseX = e->radius = e->speed = e->age = e->fireTimer = 0.0f;
    e->previousX = e->previousY = e->moveTime = 0.0f;
    e->kind = ENEMY_LINE;
    e->drop = DROP_NONE;
    e->hp = e->maxHp = e->points = e->attackStep = e->raging = 0;
    e->arrived = 0;
    e->active = 1;
    e->pending = 0;
    return slot;
}

void PoolEndFrame(Pools *pools)
{
    for (int i = 0; i < BULLET_CAP; i++) {
        Bullet *b = &pools->bullets[i];
        if (b->active && b->pending) {
            b->active = 0;
            b->pending = 0;
            b->nextFree = pools->bulletFreeHead;
            pools->bulletFreeHead = i;
        }
    }
    for (int i = 0; i < ENEMY_CAP; i++) {
        Enemy *e = &pools->enemies[i];
        if (e->active && e->pending) {
            e->active = 0;
            e->pending = 0;
            e->nextFree = pools->enemyFreeHead;
            pools->enemyFreeHead = i;
        }
    }
}

void PoolClearEnemyBullets(Pools *pools)
{
    /* 炸弹：循环只标记有效的 SIDE_ENEMY 子弹待回收，玩家弹与敌机保留。 */
    for (int i = 0; i < BULLET_CAP; i++) {
        Bullet *b = &pools->bullets[i];
        if (b->active && !b->pending && b->side == SIDE_ENEMY) {
            b->pending = 1;
        }
    }
}

int PoolCountBullets(const Pools *pools, Side side)
{
    int count = 0;
    for (int i = 0; i < BULLET_CAP; i++) {
        const Bullet *b = &pools->bullets[i];
        if (b->active && !b->pending && b->side == side) count++;
    }
    return count;
}

int PoolCountEnemies(const Pools *pools)
{
    int count = 0;
    for (int i = 0; i < ENEMY_CAP; i++) {
        const Enemy *e = &pools->enemies[i];
        if (e->active && !e->pending) count++;
    }
    return count;
}
