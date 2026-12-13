#ifndef PLAYER_H
#define PLAYER_H

#include "game_types.h"

/* A 写在 player.h —— 与《三人对接手册》签名一致 */
void PlayerReset(Player *p);
void PlayerUpdate(Player *p, Pools *pools, Stats *stats, float dt);
void PlayerDraw(const Player *p);
int PlayerTryHit(Player *p);
void PlayerApplyDrop(Player *p, Pools *pools, DropKind kind);

#endif
