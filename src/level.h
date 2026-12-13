#ifndef LEVEL_H
#define LEVEL_H

#include <stddef.h>
#include "game_types.h"
#include "drops.h"

/* 前三关普通关，第四关 Boss，第五关为编辑器导出的自定义关。 */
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
    Pools pools;
    DropPool drops;
    Player player;
    Stats stats;
} GameSession;

const char *LevelName(int index);
const char *LevelPath(int index);
/* 成功重置整局；失败保留上一局现场。 */
int LevelStart(GameSession *game, int index, char *error, size_t errorSize);
void LevelUpdate(GameSession *game, float dt);
void LevelTogglePause(GameSession *game);

#endif
