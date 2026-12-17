#include "bullet.h"
#include "sprites.h"
#include "raylib.h"

#include <math.h>

/* A：移动两种阵营的子弹，飞出画面标 pending 待 C 帧末回收。
   遍历只看 active && !pending 的格。
   绘制：全部子弹取自同一张图集纹理，在一段预乘混合里连续绘制，
   raylib 自动合批，200+ 颗子弹只需极少的 draw call。 */

#define BULLET_TURN_TIME 1.6f    /* 弯曲只持续这么久，之后直线飞出，避免原地绕圈 */
#define BULLET_MAX_AGE 12.0f     /* 兜底：超龄子弹回收 */

/* 弹幕轨迹：转向（含蛇形摆动）+ 沿速度方向加减速。 */
static void BulletSteer(Bullet *b, float dt)
{
    float turn = b->age < BULLET_TURN_TIME ? b->turn : 0.0f;
    if (b->waveAmp != 0.0f) {
        turn += b->waveAmp * b->waveFreq * cosf(b->age * b->waveFreq);
    }
    if (turn != 0.0f) {
        float a = turn * DEG2RAD * dt;
        float c = cosf(a), s = sinf(a);
        float vx = b->vx * c - b->vy * s;
        b->vy = b->vx * s + b->vy * c;
        b->vx = vx;
    }
    if (b->accel != 0.0f) {
        float speed = sqrtf(b->vx * b->vx + b->vy * b->vy);
        if (speed > 0.001f) {
            float next = speed + b->accel * dt;
            if (next < 30.0f) {
                next = 30.0f;
                if (b->accel < 0.0f) b->accel = -b->accel * 1.3f;   /* 减速到底后停顿并反向加速 */
            }
            if (next > 420.0f) next = 420.0f;
            float k = next / speed;
            b->vx *= k;
            b->vy *= k;
        }
    }
}

static float enemyTimeScale = 1.0f;

void BulletSetEnemyTimeScale(float scale)
{
    enemyTimeScale = scale > 0.0f ? scale : 1.0f;
}

void BulletUpdateAll(Pools *pools, float frameDt)
{
    for (int i = 0; i < BULLET_CAP; i++) {
        Bullet *b = &pools->bullets[i];
        if (!b->active || b->pending) continue;

        float dt = (b->side == SIDE_ENEMY) ? frameDt * enemyTimeScale : frameDt;
        b->previousX = b->x;
        b->previousY = b->y;
        b->age += dt;
        if (b->turn != 0.0f || b->accel != 0.0f || b->waveAmp != 0.0f) BulletSteer(b, dt);
        b->x += b->vx * dt;
        b->y += b->vy * dt;
        if (b->age > BULLET_MAX_AGE) { b->pending = 1; continue; }
        if (b->spin != 0.0f) {
            b->angle += b->spin * dt;
            if (b->angle > 360.0f) b->angle -= 360.0f;
            if (b->angle < -360.0f) b->angle += 360.0f;
        }

        /* 完全飞出窗口才标待回收 */
        if (b->y + b->radius < 0.0f ||
            b->y - b->radius > SCREEN_H ||
            b->x + b->radius < 0.0f ||
            b->x - b->radius > SCREEN_W) {
            b->pending = 1;
        }
    }
}

/* 未指定贴图（如性能测试补的弹）时按阵营与槽位轮换颜色。 */
static int ResolveSprite(const Bullet *b, int index)
{
    if (b->sprite >= 0 && b->sprite < SPR_COUNT) return b->sprite;
    if (b->side == SIDE_PLAYER) return SPR_FEATHER_FIRST + index % FEATHER_COUNT;
    return SPR_EGG_FIRST + index % EGG_COUNT;
}

static int IsFeather(int s) { return s >= SPR_FEATHER_FIRST && s < SPR_FEATHER_FIRST + FEATHER_COUNT; }
static int IsFlame(int s)   { return s >= SPR_FLAME_FIRST && s < SPR_FLAME_FIRST + FLAME_COUNT; }

static void DrawBulletSprite(const Bullet *b, int index)
{
    int s = ResolveSprite(b, index);
    float rotation = b->angle;
    float scale;

    if (IsFeather(s)) {
        /* 羽尖朝飞行方向：贴图默认朝上 (0,-1) */
        rotation = atan2f(b->vx, -b->vy) * RAD2DEG + b->angle;
        scale = b->radius / 4.0f * 0.85f;
    } else if (IsFlame(s)) {
        /* 火球球体朝飞行方向、尾焰拖在后面：贴图默认朝下 (0,1) */
        rotation = atan2f(-b->vx, b->vy) * RAD2DEG;
        scale = b->radius / 5.0f;
    } else {
        scale = b->radius / 5.0f;
    }
    SpriteDraw((SpriteId)s, b->x, b->y, scale, rotation);
}

void BulletDrawAll(const Pools *pools)
{
    if (!SpritesReady()) {
        /* 图集创建失败时的几何图形回退 */
        for (int i = 0; i < BULLET_CAP; i++) {
            const Bullet *b = &pools->bullets[i];
            if (!b->active || b->pending) continue;
            Color c = (b->side == SIDE_PLAYER) ? SKYBLUE : MAROON;
            DrawCircleV((Vector2){b->x, b->y}, b->radius, c);
        }
        return;
    }

    SpritesBegin();
    /* 先画敌弹再画玩家羽毛，羽毛压在上层更醒目 */
    for (int pass = 0; pass < 2; pass++) {
        Side want = pass == 0 ? SIDE_ENEMY : SIDE_PLAYER;
        for (int i = 0; i < BULLET_CAP; i++) {
            const Bullet *b = &pools->bullets[i];
            if (!b->active || b->pending || b->side != want) continue;
            DrawBulletSprite(b, i);
        }
    }
    SpritesEnd();
}
