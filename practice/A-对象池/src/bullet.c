#include "bullet.h"
#include "raylib.h"

void BulletUpdateAll(Pools *pools, float dt)
{
    for (int i = 0; i < BULLET_CAP; i++) {
        Bullet *b = &pools->bullets[i];
        if (!b->active || b->pending) continue;

        b->x += b->vx * dt;
        b->y += b->vy * dt;

        if (b->y + b->radius < 0 ||
            b->y - b->radius > SCREEN_H ||
            b->x + b->radius < 0 ||
            b->x - b->radius > SCREEN_W) {
            b->pending = 1;
        }
    }
}

void BulletDrawAll(const Pools *pools)
{
    for (int i = 0; i < BULLET_CAP; i++) {
        const Bullet *b = &pools->bullets[i];
        if (!b->active || b->pending) continue;

        Color c = (b->side == SIDE_PLAYER) ? SKYBLUE : RED;
        DrawCircle((int)b->x, (int)b->y, b->radius, c);
    }
}
