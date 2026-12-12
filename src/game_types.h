#ifndef GAME_TYPES_H
#define GAME_TYPES_H

/* 屏幕尺寸与坐标约定：坐标取物体中心，速度单位像素/秒，时间单位秒。 */
#define GAME_WIDTH 480
#define GAME_HEIGHT 640
#define SCREEN_W GAME_WIDTH
#define SCREEN_H GAME_HEIGHT

/* 子弹阵营。A 的子弹、B 的敌机、C 的碰撞共用这一组取值。 */
typedef enum {
    SIDE_PLAYER,
    SIDE_ENEMY
} BulletSide;

/* 四种掉落。DROP_NONE 表示不掉落。 */
typedef enum {
    DROP_NONE,
    DROP_FIRE,
    DROP_SHIELD,
    DROP_BOMB,
    DROP_LIFE
} DropKind;

/* 单局统计。发射数与命中数由 A 的玩家模块累加，命中率在绘制时现算。 */
typedef struct {
    int score;
    int shots;
    int hits;
    int kills;
    int bossDefeated;
    float seconds;
    DropKind lastDrop;
    float pickupNoticeTime;
} CombatStats;

#endif