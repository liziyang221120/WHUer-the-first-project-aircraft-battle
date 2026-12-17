#ifndef DANMAKU_H
#define DANMAKU_H

#include "game_types.h"

/* 弹幕发射器（敌方子弹）：所有子弹都从炮口 (x, y) 发出。
   角度单位弧度，从正下方量起，正值偏向屏幕右侧（与 enemy.c 一致）：
   vx = sin(angle) * speed，vy = cos(angle) * speed。 */

typedef struct {
    float speed;        /* 初速度 像素/秒 */
    float turn;         /* 弯曲角速度 度/秒（前 1.6 秒） */
    float accel;        /* 加速度 像素/秒²，负值先减速 */
    float waveAmp;      /* 蛇形摆动幅度 度 */
    float waveFreq;     /* 蛇形摆动频率 弧度/秒 */
    float spin;         /* 贴图自转 度/秒 */
    float radius;       /* 碰撞半径，0 取 5 */
    int spriteFirst;    /* 起始 SpriteId */
    int spriteCount;    /* 颜色轮换数量，<=1 不轮换 */
} ShotStyle;

/* 单发；colorIndex 用来在 spriteFirst 起的颜色里轮换。成功返回 1。 */
int DanmakuShot(Pools *pools, float x, float y, float angle,
                const ShotStyle *style, int colorIndex);

/* 环：count 发均匀铺满 360°，phase 为整体旋转（螺旋 = 每次调用递增 phase）。 */
int DanmakuRing(Pools *pools, float x, float y, int count, float phase,
                const ShotStyle *style);

/* 扇：以 center 为中心、总张角 spread 均匀铺开 count 发。 */
int DanmakuFan(Pools *pools, float x, float y, int count, float center,
               float spread, const ShotStyle *style);

/* 花瓣：两层环交错，一层顺时针弯、一层逆时针弯，交织成花瓣纹。 */
int DanmakuFlower(Pools *pools, float x, float y, int count, float phase,
                  const ShotStyle *style);

/* 从 (x, y) 指向 (tx, ty) 的发射角。 */
float DanmakuAimAngle(float x, float y, float tx, float ty);

#endif
