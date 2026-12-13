#ifndef POOL_H
#define POOL_H

#include "game_types.h"

void PoolInit(Pools *pools);
int PoolTakeBullet(Pools *pools);
int PoolTakeEnemy(Pools *pools);
void PoolEndFrame(Pools *pools);
void PoolClearEnemyBullets(Pools *pools);
int PoolCountBullets(const Pools *pools, Side side);
int PoolCountEnemies(const Pools *pools);

#endif
