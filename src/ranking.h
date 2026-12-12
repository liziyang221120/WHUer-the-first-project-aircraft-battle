#ifndef RANKING_H
#define RANKING_H

#include <stddef.h>

enum { RANKING_CAP = 10 };

#define RANKING_PATH "data/ranking.txt"
#define RANKING_TMP_PATH "data/ranking.tmp"

/* 一条成绩：关卡编号 1..5（5 为自定义关卡）、分数、发射数、命中数、用时秒。
   命中率不落盘，绘制时用 hits / shots 现算。 */
typedef struct {
    int level;
    int score;
    int shots;
    int hits;
    float seconds;
} ScoreEntry;

typedef struct {
    ScoreEntry items[RANKING_CAP];
    int count;
} Ranking;

void RankingInit(Ranking *ranking);

/* 读取榜单。文件不存在视为空榜并返回 1；读到坏行跳过并写诊断；
   真正的读错误返回 0，调用方应保留提示、不要覆盖原文件。 */
int RankingLoad(Ranking *ranking, const char *path,
                char *error, size_t errorSize);

/* 按“分数高在前、同分用时少在前”稳定插入，只保留前 10。
   返回 1 表示该条进入了前 10。 */
int RankingAdd(Ranking *ranking, const ScoreEntry *entry);

/* 先写临时文件，写入与关闭都成功才原子替换正式文件。
   返回 1 成功，0 失败（失败时保留原榜单）。 */
int RankingSave(const Ranking *ranking, const char *tmpPath, const char *path,
                char *error, size_t errorSize);

/* 命中率百分比；发射数为 0 时返回 0。 */
float RankingAccuracy(const ScoreEntry *entry);

#endif