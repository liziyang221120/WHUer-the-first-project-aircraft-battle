#ifndef WAVES_H
#define WAVES_H

#include <stddef.h>
#include "enemy.h"

enum { WAVE_CAP = 128 };

typedef struct {
    float time;
    EnemyType type;
    float x, y, speed;
    int count;
    float spacing;
    int emitted;
    int spawned;
} EnemyWave;

typedef struct {
    EnemyWave items[WAVE_CAP];
    int count;
    int spawnedCount;
    int totalEnemies;
    int emittedEnemies;
    int hasBoss;
} WaveSet;

/* Exactly seven columns: time TYPE x y speed count spacing. */
int WaveLoad(WaveSet *out, const char *path, char *error, size_t errorSize);
void WaveSpawnDue(WaveSet *waves, float seconds, EnemySystem *enemies);

#endif
