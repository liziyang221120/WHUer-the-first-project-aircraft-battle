#ifndef GAME_TYPES_H
#define GAME_TYPES_H

/* 公共类型：字段与函数原型以《三人对接手册》为准。
   坐标取物体中心，速度单位像素/秒，时间单位秒。 */
#define SCREEN_W 480
#define SCREEN_H 640
#define BULLET_CAP 512
#define ENEMY_CAP 128
#define WAVE_CAP 128
#define NO_SLOT (-1)

/* 兼容别名，便于早期练习/库代码移植 */
#define GAME_WIDTH SCREEN_W
#define GAME_HEIGHT SCREEN_H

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
    /* 集成新增：上一帧坐标，供 C 做连续碰撞（谁写：A/B 更新；谁读：C 碰撞） */
    float previousX, previousY;
} Bullet;

typedef struct {
    int active, pending, nextFree;
    EnemyKind kind;
    DropKind drop;
    float x, y, baseX, radius, speed, age, fireTimer;
    int hp, maxHp, points, attackStep, raging;
    /* 集成新增：Boss 入场与横移、连续碰撞（谁写：B；谁读：C 绘制/HUD） */
    int arrived;
    float moveTime;
    float previousX, previousY;
} Enemy;

typedef struct {
    Bullet bullets[BULLET_CAP];
    Enemy enemies[ENEMY_CAP];
    int bulletFreeHead, enemyFreeHead;
} Pools;

typedef struct {
    float x, y, radius, fireTimer, invincibleTime;
    int lives, fireLevel, shield;
    /* 集成新增：连续碰撞用上一帧坐标（谁写：A；谁读：C） */
    float previousX, previousY;
} Player;

typedef struct {
    int score, shots, hits;
    float seconds;
    /* 集成新增：结算与 HUD（谁写：C；谁读：C/榜单） */
    int kills, bossDefeated;
    DropKind lastDrop;
    float pickupNoticeTime;
} Stats;

typedef struct {
    int killed, points;
    DropKind drop;
} EnemyHit;

typedef struct {
    float time, x, y, spacing;
    EnemyKind kind;
    int count;
    /* 可选第 7 列：0 表示按敌机类型取默认速度（谁写/读：B） */
    float speed;
    /* 集成新增：已发射数量，满池时下一帧续发（谁写/读：B） */
    int emitted;
} WaveEvent;

typedef struct {
    WaveEvent events[WAVE_CAP];
    int count, next;
    /* 集成新增：进度与统计（谁写：B；谁读：C 判胜负/HUD） */
    int spawnedCount, totalEnemies, hasBoss;
} WaveSet;

#endif
