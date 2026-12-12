#include "drops.h"
#include "raylib.h"

void DropPoolInit(DropPool *pool)
{
    *pool = (DropPool){0};
    for (int i = 0; i < DROP_CAP; i++) pool->items[i].nextFree = i + 1;
    pool->items[DROP_CAP - 1].nextFree = -1;
}

int DropSpawn(DropPool *pool, DropKind kind, float x, float y)
{
    int index = pool->freeHead;
    if (index == -1 || kind <= DROP_NONE || kind > DROP_LIFE) return -1;
    Drop *drop = &pool->items[index];
    pool->freeHead = drop->nextFree;
    *drop = (Drop){
        .active = 1, .nextFree = -1, .kind = kind,
        .x = x, .y = y, .previousX = x, .previousY = y, .radius = 11
    };
    pool->count++;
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

void DropPoolEndFrame(DropPool *pool, int screenHeight)
{
    for (int i = 0; i < DROP_CAP; i++) {
        Drop *drop = &pool->items[i];
        if (!drop->active) continue;
        if (drop->pending || drop->y - drop->radius > screenHeight) {
            drop->active = 0;
            drop->pending = 0;
            drop->nextFree = pool->freeHead;
            pool->freeHead = i;
            pool->count--;
        }
    }
}

const char *DropName(DropKind kind)
{
    switch (kind) {
        case DROP_FIRE: return "FIRE UP";
        case DROP_SHIELD: return "SHIELD";
        case DROP_BOMB: return "BOMB";
        case DROP_LIFE: return "EXTRA LIFE";
        default: return "";
    }
}

void DropDrawAll(const DropPool *pool)
{
    const Color colors[] = {GRAY, DARKGREEN, SKYBLUE, ORANGE, PINK};
    const char *labels[] = {"", "F", "S", "B", "L"};
    for (int i = 0; i < DROP_CAP; i++) {
        const Drop *drop = &pool->items[i];
        if (!drop->active || drop->pending) continue;
        DrawCircleV((Vector2){drop->x, drop->y}, drop->radius + 2, DARKGRAY);
        DrawCircleV((Vector2){drop->x, drop->y}, drop->radius, colors[drop->kind]);
        DrawText(labels[drop->kind], (int)drop->x - 5, (int)drop->y - 7, 16, BLACK);
    }
}
