#include "drops.h"
#include "ui_text.h"
#include "raylib.h"

#include <math.h>

/* C：道具下落与绘制，行为对齐 A 手册的四种效果提示。 */

void DropPoolInit(DropPool *pool)
{
    for (int i = 0; i < DROP_CAP; i++) {
        pool->items[i].active = 0;
        pool->items[i].pending = 0;
        pool->items[i].nextFree = (i + 1 < DROP_CAP) ? i + 1 : NO_SLOT;
        pool->items[i].x = pool->items[i].y = 0.0f;
        pool->items[i].previousX = pool->items[i].previousY = 0.0f;
        pool->items[i].radius = 0.0f;
        pool->items[i].kind = DROP_NONE;
    }
    pool->freeHead = 0;
}

int DropSpawn(DropPool *pool, DropKind kind, float x, float y)
{
    int index = pool->freeHead;
    if (index == NO_SLOT || kind <= DROP_NONE || kind >= DROP_KIND_COUNT) return NO_SLOT;

    Drop *drop = &pool->items[index];
    pool->freeHead = drop->nextFree;
    drop->active = 1;
    drop->pending = 0;
    drop->nextFree = NO_SLOT;
    drop->kind = kind;
    drop->x = drop->previousX = x;
    drop->y = drop->previousY = y;
    drop->radius = 11.0f;
    return index;
}

void DropUpdateAll(DropPool *pool, float dt)
{
    for (int i = 0; i < DROP_CAP; i++) {
        Drop *drop = &pool->items[i];
        if (!drop->active || drop->pending) continue;
        drop->previousX = drop->x;
        drop->previousY = drop->y;
        drop->y += 100.0f * dt;
    }
}

void DropPoolEndFrame(DropPool *pool)
{
    for (int i = 0; i < DROP_CAP; i++) {
        Drop *drop = &pool->items[i];
        if (!drop->active) continue;
        if (drop->pending || drop->y - drop->radius > SCREEN_H) {
            drop->active = 0;
            drop->pending = 0;
            drop->nextFree = pool->freeHead;
            pool->freeHead = i;
        }
    }
}

const char *DropName(DropKind kind)
{
    switch (kind) {
        case DROP_FIRE:   return "火力升级";
        case DROP_SHIELD: return "护盾";
        case DROP_BOMB:   return "清屏炸弹";
        case DROP_LIFE:   return "增加生命";
        case DROP_RAPID:  return "疾风连射";
        case DROP_SLOW:   return "时间缓流";
        case DROP_HOMING: return "追踪羽毛";
        case DROP_GUARD:  return "无敌金钟罩";
        default:          return "";
    }
}

void DropDrawAll(const DropPool *pool)
{
    const Color colors[DROP_KIND_COUNT] = {
        GRAY, DARKGREEN, SKYBLUE, ORANGE, PINK,
        {255, 120, 40, 255}, {110, 170, 255, 255}, {200, 110, 255, 255}, {255, 205, 40, 255}};
    const char *labels[DROP_KIND_COUNT] = {"", "火", "盾", "炸", "命", "疾", "缓", "追", "罩"};
    float pulse = 0.5f + 0.5f * sinf((float)GetTime() * 8.0f);
    for (int i = 0; i < DROP_CAP; i++) {
        const Drop *drop = &pool->items[i];
        if (!drop->active || drop->pending) continue;
        int skill = drop->kind >= DROP_RAPID;
        if (skill) {
            /* 技能球：外圈呼吸光晕 + 白边，和普通道具区分 */
            Color glow = colors[drop->kind];
            glow.a = 90;
            DrawCircleV((Vector2){drop->x, drop->y}, drop->radius + 6.0f + 3.0f * pulse, glow);
        }
        DrawCircle((int)drop->x, (int)drop->y, (int)drop->radius + 2, skill ? WHITE : DARKGRAY);
        DrawCircle((int)drop->x, (int)drop->y, (int)drop->radius, colors[drop->kind]);
        UiDrawText(labels[drop->kind],
                   (int)drop->x - UiMeasureText(labels[drop->kind], 14) / 2,
                   (int)drop->y - 7, 14, BLACK);
    }
}
