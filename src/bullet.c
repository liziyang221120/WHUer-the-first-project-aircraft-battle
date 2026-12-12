#include "bullet.h"
#include "raylib.h"

void BulletPoolInit(BulletPool *pool)
{
    *pool = (BulletPool){0};
    for (int i = 0; i < BULLET_CAP; i++) {
        pool->items[i].nextFree = i + 1;
    }
    pool->items[BULLET_CAP - 1].nextFree = -1;
}

int BulletSpawn(BulletPool *pool, BulletSide side, float x, float y,
                float vx, float vy, float radius)
{
    int index = pool->freeHead;
    if (index == -1) return -1;

    Bullet *bullet = &pool->items[index];
    pool->freeHead = bullet->nextFree;
    *bullet = (Bullet){
        .active = 1, .nextFree = -1, .side = side,
        .x = x, .y = y, .previousX = x, .previousY = y,
        .vx = vx, .vy = vy, .radius = radius
    };
    pool->count++;
    return index;
}

void BulletMarkRemove(BulletPool *pool, int index)
{
    if (index >= 0 && index < BULLET_CAP && pool->items[index].active) {
        pool->items[index].pending = 1;
    }
}

void BulletClearEnemy(BulletPool *pool)
{
    for (int i = 0; i < BULLET_CAP; i++) {
        if (pool->items[i].active && pool->items[i].side == SIDE_ENEMY) {
            pool->items[i].pending = 1;
        }
    }
}

void BulletUpdateAll(BulletPool *pool, float dt)
{
    for (int i = 0; i < BULLET_CAP; i++) {
        Bullet *bullet = &pool->items[i];
        if (!bullet->active || bullet->pending) continue;
        bullet->previousX = bullet->x;
        bullet->previousY = bullet->y;
        bullet->x += bullet->vx * dt;
        bullet->y += bullet->vy * dt;
    }
}

/* Return slots after collision handling, including bullets that just left. */
void BulletPoolEndFrame(BulletPool *pool, int screenWidth, int screenHeight)
{
    for (int i = 0; i < BULLET_CAP; i++) {
        Bullet *bullet = &pool->items[i];
        if (!bullet->active) continue;
        int outside = bullet->x + bullet->radius < 0 ||
                      bullet->x - bullet->radius > screenWidth ||
                      bullet->y + bullet->radius < 0 ||
                      bullet->y - bullet->radius > screenHeight;
        if (bullet->pending || outside) {
            bullet->active = 0;
            bullet->pending = 0;
            bullet->nextFree = pool->freeHead;
            pool->freeHead = i;
            pool->count--;
        }
    }
}

int BulletCount(const BulletPool *pool, BulletSide side)
{
    int count = 0;
    for (int i = 0; i < BULLET_CAP; i++) {
        const Bullet *bullet = &pool->items[i];
        if (bullet->active && !bullet->pending && bullet->side == side) count++;
    }
    return count;
}

void BulletDrawAll(const BulletPool *pool)
{
    for (int i = 0; i < BULLET_CAP; i++) {
        const Bullet *bullet = &pool->items[i];
        if (!bullet->active || bullet->pending) continue;
        Color color = bullet->side == SIDE_PLAYER ? SKYBLUE : MAROON;
        DrawCircleV((Vector2){bullet->x, bullet->y}, bullet->radius, color);
    }
}
