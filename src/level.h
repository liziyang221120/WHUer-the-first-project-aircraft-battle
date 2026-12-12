#ifndef LEVEL_H
#define LEVEL_H

#include "waves.h"
#include "player.h"
#include "drops.h"

enum { LEVEL_COUNT = 5 };

typedef enum {
    LEVEL_RUNNING,
    LEVEL_PAUSED,
    LEVEL_CLEARED,
    LEVEL_FAILED
} LevelState;

typedef struct {
    int levelIndex;
    LevelState state;
    WaveSet waves;
    EnemySystem enemies;
    BulletPool bullets;
    DropPool drops;
    Player player;
    CombatStats stats;
} GameSession;

const char *LevelName(int index);
const char *LevelPath(int index);
/* Success resets the whole session. Failure preserves the previous session. */
int LevelStart(GameSession *game, int index, char *error, size_t errorSize);
void LevelUpdate(GameSession *game, PlayerInput input, float dt);
void LevelTogglePause(GameSession *game);

#endif
