#ifndef BULLET_H
#define BULLET_H

#include "game_types.h"

/* A 写在 bullet.h */
void BulletUpdateAll(Pools *pools, float dt);
void BulletDrawAll(const Pools *pools);

#endif
