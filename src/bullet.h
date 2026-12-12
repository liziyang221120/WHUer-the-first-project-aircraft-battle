#ifndef BULLET_H
#define BULLET_H

#include "game_types.h"

enum { BULLET_CAP = 512 };

typedef struct {
    int active;
    int pending;
    int nextFree;
    BulletSide side;
    float x, y;
    float previousX, previousY;
    float vx, vy;
    float radius;
} Bullet;

typedef struct {
    Bullet items[BULLET_CAP];
    int freeHead;
    int count;
} BulletPool;

void BulletPoolInit(BulletPool *pool);
int BulletSpawn(BulletPool *pool, BulletSide side, float x, float y,
                float vx, float vy, float radius);
void BulletMarkRemove(BulletPool *pool, int index);
void BulletClearEnemy(BulletPool *pool);
void BulletUpdateAll(BulletPool *pool, float dt);
void BulletPoolEndFrame(BulletPool *pool, int screenWidth, int screenHeight);
int BulletCount(const BulletPool *pool, BulletSide side);
void BulletDrawAll(const BulletPool *pool);

#endif
