#ifndef PLAYER_H
#define PLAYER_H

#include "game_types.h"

void MovePlayer(Player *p, float dx, float dy, float dt);
void PlayerReset(Player *p);
void PlayerUpdate(Player *p, Pools *pools, Stats *stats, float dt);

#endif
