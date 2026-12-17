#include "player.h"
#include "pool.h"
#include "bullet.h"
#include "sprites.h"
#include "raylib.h"

#include <math.h>

static int featherCursor;   /* 羽毛颜色轮换 */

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
                    float offsetX, float vx, float vy, int rainbow)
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
    /* 普通羽毛在前 5 色中轮换，三级火力中路固定彩虹羽 */
    b->sprite = rainbow ? SPR_FEATHER_FIRST + FEATHER_COUNT - 1
                        : SPR_FEATHER_FIRST + (featherCursor++ % (FEATHER_COUNT - 1));
    b->angle = 0.0f;
    b->spin = 0.0f;
    stats->shots++;                 /* 每真正生成一颗玩家弹加一次发射 */
}

void PlayerReset(Player *p)
{
    p->x = 240.0f;
    p->y = 540.0f;
    p->previousX = 240.0f;
    p->previousY = 540.0f;
    p->radius = 8.0f;             /* 判定点比贴图小，弹幕游戏惯例，更好躲 */
    p->lives = 4;
    p->fireLevel = 1;
    p->shield = 0;
    p->fireTimer = 0.0f;
    p->invincibleTime = 0.0f;
    for (int k = 0; k < SKILL_COUNT; k++) p->skillTime[k] = 0.0f;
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
    for (int k = 0; k < SKILL_COUNT; k++) {
        if (p->skillTime[k] > 0.0f) p->skillTime[k] -= dt;
        if (p->skillTime[k] < 0.0f) p->skillTime[k] = 0.0f;
    }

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
            FireOne(p, pools, stats, 0.0f, 0.0f, -420.0f, 0);
        } else if (p->fireLevel == 2) {
            FireOne(p, pools, stats, -8.0f, 0.0f, -450.0f, 0);
            FireOne(p, pools, stats,  8.0f, 0.0f, -450.0f, 0);
        } else {
            FireOne(p, pools, stats, 0.0f, -125.0f, -400.0f, 0);
            FireOne(p, pools, stats, 0.0f,    0.0f, -420.0f, 1);
            FireOne(p, pools, stats, 0.0f,  125.0f, -400.0f, 0);
        }
        /* 满池也按此间隔再试；疾风连射技能射速翻倍 */
        p->fireTimer = p->skillTime[SKILL_RAPID] > 0.0f ? 0.09f : 0.18f;
    }
}

int PlayerTryHit(Player *p)
{
    /* 已无敌或生命为 0 时返回 0；有盾消耗盾，没盾扣 1 命，设置约 1 秒无敌。 */
    if (p->lives <= 0 || p->invincibleTime > 0.0f) return 0;
    if (p->skillTime[SKILL_GUARD] > 0.0f) return 0;      /* 无敌金钟罩 */
    if (p->shield) {
        p->shield = 0;
    } else {
        p->lives--;
    }
    p->invincibleTime = 2.0f;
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
        /* 限时技能：重复拾取刷新为满时长 */
        case DROP_RAPID:  p->skillTime[SKILL_RAPID]  = 8.0f; break;
        case DROP_SLOW:   p->skillTime[SKILL_SLOW]   = 6.0f; break;
        case DROP_HOMING: p->skillTime[SKILL_HOMING] = 8.0f; break;
        case DROP_GUARD:  p->skillTime[SKILL_GUARD]  = 5.0f; break;
        default:
            break;
    }
}

void PlayerSkillsApply(const Player *p, Pools *pools, float dt)
{
    BulletSetEnemyTimeScale(p->skillTime[SKILL_SLOW] > 0.0f ? 0.5f : 1.0f);
    if (p->skillTime[SKILL_HOMING] <= 0.0f) return;

    /* 追踪羽毛：每颗羽毛以有限角速度转向最近的敌机 */
    float maxTurn = 7.0f * dt;
    for (int i = 0; i < BULLET_CAP; i++) {
        Bullet *b = &pools->bullets[i];
        if (!b->active || b->pending || b->side != SIDE_PLAYER) continue;
        float bestD = 1e9f, tx = 0.0f, ty = 0.0f;
        for (int j = 0; j < ENEMY_CAP; j++) {
            const Enemy *e = &pools->enemies[j];
            if (!e->active || e->pending || e->y < 0.0f) continue;
            float dx = e->x - b->x, dy = e->y - b->y;
            float d = dx * dx + dy * dy;
            if (d < bestD) { bestD = d; tx = dx; ty = dy; }
        }
        if (bestD >= 1e9f) continue;
        float speed = sqrtf(b->vx * b->vx + b->vy * b->vy);
        float cur = atan2f(b->vx, b->vy);
        float diff = atan2f(tx, ty) - cur;
        while (diff > PI) diff -= 2.0f * PI;
        while (diff < -PI) diff += 2.0f * PI;
        if (diff > maxTurn) diff = maxTurn;
        if (diff < -maxTurn) diff = -maxTurn;
        b->vx = sinf(cur + diff) * speed;
        b->vy = cosf(cur + diff) * speed;
    }
}

void PlayerDraw(const Player *p)
{
    if (p->lives <= 0) return;
    /* 闪烁只影响绘制，碰撞仍照常由 C 检查 */
    if (p->invincibleTime > 0.0f &&
        (int)(p->invincibleTime * 12) % 2 == 0) return;

    if (!SpritesReady()) {
        DrawCircle((int)p->x, (int)p->y, p->radius, BLUE);
        if (p->shield) {
            DrawCircleLines((int)p->x, (int)p->y, (int)p->radius + 5, SKYBLUE);
        }
        return;
    }

    /* 横移时身体向移动方向轻微倾斜 */
    float tilt = (p->x - p->previousX) * 3.0f;
    if (tilt > 12.0f) tilt = 12.0f;
    if (tilt < -12.0f) tilt = -12.0f;

    if (p->shield) {
        float pulse = 0.5f + 0.5f * sinf((float)GetTime() * 6.0f);
        DrawCircleV((Vector2){p->x, p->y}, p->radius + 14.0f,
                    (Color){120, 210, 255, (unsigned char)(40 + 30 * pulse)});
        DrawCircleLinesV((Vector2){p->x, p->y}, p->radius + 14.0f,
                         (Color){90, 190, 255, 220});
    }
    float guard = p->skillTime[SKILL_GUARD];
    if (guard > 0.0f && (guard > 1.5f || (int)(guard * 8.0f) % 2 == 0)) {
        float pulse = 0.5f + 0.5f * sinf((float)GetTime() * 9.0f);
        DrawCircleV((Vector2){p->x, p->y}, 26.0f + 2.0f * pulse, (Color){255, 210, 60, 70});
        DrawRing((Vector2){p->x, p->y}, 24.0f + 2.0f * pulse, 27.0f + 2.0f * pulse,
                 0.0f, 360.0f, 40, (Color){255, 190, 30, 230});
    }
    SpritesBegin();
    SpriteDraw(SPR_CHICKEN, p->x, p->y, 0.62f, tilt);
    SpritesEnd();

    /* 判定点：只有这个小白点被打中才算中弹 */
    DrawCircleV((Vector2){p->x, p->y}, 4.0f, (Color){230, 60, 60, 230});
    DrawCircleV((Vector2){p->x, p->y}, 2.6f, WHITE);
}
