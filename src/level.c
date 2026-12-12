#include "level.h"
#include "collision.h"

#include <math.h>
#include <stdio.h>

static const char *levelPaths[LEVEL_COUNT] = {
    "assets/levels/level1.txt", "assets/levels/level2.txt",
    "assets/levels/level3.txt", "assets/levels/boss.txt"
};
static const char *levelNames[LEVEL_COUNT] = {
    "Level 1 - First Flight", "Level 2 - Crossfire",
    "Level 3 - Formation", "Level 4 - Boss"
};

const char *LevelName(int index)
{
    return index >= 0 && index < LEVEL_COUNT ? levelNames[index] : "Unknown level";
}

const char *LevelPath(int index)
{
    return index >= 0 && index < LEVEL_COUNT ? levelPaths[index] : "";
}

int LevelStart(GameSession *game, int index, char *error, size_t errorSize)
{
    if (index < 0 || index >= LEVEL_COUNT) {
        snprintf(error, errorSize, "Invalid level index.");
        return 0;
    }
    WaveSet loaded;
    if (!WaveLoad(&loaded, LevelPath(index), error, errorSize)) return 0;
    if (loaded.hasBoss != (index == LEVEL_COUNT - 1)) {
        snprintf(error, errorSize, "Levels 1..3 need ordinary enemies; level 4 needs one final BOSS.");
        return 0;
    }
    *game = (GameSession){0};
    game->levelIndex = index;
    game->state = LEVEL_RUNNING;
    game->waves = loaded;
    EnemySystemInit(&game->enemies);
    BulletPoolInit(&game->bullets);
    DropPoolInit(&game->drops);
    PlayerReset(&game->player);
    error[0] = '\0';
    return 1;
}

/* Limit individual movement steps after a stalled frame while retaining time. */
static void UpdateStep(GameSession *game, PlayerInput input, float dt)
{
    game->stats.seconds += dt;
    if (game->stats.pickupNoticeTime > 0) game->stats.pickupNoticeTime -= dt;
    WaveSpawnDue(&game->waves, game->stats.seconds, &game->enemies);
    PlayerUpdate(&game->player, &game->bullets, &game->stats, input, dt,
                 GAME_WIDTH, GAME_HEIGHT);
    EnemySystemUpdate(&game->enemies, &game->bullets, game->player.x, game->player.y,
                      dt, GAME_WIDTH, GAME_HEIGHT);
    BulletUpdateAll(&game->bullets, dt);
    DropUpdateAll(&game->drops, dt);
    CollisionResolve(&game->enemies, &game->bullets, &game->drops,
                     &game->player, &game->stats);
    EnemySystemEndFrame(&game->enemies, GAME_HEIGHT);
    BulletPoolEndFrame(&game->bullets, GAME_WIDTH, GAME_HEIGHT);
    DropPoolEndFrame(&game->drops, GAME_HEIGHT);

    if (game->player.lives <= 0) {
        game->state = LEVEL_FAILED;
    } else if ((game->waves.hasBoss && game->stats.bossDefeated) ||
               (!game->waves.hasBoss && game->waves.spawnedCount == game->waves.count &&
                game->enemies.enemyCount == 0)) {
        game->state = LEVEL_CLEARED;
    }
}

void LevelUpdate(GameSession *game, PlayerInput input, float dt)
{
    if (game->state != LEVEL_RUNNING || !isfinite(dt) || dt <= 0) return;
    while (dt > 0 && game->state == LEVEL_RUNNING) {
        float step = dt > 1.0f / 60 ? 1.0f / 60 : dt;
        UpdateStep(game, input, step);
        dt -= step;
    }
}

void LevelTogglePause(GameSession *game)
{
    if (game->state == LEVEL_RUNNING) game->state = LEVEL_PAUSED;
    else if (game->state == LEVEL_PAUSED) game->state = LEVEL_RUNNING;
}
