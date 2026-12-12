#include "ranking.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#endif

void RankingInit(Ranking *ranking)
{
    memset(ranking, 0, sizeof *ranking);
}

float RankingAccuracy(const ScoreEntry *entry)
{
    if (entry->shots <= 0) return 0.0f;
    return 100.0f * (float)entry->hits / (float)entry->shots;
}

/* 排序规则：分数高的在前；同分时用时少的在前。
   两条成绩的排序键完全相同时算“不更好”，保持原有先后顺序。 */
static int EntryBetter(const ScoreEntry *a, const ScoreEntry *b)
{
    if (a->score != b->score) return a->score > b->score;
    return a->seconds < b->seconds;
}

int RankingAdd(Ranking *ranking, const ScoreEntry *entry)
{
    int position = ranking->count;
    for (int i = 0; i < ranking->count; i++) {
        if (EntryBetter(entry, &ranking->items[i])) {
            position = i;
            break;
        }
    }
    if (position >= RANKING_CAP) return 0;

    int last = ranking->count < RANKING_CAP ? ranking->count : RANKING_CAP - 1;
    for (int i = last; i > position; i--) {
        ranking->items[i] = ranking->items[i - 1];
    }
    ranking->items[position] = *entry;
    if (ranking->count < RANKING_CAP) ranking->count++;
    return 1;
}

/* 读取一行，成功返回 1。五列必须齐全且合法：关卡 1..4、非负计数、
   命中数不超过发射数、用时有限且非负。 */
static int ParseLine(const char *line, ScoreEntry *entry)
{
    int level, score, shots, hits;
    float seconds;
    if (sscanf(line, "%d %d %d %d %f", &level, &score, &shots, &hits, &seconds) != 5) {
        return 0;
    }
    if (level < 1 || level > 4) return 0;
    if (score < 0 || shots < 0 || hits < 0 || hits > shots) return 0;
    if (!isfinite(seconds) || seconds < 0.0f) return 0;
    entry->level = level;
    entry->score = score;
    entry->shots = shots;
    entry->hits = hits;
    entry->seconds = seconds;
    return 1;
}

int RankingLoad(Ranking *ranking, const char *path,
                char *error, size_t errorSize)
{
    RankingInit(ranking);
    FILE *file = fopen(path, "r");
    if (file == NULL) {
        if (error && errorSize) {
            snprintf(error, errorSize, "No saved scores yet: %s", path);
        }
        return 1;                            /* 首次运行没有文件就是空榜 */
    }

    char line[256];
    int lineNumber = 0;
    int skipped = 0;
    int firstBadLine = 0;
    while (fgets(line, sizeof line, file)) {
        lineNumber++;
        char *text = line;
        if (lineNumber == 1 && strncmp(text, "\xEF\xBB\xBF", 3) == 0) text += 3;

        char *cursor = text;
        while (*cursor == ' ' || *cursor == '\t') cursor++;
        if (*cursor == '#' || *cursor == '\r' || *cursor == '\n' || *cursor == '\0') {
            continue;
        }

        ScoreEntry entry;
        if (!ParseLine(cursor, &entry)) {
            skipped++;
            if (!firstBadLine) firstBadLine = lineNumber;
            continue;
        }
        RankingAdd(ranking, &entry);
    }

    int readFailed = ferror(file);
    fclose(file);

    if (readFailed) {
        if (error && errorSize) {
            snprintf(error, errorSize, "Read failed: %s", path);
        }
        return 0;                            /* 读失败不等于是空榜 */
    }
    if (error && errorSize) {
        if (skipped) {
            snprintf(error, errorSize, "%d bad line(s) skipped, first at line %d.",
                     skipped, firstBadLine);
        } else {
            error[0] = '\0';
        }
    }
    return 1;
}

int RankingSave(const Ranking *ranking, const char *tmpPath, const char *path,
                char *error, size_t errorSize)
{
    FILE *file = fopen(tmpPath, "w");
    if (file == NULL) {
        if (error && errorSize) snprintf(error, errorSize, "Cannot write %s", tmpPath);
        return 0;
    }

    int ok = 1;
    for (int i = 0; i < ranking->count; i++) {
        const ScoreEntry *entry = &ranking->items[i];
        if (fprintf(file, "%d %d %d %d %.1f\n", entry->level, entry->score,
                    entry->shots, entry->hits, entry->seconds) < 0) {
            ok = 0;
            break;
        }
    }
    if (fflush(file) != 0) ok = 0;
    if (fclose(file) != 0) ok = 0;
    if (!ok) {
        remove(tmpPath);
        if (error && errorSize) snprintf(error, errorSize, "Write failed: %s", tmpPath);
        return 0;
    }

#ifdef _WIN32
    /* 同目录替换，失败时正式文件保持原样。 */
    if (!MoveFileExA(tmpPath, path, MOVEFILE_REPLACE_EXISTING)) {
        remove(tmpPath);
        if (error && errorSize) snprintf(error, errorSize, "Replace failed: %s", path);
        return 0;
    }
#else
    if (rename(tmpPath, path) != 0) {
        remove(tmpPath);
        if (error && errorSize) snprintf(error, errorSize, "Replace failed: %s", path);
        return 0;
    }
#endif
    return 1;
}