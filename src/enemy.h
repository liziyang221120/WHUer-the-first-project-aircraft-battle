#ifndef ENEMY_H
#define ENEMY_H

#include "game_types.h"

/* B 写在 enemy.h —— 与《三人对接手册》签名一致。
   Boss 停留高度借用早期库的 155，使首领进场后停在 HUD 下方。 */
#define BOSS_HOLD_Y 155

/* speed 传 0 表示用该机型的默认速度；波次文件第 7 列可覆盖。 */
int EnemySpawn(Pools *pools, EnemyKind kind, float x, float y, float speed);
void EnemyUpdateAll(Pools *pools, const Player *p, float dt);
void EnemyDrawAll(const Pools *pools);
EnemyHit EnemyDamage(Enemy *e, int damage);

/* 集成新增：波次文件用的类型名解析、绘制颜色与 Boss 查询（B 写、C 读）。 */
int EnemyKindFromName(const char *name, EnemyKind *kind);
const Enemy *EnemyFindBoss(const Pools *pools);

#endif
