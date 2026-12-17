#include "danmaku.h"
#include "pool.h"

#include <math.h>

#define DM_PI 3.14159265f

int DanmakuShot(Pools *pools, float x, float y, float angle,
                const ShotStyle *style, int colorIndex)
{
    int slot = PoolTakeBullet(pools);
    if (slot == NO_SLOT) return 0;
    Bullet *b = &pools->bullets[slot];
    b->x = b->previousX = x;
    b->y = b->previousY = y;
    b->vx = sinf(angle) * style->speed;
    b->vy = cosf(angle) * style->speed;
    b->radius = style->radius > 0.0f ? style->radius : 5.0f;
    b->side = SIDE_ENEMY;
    int n = style->spriteCount > 1 ? style->spriteCount : 1;
    int k = colorIndex % n;
    if (k < 0) k += n;
    b->sprite = style->spriteFirst + k;
    b->angle = 0.0f;
    b->spin = style->spin;
    b->age = 0.0f;
    b->turn = style->turn;
    b->accel = style->accel;
    b->waveAmp = style->waveAmp;
    b->waveFreq = style->waveFreq;
    return 1;
}

int DanmakuRing(Pools *pools, float x, float y, int count, float phase,
                const ShotStyle *style)
{
    int fired = 0;
    if (count <= 0) return 0;
    float step = 2.0f * DM_PI / (float)count;
    for (int i = 0; i < count; i++) {
        if (!DanmakuShot(pools, x, y, phase + step * (float)i, style, i)) break;
        fired++;
    }
    return fired;
}

int DanmakuFan(Pools *pools, float x, float y, int count, float center,
               float spread, const ShotStyle *style)
{
    int fired = 0;
    if (count <= 0) return 0;
    float step = count > 1 ? spread / (float)(count - 1) : 0.0f;
    float start = center - spread * 0.5f * (count > 1 ? 1.0f : 0.0f);
    for (int i = 0; i < count; i++) {
        if (!DanmakuShot(pools, x, y, start + step * (float)i, style, i)) break;
        fired++;
    }
    return fired;
}

int DanmakuFlower(Pools *pools, float x, float y, int count, float phase,
                  const ShotStyle *style)
{
    ShotStyle cw = *style, ccw = *style;
    cw.turn = fabsf(style->turn);
    ccw.turn = -fabsf(style->turn);
    ccw.spin = -style->spin;
    float half = DM_PI / (float)(count > 0 ? count : 1);
    int fired = DanmakuRing(pools, x, y, count, phase, &cw);
    fired += DanmakuRing(pools, x, y, count, phase + half, &ccw);
    return fired;
}

float DanmakuAimAngle(float x, float y, float tx, float ty)
{
    float dx = tx - x, dy = ty - y;
    if (dx * dx + dy * dy < 0.0001f) return 0.0f;
    return atan2f(dx, dy);
}
