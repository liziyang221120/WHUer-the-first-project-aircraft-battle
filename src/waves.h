#ifndef WAVES_H
#define WAVES_H

#include <stddef.h>
#include "game_types.h"

/* B 写在 waves.h —— 与《三人对接手册》签名一致。
   WaveLoad 成功返回 1；失败返回 0 并写错误缓冲区。
   bossLevel: 普通关传 0，Boss 关传 1。 */
int WaveLoad(WaveSet *out, const char *path, int bossLevel,
             char *error, size_t errorSize);
void WaveSpawnDue(WaveSet *waves, float seconds, Pools *pools);

#endif
