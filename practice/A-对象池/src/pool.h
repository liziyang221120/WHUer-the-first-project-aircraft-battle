#ifndef POOL_H
#define POOL_H

#include "game_types.h"

void PoolInit(Pools *pools);
int PoolTakeBullet(Pools *pools);
int PoolTakeEnemy(Pools *pools);
void PoolEndFrame(Pools *pools);

#endif
