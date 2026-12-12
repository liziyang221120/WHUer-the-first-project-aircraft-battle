#ifndef ENEMY_H
#define ENEMY_H

#include "raylib.h"
#include "bullet.h"

enum { ENEMY_CAP = 128, BOSS_HOLD_Y = 155 };

typedef enum {
    ENEMY_LINE,
    ENEMY_SINE,
    ENEMY_CHASE,
    ENEMY_SHOOT,
    ENEMY_BOSS,
    ENEMY_TYPE_COUNT
} EnemyType;

typedef struct {
    int active;
    int pending;
    int nextFree;
    EnemyType type;
    float x;
    float y;
    float previousX;
    float previousY;
    float baseX;
    float speed;
    float radius;
    float age;
    float fireTimer;
    int hp;
    int maxHp;
    int points;
    DropKind drop;
    int raging;
    int attackStep;
    int arrived;
    float moveTime;
} Enemy;

typedef struct {
    int killed;
    int bossKilled;
    int points;
    DropKind drop;
    float x, y;
} EnemyHit;

/* Fixed arrays are allocated once. Free slots are linked by array index. */
typedef struct {
    Enemy enemies[ENEMY_CAP];
    int enemyFreeHead;
    int enemyCount;
} EnemySystem;

int EnemyTypeFromName(const char *name, EnemyType *type);
Color EnemyTypeColor(EnemyType type);
void EnemySystemInit(EnemySystem *system);
int EnemySpawn(EnemySystem *system, EnemyType type,
               float x, float y, float speed);
void EnemySystemUpdate(EnemySystem *system, BulletPool *bullets,
                       float playerX, float playerY, float dt,
                       int screenWidth, int screenHeight);
EnemyHit EnemyDamage(EnemySystem *system, int index, int damage);
void EnemyMarkRemove(EnemySystem *system, int index);
void EnemySystemEndFrame(EnemySystem *system, int screenHeight);
void EnemySystemDraw(const EnemySystem *system);
const Enemy *EnemyFindBoss(const EnemySystem *system);

#endif
