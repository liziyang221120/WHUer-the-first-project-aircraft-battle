#ifndef BULLET_H
#define BULLET_H

#include "game_types.h"

/* A 写在 bullet.h */
void BulletUpdateAll(Pools *pools, float dt);
void BulletDrawAll(const Pools *pools);
/* 时间缓流技能：敌弹的时间倍率（1 = 正常，0.5 = 减半） */
void BulletSetEnemyTimeScale(float scale);

#endif
