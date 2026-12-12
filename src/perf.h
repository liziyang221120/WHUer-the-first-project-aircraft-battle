#ifndef PERF_H
#define PERF_H

#include "level.h"

enum {
    PERF_TARGET_BULLETS = 220,   /* 活跃弹目标数 */
    PERF_GRID_COLS = 20,         /* 20 x 11 网格铺满可见区 */
    PERF_GRID_ROWS = 11,
    PERF_SAMPLE_CAP = 20000,     /* 60 秒 60FPS 约 3600 帧，留足余量 */
    PERF_WARMUP_SECONDS = 5,
    PERF_SAMPLE_SECONDS = 60
};

typedef struct {
    float frames[PERF_SAMPLE_CAP];
    int count;
    float elapsed;
    int finished;
    int visibleMin;
    int visibleMax;
    float measuredSeconds;
    float avgFps;
    float p95Ms;
    float maxMs;
    float slowRatio;
} PerfStats;

/* 重置为一局压力场景：无波次，顶部维持 11 架高血量普通敌机，
   玩家可移动，弹由场景自己补齐。 */
void PerfReset(PerfStats *stats, GameSession *game);

/* 一帧压力场景更新。内部保留真实碰撞调用与帧末回收，
   不允许进入胜负结算；生命归零时原地重置玩家。 */
void PerfUpdate(GameSession *game, float dt);

/* 屏幕上可见（与屏幕矩形相交）的有效弹数。 */
int PerfVisibleBullets(const BulletPool *pool);

/* 记录一帧。预热 5 秒不计，随后采样 60 秒。
   返回 1 表示本次调用刚好结束采样并算完结果。 */
int PerfRecordFrame(PerfStats *stats, float frameTime, int visibleBullets);

void PerfFinish(PerfStats *stats);

/* 原始帧数据与汇总写入 CSV，失败返回 0。 */
int PerfSaveCsv(const PerfStats *stats, const char *path);

void PerfDrawHud(const GameSession *game, const PerfStats *stats);

#endif