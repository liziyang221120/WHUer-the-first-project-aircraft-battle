#ifndef COLLISION_H
#define COLLISION_H

#include "enemy.h"
#include "player.h"
#include "drops.h"

/* C 负责的三类伤害碰撞与拾取判定。
   顺序：玩家弹撞敌机 -> 敌机撞玩家 -> 敌弹撞玩家 -> 拾取道具。 */
void CollisionResolve(EnemySystem *enemies, BulletPool *bullets,
                      DropPool *drops, Player *player, CombatStats *stats);

#endif