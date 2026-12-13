#ifndef GAME_TYPES_H
#define GAME_TYPES_H

#define SCREEN_W 480
#define SCREEN_H 640
#define BULLET_CAP 4
#define ENEMY_CAP 4
#define NO_SLOT (-1)

typedef enum { SIDE_PLAYER, SIDE_ENEMY } Side;
typedef enum {
    ENEMY_LINE, ENEMY_SINE, ENEMY_CHASE, ENEMY_SHOOT, ENEMY_BOSS
} EnemyKind;
typedef enum {
    DROP_NONE, DROP_FIRE, DROP_SHIELD, DROP_BOMB, DROP_LIFE
} DropKind;

typedef struct {
    int active, pending, nextFree;
    float x, y, vx, vy, radius;
    Side side;
} Bullet;

typedef struct {
    int active, pending, nextFree;
    EnemyKind kind;
    DropKind drop;
    float x, y, baseX, radius, speed, age, fireTimer;
    int hp, maxHp, points, attackStep, raging;
} Enemy;

typedef struct {
    Bullet bullets[BULLET_CAP];
    Enemy enemies[ENEMY_CAP];
    int bulletFreeHead, enemyFreeHead;
} Pools;

typedef struct {
    float x, y, radius, fireTimer, invincibleTime;
    int lives, fireLevel, shield;
} Player;

typedef struct {
    int score, shots, hits;
    float seconds;
} Stats;

#endif
