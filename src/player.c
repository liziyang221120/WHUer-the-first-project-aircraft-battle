#include "player.h"
#include "raylib.h"

void PlayerReset(Player *player)
{
    *player = (Player){
        .x = 240, .y = 540, .previousX = 240, .previousY = 540,
        .radius = 12, .lives = 3, .fireLevel = 1
    };
}

static void FireOne(Player *player, BulletPool *bullets, CombatStats *stats,
                    float offsetX, float vx, float vy)
{
    int index = BulletSpawn(bullets, SIDE_PLAYER, player->x + offsetX,
                            player->y - player->radius - 5, vx, vy, 4);
    if (index != -1) stats->shots++;
}

void PlayerUpdate(Player *player, BulletPool *bullets, CombatStats *stats,
                  PlayerInput input, float dt, int screenWidth, int screenHeight)
{
    if (player->lives <= 0) return;
    player->previousX = player->x;
    player->previousY = player->y;
    player->fireTimer -= dt;
    if (player->fireTimer < 0) player->fireTimer = 0;
    player->invincibleTime -= dt;
    if (player->invincibleTime < 0) player->invincibleTime = 0;

    float dx = input.dx;
    float dy = input.dy;
    if (dx != 0 && dy != 0) {
        dx *= 0.70710678f;
        dy *= 0.70710678f;
    }
    player->x += dx * 220.0f * dt;
    player->y += dy * 220.0f * dt;
    if (player->x < player->radius) player->x = player->radius;
    if (player->x > screenWidth - player->radius) player->x = screenWidth - player->radius;
    if (player->y < player->radius) player->y = player->radius;
    if (player->y > screenHeight - player->radius) player->y = screenHeight - player->radius;

    if (input.shoot && player->fireTimer <= 0) {
        if (player->fireLevel == 1) {
            FireOne(player, bullets, stats, 0, 0, -450);
        } else if (player->fireLevel == 2) {
            FireOne(player, bullets, stats, -8, 0, -450);
            FireOne(player, bullets, stats, 8, 0, -450);
        } else {
            FireOne(player, bullets, stats, 0, -125, -430);
            FireOne(player, bullets, stats, 0, 0, -450);
            FireOne(player, bullets, stats, 0, 125, -430);
        }
        player->fireTimer = 0.18f;
    }
}

int PlayerTryHit(Player *player)
{
    if (player->lives <= 0 || player->invincibleTime > 0) return 0;
    if (player->shield) {
        player->shield = 0;
    } else {
        player->lives--;
    }
    player->invincibleTime = 1.2f;
    return 1;
}

void PlayerApplyDrop(Player *player, BulletPool *bullets, DropKind kind)
{
    switch (kind) {
        case DROP_FIRE:
            if (player->fireLevel < 3) player->fireLevel++;
            break;
        case DROP_SHIELD:
            player->shield = 1;
            break;
        case DROP_BOMB:
            BulletClearEnemy(bullets);
            break;
        case DROP_LIFE:
            player->lives++;
            break;
        default:
            break;
    }
}

void PlayerDraw(const Player *player)
{
    if (player->lives <= 0) return;
    if (player->invincibleTime > 0 &&
        (int)(player->invincibleTime * 12) % 2 == 0) return;
    DrawCircleV((Vector2){player->x, player->y}, player->radius, BLUE);
    if (player->shield) {
        DrawCircleLines((int)player->x, (int)player->y,
                        player->radius + 5, SKYBLUE);
    }
}
