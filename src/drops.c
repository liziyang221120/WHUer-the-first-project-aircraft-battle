#include "drops.h"
#include "ui_text.h"
#include "raylib.h"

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
    if (index == NO_SLOT || kind <= DROP_NONE || kind > DROP_LIFE) return NO_SLOT;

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
        default:          return "";
    }
}

void DropDrawAll(const DropPool *pool)
{
    const Color colors[5] = {GRAY, DARKGREEN, SKYBLUE, ORANGE, PINK};
    const char *labels[5] = {"", "火", "盾", "炸", "命"};
    for (int i = 0; i < DROP_CAP; i++) {
        const Drop *drop = &pool->items[i];
        if (!drop->active || drop->pending) continue;
        DrawCircle((int)drop->x, (int)drop->y, (int)drop->radius + 2, DARKGRAY);
        DrawCircle((int)drop->x, (int)drop->y, (int)drop->radius, colors[drop->kind]);
        UiDrawText(labels[drop->kind],
                   (int)drop->x - UiMeasureText(labels[drop->kind], 14) / 2,
                   (int)drop->y - 7, 14, BLACK);
    }
}
