#include "waves.h"
#include "enemy.h"

#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* 六列：秒数 类型 起始X 起始Y 数量 横向间距。列间空格或 Tab，# 注释、空行忽略。 */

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

int WaveLoad(WaveSet *out, const char *path, int bossLevel,
             char *error, size_t errorSize)
{
    memset(out, 0, sizeof *out);
    FILE *file = fopen(path, "r");
    if (file == NULL) {
        snprintf(error, errorSize, "无法打开关卡文件 %s。", path);
        return 0;
    }

    WaveSet loaded;
    memset(&loaded, 0, sizeof loaded);
    int lineNumber = 0;
    int valid = 1;
    int bossCount = 0;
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
        if (fields != 6 && fields != 7) {
            snprintf(error, errorSize,
                     "第 %d 行须为六列（秒数 类型 X Y 数量 间距）或七列（秒数 类型 X Y 速度 数量 间距）。",
                     lineNumber);
            valid = 0;
            break;
        }

        /* 第 7 列可选：写了就用它覆盖该波速度，没写（六列）由敌机类型取默认。 */
        int speedColumn = fields == 7 ? 4 : -1;
        int countColumn = fields == 7 ? 5 : 4;
        int spacingColumn = fields == 7 ? 6 : 5;

        WaveEvent wave;
        memset(&wave, 0, sizeof wave);
        if (!EnemyKindFromName(words[1], &wave.kind) ||
            !ParseNumber(words[0], &wave.time) ||
            !ParseNumber(words[2], &wave.x) ||
            !ParseNumber(words[3], &wave.y) ||
            !ParseCount(words[countColumn], &wave.count) ||
            !ParseNumber(words[spacingColumn], &wave.spacing) ||
            (speedColumn >= 0 && !ParseNumber(words[speedColumn], &wave.speed))) {
            snprintf(error, errorSize,
                     "第 %d 行的数字或敌机类型无效，数量须为 1-32。", lineNumber);
            valid = 0;
            break;
        }

        float firstX = wave.x;
        float lastX = wave.x + (wave.count - 1) * wave.spacing;
        if (wave.time < 0.0f || wave.spacing < 0.0f ||
            firstX < 0.0f || firstX > SCREEN_W ||
            lastX < 0.0f || lastX > SCREEN_W ||
            wave.y < -80.0f || wave.y > SCREEN_H ||
            !isfinite(lastX)) {
            snprintf(error, errorSize,
                     "第 %d 行参数越界：X 必须在 0-%d，起始Y 在 -80-%d，间距非负。",
                     lineNumber, SCREEN_W, SCREEN_H);
            valid = 0;
            break;
        }
        if (wave.kind == ENEMY_BOSS) {
            /* 首领的进场与横移由类型逻辑控制，忽略第 7 列速度。 */
            wave.speed = 0.0f;
        } else if (wave.speed != 0.0f &&
                   (wave.speed < 10.0f || wave.speed > 400.0f ||
                    !isfinite(wave.speed))) {
            snprintf(error, errorSize,
                     "第 %d 行速度越界：第 7 列须在 10-400 之间，或整列省略。", lineNumber);
            valid = 0;
            break;
        }
        if (loaded.count && wave.time < loaded.events[loaded.count - 1].time) {
            snprintf(error, errorSize, "第 %d 行时间顺序有误，须按出场时间从早到晚排列。", lineNumber);
            valid = 0;
            break;
        }

        if (wave.kind == ENEMY_BOSS) {
            bossCount++;
            if (wave.count != 1 || wave.spacing != 0.0f) {
                snprintf(error, errorSize, "第 %d 行首领参数有误：数量须为 1，间距为 0。", lineNumber);
                valid = 0;
                break;
            }
        }

        if (loaded.count == WAVE_CAP) {
            snprintf(error, errorSize, "波次数量超出上限，最多 %d 波。", WAVE_CAP);
            valid = 0;
            break;
        }
        loaded.totalEnemies += wave.count;
        loaded.events[loaded.count++] = wave;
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

    /* 普通关至少一波且不能用 BOSS；Boss 关恰好一条 BOSS 记录且放在最后。 */
    if (bossLevel == 0) {
        if (bossCount != 0) {
            snprintf(error, errorSize, "普通关不能使用 BOSS 类型。");
            return 0;
        }
    } else {
        if (bossCount != 1 || loaded.events[loaded.count - 1].kind != ENEMY_BOSS) {
            snprintf(error, errorSize, "Boss 关须恰好一条 BOSS 记录，且放在最后一波。");
            return 0;
        }
    }
    loaded.hasBoss = bossLevel != 0;

    *out = loaded;
    error[0] = '\0';
    return 1;
}

void WaveSpawnDue(WaveSet *waves, float seconds, Pools *pools)
{
    while (waves->next < waves->count &&
           seconds >= waves->events[waves->next].time) {
        WaveEvent *wave = &waves->events[waves->next];
        while (wave->emitted < wave->count) {
            float x = wave->x + wave->emitted * wave->spacing;
            if (EnemySpawn(pools, wave->kind, x, wave->y, wave->speed) == NO_SLOT) return;
            wave->emitted++;
        }
        waves->spawnedCount++;
        waves->next++;
    }
}
