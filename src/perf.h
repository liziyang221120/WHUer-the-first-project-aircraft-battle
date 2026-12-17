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
    /* 每帧实际工作耗时（更新 + 绘制提交，不含垂直同步等待），用来区分代码瓶颈与外部干扰 */
    float work[PERF_SAMPLE_CAP];
    int workCount;
    float workAvgMs, workP95Ms, workMaxMs;
} PerfStats;

/* 压力场景：无波次，顶部维持高血量普通敌机，玩家可移动，弹由场景补齐。 */
void PerfReset(PerfStats *stats, GameSession *game);

/* 一帧：保留真实碰撞与帧末回收，不进入胜负结算；生命归零原地复位。 */
void PerfUpdate(GameSession *game, float dt);

/* 屏幕内可见的有效弹数。 */
int PerfVisibleBullets(const Pools *pools);

/* 预热 5 秒不计，采样 60 秒；返回 1 表示本次刚好结束并算完结果。 */
int PerfRecordFrame(PerfStats *stats, float frameTime, int visibleBullets);

void PerfFinish(PerfStats *stats);

/* 记录一帧的工作耗时（秒），只在采样期内生效。 */
void PerfRecordWork(PerfStats *stats, float workSeconds);

/* 原始数据与汇总写入 CSV，失败返回 0。 */
int PerfSaveCsv(const PerfStats *stats, const char *path);

void PerfDrawHud(const GameSession *game, const PerfStats *stats);

#endif
