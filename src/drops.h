#ifndef DROPS_H
#define DROPS_H

#include "game_types.h"

enum { DROP_CAP = 32 };

typedef struct {
    int active, pending, nextFree;
    DropKind kind;
    float x, y;
    float previousX, previousY;
    float radius;
} Drop;

typedef struct {
    Drop items[DROP_CAP];
    int freeHead, count;
} DropPool;

void DropPoolInit(DropPool *pool);
int DropSpawn(DropPool *pool, DropKind kind, float x, float y);
void DropUpdateAll(DropPool *pool, float dt);
void DropPoolEndFrame(DropPool *pool, int screenHeight);
const char *DropName(DropKind kind);
void DropDrawAll(const DropPool *pool);

#endif
