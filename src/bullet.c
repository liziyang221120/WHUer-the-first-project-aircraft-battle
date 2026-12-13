#include "bullet.h"
#include "raylib.h"

/* A：移动两种阵营的子弹，飞出画面标 pending 待 C 帧末回收。
   遍历只看 active && !pending 的格。 */

void BulletUpdateAll(Pools *pools, float dt)
{
    for (int i = 0; i < BULLET_CAP; i++) {
        Bullet *b = &pools->bullets[i];
        if (!b->active || b->pending) continue;

        b->previousX = b->x;
        b->previousY = b->y;
        b->x += b->vx * dt;
        b->y += b->vy * dt;

        /* 完全飞出窗口才标待回收 */
        if (b->y + b->radius < 0.0f ||
            b->y - b->radius > SCREEN_H ||
            b->x + b->radius < 0.0f ||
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

        Color c = (b->side == SIDE_PLAYER) ? SKYBLUE : MAROON;
        DrawCircle((int)b->x, (int)b->y, (int)b->radius, c);
    }
}
