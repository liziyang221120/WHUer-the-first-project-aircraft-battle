#include "player.h"
#include "pool.h"
#include "raylib.h"

/* A：移动、三级火力、生命受击与无敌、四种道具。
   按手册签名 PlayerUpdate 不额外收输入结构，方向键与空格在模块内读取，
   与 A 练习代码风格一致；C 只负责每帧调用。 */

static void MovePlayer(Player *p, float dx, float dy, float dt)
{
    if (dx != 0.0f && dy != 0.0f) {
        dx *= 0.70710678f;
        dy *= 0.70710678f;
    }
    p->x += dx * 220.0f * dt;
    p->y += dy * 220.0f * dt;
}

static void FireOne(Player *p, Pools *pools, Stats *stats,
                    float offsetX, float vx, float vy)
{
    int slot = PoolTakeBullet(pools);
    if (slot == NO_SLOT) return;
    Bullet *b = &pools->bullets[slot];
    b->x = p->x + offsetX;
    b->y = p->y - p->radius - 5.0f;
    b->vx = vx;
    b->vy = vy;
    b->radius = 4.0f;
    b->side = SIDE_PLAYER;
    stats->shots++;                 /* 每真正生成一颗玩家弹加一次发射 */
}

void PlayerReset(Player *p)
{
    p->x = 240.0f;
    p->y = 540.0f;
    p->previousX = 240.0f;
    p->previousY = 540.0f;
    p->radius = 12.0f;
    p->lives = 3;
    p->fireLevel = 1;
    p->shield = 0;
    p->fireTimer = 0.0f;
    p->invincibleTime = 0.0f;
}

void PlayerUpdate(Player *p, Pools *pools, Stats *stats, float dt)
{
    if (p->lives <= 0) return;

    p->previousX = p->x;
    p->previousY = p->y;

    if (p->fireTimer > 0.0f) p->fireTimer -= dt;
    if (p->fireTimer < 0.0f) p->fireTimer = 0.0f;
    if (p->invincibleTime > 0.0f) p->invincibleTime -= dt;
    if (p->invincibleTime < 0.0f) p->invincibleTime = 0.0f;

    float dx = 0.0f, dy = 0.0f;
    if (IsKeyDown(KEY_LEFT))  dx -= 1.0f;
    if (IsKeyDown(KEY_RIGHT)) dx += 1.0f;
    if (IsKeyDown(KEY_UP))    dy -= 1.0f;
    if (IsKeyDown(KEY_DOWN))  dy += 1.0f;
    MovePlayer(p, dx, dy, dt);

    if (p->x < p->radius) p->x = p->radius;
    if (p->x > SCREEN_W - p->radius) p->x = SCREEN_W - p->radius;
    if (p->y < p->radius) p->y = p->radius;
    if (p->y > SCREEN_H - p->radius) p->y = SCREEN_H - p->radius;

    if (IsKeyDown(KEY_SPACE) && p->fireTimer <= 0.0f) {
        if (p->fireLevel == 1) {
            FireOne(p, pools, stats, 0.0f, 0.0f, -420.0f);
        } else if (p->fireLevel == 2) {
            FireOne(p, pools, stats, -8.0f, 0.0f, -450.0f);
            FireOne(p, pools, stats,  8.0f, 0.0f, -450.0f);
        } else {
            FireOne(p, pools, stats, 0.0f, -125.0f, -400.0f);
            FireOne(p, pools, stats, 0.0f,    0.0f, -420.0f);
            FireOne(p, pools, stats, 0.0f,  125.0f, -400.0f);
        }
        p->fireTimer = 0.18f;       /* 满池也按此间隔再试 */
    }
}

int PlayerTryHit(Player *p)
{
    /* 已无敌或生命为 0 时返回 0；有盾消耗盾，没盾扣 1 命，设置约 1 秒无敌。 */
    if (p->lives <= 0 || p->invincibleTime > 0.0f) return 0;
    if (p->shield) {
        p->shield = 0;
    } else {
        p->lives--;
    }
    p->invincibleTime = 1.2f;
    return 1;
}

void PlayerApplyDrop(Player *p, Pools *pools, DropKind kind)
{
    switch (kind) {
        case DROP_FIRE:
            if (p->fireLevel < 3) p->fireLevel++;
            break;
        case DROP_SHIELD:
            p->shield = 1;
            break;
        case DROP_BOMB:
            PoolClearEnemyBullets(pools);
            break;
        case DROP_LIFE:
            p->lives++;
            break;
        default:
            break;
    }
}

void PlayerDraw(const Player *p)
{
    if (p->lives <= 0) return;
    /* 闪烁只影响绘制，碰撞仍照常由 C 检查 */
    if (p->invincibleTime > 0.0f &&
        (int)(p->invincibleTime * 12) % 2 == 0) return;

    DrawCircle((int)p->x, (int)p->y, p->radius, BLUE);
    if (p->shield) {
        DrawCircleLines((int)p->x, (int)p->y, (int)p->radius + 5, SKYBLUE);
    }
}
