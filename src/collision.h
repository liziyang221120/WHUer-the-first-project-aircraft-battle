#ifndef COLLISION_H
#define COLLISION_H

#include "game_types.h"
#include "drops.h"

/* C 负责的三类伤害碰撞与拾取。
   顺序：玩家弹撞敌机 -> 敌机撞玩家 -> 敌弹撞玩家 -> 拾取道具。 */
void CollisionResolve(Pools *pools, DropPool *drops,
                      Player *player, Stats *stats);

#endif
