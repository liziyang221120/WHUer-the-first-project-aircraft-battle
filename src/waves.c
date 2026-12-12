#include "waves.h"

#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int ParseNumber(const char *word, float *out)
{
    char *end;
    errno = 0;
    float value = strtof(word, &end);
    if (end == word || *end != '\0' || errno || !isfinite(value)) return 0;
    *out = value;
    return 1;
}

static int ParseCount(const char *word, int *out)
{
    char *end;
    errno = 0;
    long value = strtol(word, &end, 10);
    if (end == word || *end != '\0' || errno || value < 1 || value > 32) return 0;
    *out = (int)value;
    return 1;
}

int WaveLoad(WaveSet *out, const char *path, char *error, size_t errorSize)
{
    *out = (WaveSet){0};                 /* 失败时调用方会丢弃，这里先清零便于诊断 */
    FILE *file = fopen(path, "r");
    if (file == NULL) {
        snprintf(error, errorSize, "无法打开关卡文件 %s。", path);
        return 0;
    }
    WaveSet loaded = {0};
    int lineNumber = 0;
    int valid = 1;
    char line[512];
    while (fgets(line, sizeof line, file)) {
        lineNumber++;
        if (!strchr(line, '\n') && !feof(file)) {
            snprintf(error, errorSize, "第 %d 行过长，上限为 510 字节。", lineNumber);
            valid = 0;
            break;
        }
        char *start = line;
        if (lineNumber == 1 && strncmp(start, "\xEF\xBB\xBF", 3) == 0) start += 3;
        char *comment = strchr(start, '#');
        if (comment) *comment = '\0';
        char *words[8];
        int fields = 0;
        char *word = strtok(start, " \t\r\n");
        while (word && fields < 8) {
            words[fields++] = word;
            word = strtok(NULL, " \t\r\n");
        }
        if (fields == 0) continue;
        if (fields != 7) {
            snprintf(error, errorSize, "第 %d 行须有七列，依次为时间、类型、X、Y、速度、数量、间距。", lineNumber);
            valid = 0;
            break;
        }
        EnemyWave wave = {0};
        if (!EnemyTypeFromName(words[1], &wave.type) ||
            !ParseNumber(words[0], &wave.time) ||
            !ParseNumber(words[2], &wave.x) ||
            !ParseNumber(words[3], &wave.y) ||
            !ParseNumber(words[4], &wave.speed) ||
            !ParseCount(words[5], &wave.count) ||
            !ParseNumber(words[6], &wave.spacing)) {
            snprintf(error, errorSize, "第 %d 行的数字或敌机类型无效，数量须为 1-32。", lineNumber);
            valid = 0;
            break;
        }
        float lastX = wave.x + (wave.count - 1) * wave.spacing;
        if (wave.time < 0 || wave.x < 20 || wave.x > GAME_WIDTH - 20 ||
            wave.y < -100 || wave.y > GAME_HEIGHT - 20 ||
            wave.speed < 1 || wave.speed > 400 || wave.spacing < 0 ||
            !isfinite(lastX) || lastX > GAME_WIDTH - 20) {
            snprintf(error, errorSize, "第 %d 行参数越界，请检查时间、队形、X(20-460)、Y(-100-620)、速度(1-400)。", lineNumber);
            valid = 0;
            break;
        }
        if (loaded.count && wave.time < loaded.items[loaded.count - 1].time) {
            snprintf(error, errorSize, "第 %d 行时间顺序有误，须按出场时间从早到晚排列。", lineNumber);
            valid = 0;
            break;
        }
        if (loaded.hasBoss) {
            snprintf(error, errorSize, "第 %d 行有误，首领须放在最后一波。", lineNumber);
            valid = 0;
            break;
        }
        if (wave.type == ENEMY_BOSS &&
            (wave.count != 1 || wave.spacing != 0 || wave.y > BOSS_HOLD_Y)) {
            snprintf(error, errorSize, "第 %d 行首领参数有误，数量须为 1，间距为 0，Y 不大于 155。", lineNumber);
            valid = 0;
            break;
        }
        if (loaded.count == WAVE_CAP) {
            snprintf(error, errorSize, "波次数量超出上限，最多为 %d 波。", WAVE_CAP);
            valid = 0;
            break;
        }
        loaded.hasBoss = wave.type == ENEMY_BOSS;
        loaded.totalEnemies += wave.count;
        loaded.items[loaded.count++] = wave;
    }
    if (valid && ferror(file)) {
        snprintf(error, errorSize, "关卡文件读取失败 %s。", path);
        valid = 0;
    }
    fclose(file);
    if (!valid) return 0;
    if (loaded.count == 0) {
        snprintf(error, errorSize, "关卡文件中没有波次，请先添加敌机。");
        return 0;
    }
    *out = loaded;
    error[0] = '\0';
    return 1;
}

void WaveSpawnDue(WaveSet *waves, float seconds, EnemySystem *enemies)
{
    for (int i = 0; i < waves->count; i++) {
        EnemyWave *wave = &waves->items[i];
        if (wave->spawned || seconds < wave->time) continue;
        while (wave->emitted < wave->count) {
            int index = EnemySpawn(enemies, wave->type,
                                   wave->x + wave->emitted * wave->spacing,
                                   wave->y, wave->speed);
            if (index == -1) return;
            wave->emitted++;
            waves->emittedEnemies++;
        }
        wave->spawned = 1;
        waves->spawnedCount++;
    }
}
