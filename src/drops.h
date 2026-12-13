#ifndef DROPS_H
#define DROPS_H

#include "game_types.h"

/* C：击杀后放置道具、每帧下落、帧末回收。池结构放在本模块头文件，
   避免改动三人共用的 game_types.h 契约。 */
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
    int freeHead;
} DropPool;

void DropPoolInit(DropPool *pool);
int DropSpawn(DropPool *pool, DropKind kind, float x, float y);
void DropUpdateAll(DropPool *pool, float dt);
void DropPoolEndFrame(DropPool *pool);
const char *DropName(DropKind kind);
void DropDrawAll(const DropPool *pool);

#endif
