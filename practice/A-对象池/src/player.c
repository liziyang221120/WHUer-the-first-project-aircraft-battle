#include "player.h"
#include "pool.h"
#include "raylib.h"

void MovePlayer(Player *p, float dx, float dy, float dt)
{
    if (dx != 0.0f && dy != 0.0f) {
        dx *= 0.70710678f;
        dy *= 0.70710678f;
    }
    p->x += dx * 220.0f * dt;
    p->y += dy * 220.0f * dt;
}

void PlayerReset(Player *p)
{
    p->x = 240.0f;
    p->y = 540.0f;
    p->radius = 12.0f;
    p->lives = 3;
    p->fireLevel = 1;
    p->shield = 0;
    p->fireTimer = 0.0f;
    p->invincibleTime = 0.0f;
}

void PlayerUpdate(Player *p, Pools *pools, Stats *stats, float dt)
{
    if (p->fireTimer > 0.0f) p->fireTimer -= dt;

    if (p->fireTimer <= 0.0f && IsKeyDown(KEY_SPACE)) {
        int slot = PoolTakeBullet(pools);   
        if (slot != NO_SLOT) {              
            Bullet *b = &pools->bullets[slot];
            b->x = p->x;                    
            b->y = p->y - p->radius;
            b->vx = 0.0f;
            b->vy = -420.0f;               
            b->radius = 4.0f;
            b->side = SIDE_PLAYER;
            stats->shots++;                 
        }
        p->fireTimer = 0.18f;          
    }
}
