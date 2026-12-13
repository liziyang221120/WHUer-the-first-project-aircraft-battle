#include "pool.h"

void PoolInit(Pools *pools)
{
    for (int i = 0; i < BULLET_CAP; i++) {
        pools->bullets[i].active = 0;
        pools->bullets[i].pending = 0;
        pools->bullets[i].nextFree = (i + 1 < BULLET_CAP) ? i + 1 : NO_SLOT;
    }
    pools->bulletFreeHead = 0;

    for (int i = 0; i < ENEMY_CAP; i++) {
        pools->enemies[i].active = 0;
        pools->enemies[i].pending = 0;
        pools->enemies[i].nextFree = (i + 1 < ENEMY_CAP) ? i + 1 : NO_SLOT;
    }
    pools->enemyFreeHead = 0;
}

int PoolTakeBullet(Pools *pools)
{
    int slot = pools->bulletFreeHead;   
    if (slot == NO_SLOT) return NO_SLOT; 

    pools->bulletFreeHead = pools->bullets[slot].nextFree;  
    Bullet *b = &pools->bullets[slot];
    b->x = b->y = b->vx = b->vy = b->radius = 0.0f;
    b->side = SIDE_PLAYER;
    b->active = 1;      
    b->pending = 0;
    return slot;
}

int PoolTakeEnemy(Pools *pools)
{
    int slot = pools->enemyFreeHead;
    if (slot == NO_SLOT) return NO_SLOT;

    pools->enemyFreeHead = pools->enemies[slot].nextFree;
    Enemy *e = &pools->enemies[slot];
    e->x = e->y = e->baseX = e->radius = e->speed = e->age = e->fireTimer = 0.0f;
    e->kind = ENEMY_LINE;
    e->drop = DROP_NONE;
    e->hp = e->maxHp = e->points = e->attackStep = e->raging = 0;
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
