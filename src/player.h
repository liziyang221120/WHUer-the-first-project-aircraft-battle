#ifndef PLAYER_H
#define PLAYER_H

#include "bullet.h"

typedef struct {
    float x, y;
    float previousX, previousY;
    float radius;
    float fireTimer;
    float invincibleTime;
    int lives;
    int fireLevel;
    int shield;
} Player;

/* main.c reads the keyboard and passes this small input record. */
typedef struct {
    float dx, dy;
    int shoot;
} PlayerInput;

void PlayerReset(Player *player);
void PlayerUpdate(Player *player, BulletPool *bullets, CombatStats *stats,
                  PlayerInput input, float dt, int screenWidth, int screenHeight);
int PlayerTryHit(Player *player);
void PlayerApplyDrop(Player *player, BulletPool *bullets, DropKind kind);
void PlayerDraw(const Player *player);

#endif
