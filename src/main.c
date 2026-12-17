#include "raylib.h"
#include "game_types.h"
#include "level.h"
#include "perf.h"
#include "ranking.h"
#include "editor.h"
#include "ui_text.h"
#include "player.h"
#include "pool.h"
#include "bullet.h"
#include "enemy.h"
#include "drops.h"
#include "sprites.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

/* 编辑器窗口尺寸；其余界面使用 SCREEN_W x SCREEN_H。 */
enum { EDITOR_WIDTH = 1024, EDITOR_HEIGHT = 720 };
enum { CUSTOM_LEVEL_INDEX = LEVEL_COUNT - 1, LAST_STORY_LEVEL = 3 };

typedef enum {
    SCREEN_MENU, SCREEN_SELECT, SCREEN_PLAYING, SCREEN_PAUSED,
    SCREEN_RESULT, SCREEN_RANKING, SCREEN_PERF, SCREEN_EDITOR
} Screen;

typedef struct {
    Screen screen;
    GameSession game;
    int levelReady;
    char levelError[200];

    Ranking ranking;
    char rankingNote[200];

    int resultWin;
    int resultSaved;
    int saveFailed;
    char saveNote[160];

    PerfStats perf;
    int perfCsvFailed;

    LevelEditor editor;
    int editorLevel;
    int playWindowWidth, playWindowHeight;
} App;

static void CenterText(const char *text, int y, int size, Color color)
{
    UiDrawText(text, (SCREEN_W - UiMeasureText(text, size)) / 2, y, size, color);
}

/* ---------------- 界面绘制 ---------------- */

static void DrawMenu(const App *app)
{
    CenterText("飞机大战", 120, 44, DARKBLUE);
    CenterText("挑战四大关卡，编排专属弹幕", 176, 18, GRAY);
    UiDrawText("回车   选择关卡", 120, 250, 22, DARKGRAY);
    UiDrawText("R      排行榜", 120, 292, 22, DARKGRAY);
    UiDrawText("E      关卡编辑器", 120, 334, 22, DARKGRAY);
    UiDrawText("F9     性能测试", 120, 376, 22, DARKGRAY);
    CenterText(TextFormat("编辑器将载入  %s", LevelName(app->editorLevel)), 424, 14, GRAY);
    CenterText("点击窗口右上角 × 退出游戏", 460, 16, LIGHTGRAY);
    if (app->rankingNote[0]) {
        UiDrawTextWrapped(app->rankingNote, 14, 570, 452, 14, MAROON);
    }
}

static void DrawSelect(const App *app)
{
    CenterText("选择关卡", 56, 32, DARKBLUE);
    for (int i = 0; i < LEVEL_COUNT; i++) {
        int y = 124 + i * 60;
        UiDrawText(TextFormat("%d   %s", i + 1, LevelName(i)), 60, y, 22, DARKBLUE);
        UiDrawText(LevelPath(i), 96, y + 27, 12, GRAY);
    }
    CenterText(TextFormat("按 1-%d 开始游戏，Esc 返回主菜单", LEVEL_COUNT), 440, 16, DARKGRAY);
    CenterText("第 5 关使用编辑器保存的自定义关卡", 466, 13, GRAY);
    if (app->levelError[0]) {
        DrawRectangle(14, 496, 452, 130, (Color){255, 229, 229, 255});
        DrawRectangleLines(14, 496, 452, 130, MAROON);
        UiDrawText("关卡加载失败，请根据提示修改配置后重试", 22, 502, 13, MAROON);
        UiDrawTextWrapped(app->levelError, 22, 526, 432, 14, MAROON);
    }
}

static void DrawPlayHud(const GameSession *game)
{
    const Stats *stats = &game->stats;
    const Player *player = &game->player;
    float accuracy = stats->shots > 0
                     ? 100.0f * (float)stats->hits / (float)stats->shots : 0.0f;

    UiDrawText(LevelName(game->levelIndex), 10, 4, 18, DARKBLUE);
    UiDrawText(TextFormat("得分 %d   用时 %.1f秒   命中率 %.1f%%",
                          stats->score, stats->seconds, accuracy), 10, 24, 16, DARKGRAY);
    UiDrawText(TextFormat("生命 %d   火力 %d级   护盾 %s",
                          player->lives, player->fireLevel, player->shield ? "已开启" : "无"),
               10, 42, 16, DARKGRAY);
    UiDrawText(TextFormat("波次 %d/%d   敌机 %d   擦弹 %d",
                          game->waves.spawnedCount, game->waves.count,
                          PoolCountEnemies(&game->pools), stats->grazes), 10, 60, 14, DARKGRAY);
    if (stats->combo >= 2) {
        int layers = stats->combo - 1 < 20 ? stats->combo - 1 : 20;
        UiDrawText(TextFormat("连击 %d  ×%.1f", stats->combo, 1.0f + 0.1f * (float)layers),
                   318, 4, 17, (Color){230, 70, 120, 255});
    }
    UiDrawText("方向键移动 / 空格射击 / P 或 Esc 暂停", 10, 78, 14, GRAY);

    /* 右上角：生效中的限时技能与剩余秒数 */
    const Color skillColors[SKILL_COUNT] = {
        {230, 100, 30, 255}, {60, 120, 230, 255}, {160, 70, 230, 255}, {210, 150, 0, 255}};
    for (int k = 0, row = 0; k < SKILL_COUNT; k++) {
        float t = player->skillTime[k];
        if (t <= 0.0f) continue;
        UiDrawText(TextFormat("%s %.1f秒", DropName((DropKind)(DROP_RAPID + k)), t),
                   318, 24 + row * 18, 15, skillColors[k]);
        row++;
    }

    const Enemy *boss = EnemyFindBoss(&game->pools);
    if (boss) {
        float filled = boss->maxHp > 0 ? 360.0f * (float)boss->hp / (float)boss->maxHp : 0.0f;
        if (filled < 0.0f) filled = 0.0f;
        if (filled > 360.0f) filled = 360.0f;
        Color color = boss->raging ? RED : PURPLE;
        const char *skill = EnemyBossSkillName(boss);
        const char *attack = skill[0] ? skill
                             : boss->attackStep == 0 ? "入场中"
                             : ((boss->attackStep - 1) % 2 == 0 ? "散射弹幕" : "瞄准射击");
        UiDrawText(TextFormat("首领 %d/%d   %s   %s", boss->hp, boss->maxHp,
                              boss->raging ? "狂暴" : "普通", attack), 60, 96, 14, color);
        DrawRectangle(60, 112, 360, 6, LIGHTGRAY);
        DrawRectangle(60, 112, (int)filled, 6, color);
    }
    if (stats->pickupNoticeTime > 0.0f) {
        UiDrawText(TextFormat("获得道具  %s", DropName(stats->lastDrop)),
                   12, 126, 16, DARKGREEN);
    }
}

static void DrawWorld(const App *app)
{
    DrawRectangle(0, 0, SCREEN_W, 118, (Color){239, 243, 249, 240});
    EnemyDrawAll(&app->game.pools);
    BulletDrawAll(&app->game.pools);
    DropDrawAll(&app->game.drops);
    PlayerDraw(&app->game.player);
    DrawPlayHud(&app->game);
}

static void DrawPaused(const App *app)
{
    DrawWorld(app);
    DrawRectangle(25, 246, 430, 150, (Color){225, 232, 245, 250});
    DrawRectangleLines(25, 246, 430, 150, GRAY);
    CenterText("游戏暂停", 262, 30, DARKBLUE);
    CenterText("P 或 Esc 继续游戏", 316, 18, DARKGRAY);
    CenterText("M 返回主菜单", 346, 18, DARKGRAY);
    CenterText("暂停期间，计时与战斗进程停止", 372, 13, GRAY);
}

static int HasNextLevel(const App *app)
{
    return app->resultWin && app->game.levelIndex < LAST_STORY_LEVEL;
}

static void DrawResult(const App *app)
{
    const Stats *stats = &app->game.stats;
    float accuracy = stats->shots > 0
                     ? 100.0f * (float)stats->hits / (float)stats->shots : 0.0f;
    DrawWorld(app);
    DrawRectangle(25, 174, 430, 310, (Color){225, 232, 245, 250});
    DrawRectangleLines(25, 174, 430, 310, GRAY);

    const char *title = app->resultWin ? "关卡通关" : "游戏结束";
    Color color = app->resultWin ? DARKGREEN : MAROON;
    CenterText(title, 190, 30, color);
    UiDrawText(TextFormat("第 %d 关   得分 %d", app->game.levelIndex + 1, stats->score),
               55, 242, 20, DARKBLUE);
    UiDrawText(TextFormat("命中率 %.1f%%   （%d / %d）", accuracy, stats->hits, stats->shots),
               55, 272, 18, DARKGRAY);
    UiDrawText(TextFormat("用时 %.1f 秒", stats->seconds), 55, 300, 18, DARKGRAY);
    UiDrawTextWrapped(app->saveNote, 55, 330, 370, 14, app->saveFailed ? MAROON : DARKGREEN);
    if (HasNextLevel(app)) UiDrawText("N 进入下一关", 55, 420, 16, DARKGREEN);
    UiDrawText("R 重新挑战   回车 返回主菜单", 55, 450, 16, DARKGRAY);
}

static void DrawRanking(const App *app)
{
    CenterText("排行榜 · 前十名", 40, 30, DARKBLUE);
    if (app->ranking.count == 0) {
        CenterText("暂无成绩，完成一局游戏后查看排行", 240, 17, GRAY);
    } else {
        UiDrawText("名次", 24, 96, 16, GRAY);
        UiDrawText("关卡", 86, 96, 16, GRAY);
        UiDrawText("得分", 198, 96, 16, GRAY);
        UiDrawText("命中率", 278, 96, 16, GRAY);
        UiDrawText("用时", 390, 96, 16, GRAY);
        DrawRectangle(24, 120, 432, 2, LIGHTGRAY);
        for (int i = 0; i < app->ranking.count; i++) {
            const ScoreEntry *entry = &app->ranking.items[i];
            int y = 132 + i * 34;
            UiDrawText(TextFormat("%d", i + 1), 30, y, 17, DARKBLUE);
            const char *level = entry->level == 5 ? "自定义" : TextFormat("第%d关", entry->level);
            UiDrawText(level, 86, y, 16, DARKBLUE);
            const char *score = TextFormat("%d", entry->score);
            UiDrawText(score, 242 - UiMeasureText(score, 17), y, 17, DARKBLUE);
            const char *accuracy = TextFormat("%.1f%%", RankingAccuracy(entry));
            UiDrawText(accuracy, 336 - UiMeasureText(accuracy, 17), y, 17, DARKBLUE);
            const char *seconds = TextFormat("%.1f秒", entry->seconds);
            UiDrawText(seconds, 454 - UiMeasureText(seconds, 17), y, 17, DARKBLUE);
        }
    }
    CenterText("Esc 返回主菜单", 588, 16, DARKGRAY);
    if (app->rankingNote[0]) UiDrawTextWrapped(app->rankingNote, 20, 510, 440, 14, MAROON);
}

static void DrawPerf(const App *app)
{
    DrawWorld(app);
    PerfDrawHud(&app->game, &app->perf);
    if (app->perfCsvFailed) {
        UiDrawText("性能数据保存失败，请检查 data 目录", 16, 268, 14, MAROON);
    }
}

/* ---------------- 流程控制 ---------------- */

static int OpenLevel(App *app, int index)
{
    if (!LevelStart(&app->game, index, app->levelError, sizeof app->levelError)) {
        app->levelReady = 0;
        app->screen = SCREEN_SELECT;
        return 0;
    }
    app->levelError[0] = '\0';
    app->levelReady = 1;
    app->resultSaved = 0;
    app->saveFailed = 0;
    app->saveNote[0] = '\0';
    app->editorLevel = index;
    app->screen = SCREEN_PLAYING;
    return 1;
}

static void EnterResult(App *app, int win)
{
    app->screen = SCREEN_RESULT;
    app->resultWin = win;
    if (app->resultSaved) return;

    Ranking candidate = app->ranking;
    ScoreEntry entry;
    entry.level = app->game.levelIndex + 1;
    entry.score = app->game.stats.score;
    entry.shots = app->game.stats.shots;
    entry.hits = app->game.stats.hits;
    entry.seconds = app->game.stats.seconds;

    int placed = RankingAdd(&candidate, &entry);
    char error[160] = {0};
    if (RankingSave(&candidate, RANKING_TMP_PATH, RANKING_PATH, error, sizeof error)) {
        app->ranking = candidate;
        app->saveFailed = 0;
        app->rankingNote[0] = '\0';
        snprintf(app->saveNote, sizeof app->saveNote, "%s",
                 placed ? "成绩已保存，进入前十名。" : "本局成绩未进入前十名。");
    } else {
        app->saveFailed = 1;
        snprintf(app->saveNote, sizeof app->saveNote, "保存失败，%.120s", error);
    }
    app->resultSaved = 1;
}

static void StartPerf(App *app)
{
    PerfReset(&app->perf, &app->game);
    app->perfCsvFailed = 0;
    app->levelReady = 1;
    app->screen = SCREEN_PERF;
}

static void OpenEditor(App *app)
{
    EditorOpen(&app->editor, LevelPath(app->editorLevel));
    app->playWindowWidth = GetScreenWidth();
    app->playWindowHeight = GetScreenHeight();
    int monitor = GetCurrentMonitor();
    float scale = fminf(1.0f, fminf((GetMonitorWidth(monitor) - 120.0f) / EDITOR_WIDTH,
                                   (GetMonitorHeight(monitor) - 180.0f) / EDITOR_HEIGHT));
    scale = fmaxf(0.5f, scale);
    int width = (int)(EDITOR_WIDTH * scale);
    int height = (int)(EDITOR_HEIGHT * scale);
    Vector2 position = GetMonitorPosition(monitor);
    SetWindowSize(width, height);
    SetWindowPosition((int)position.x + (GetMonitorWidth(monitor) - width) / 2,
                      (int)position.y + (GetMonitorHeight(monitor) - height) / 2);
    app->screen = SCREEN_EDITOR;
}

static void CloseEditor(App *app)
{
    SetWindowSize(app->playWindowWidth, app->playWindowHeight);
    int monitor = GetCurrentMonitor();
    Vector2 position = GetMonitorPosition(monitor);
    SetWindowPosition((int)position.x + (GetMonitorWidth(monitor) - app->playWindowWidth) / 2,
                      (int)position.y + (GetMonitorHeight(monitor) - app->playWindowHeight) / 2);
    app->levelError[0] = '\0';
    app->screen = SCREEN_SELECT;
}

static Rectangle ScreenViewport(int width, int height)
{
    float scale = fminf((float)GetScreenWidth() / width, (float)GetScreenHeight() / height);
    return (Rectangle){(GetScreenWidth() - width * scale) * 0.5f,
                       (GetScreenHeight() - height * scale) * 0.5f,
                       width * scale, height * scale};
}

int main(int argc, char **argv)
{
    /* game.exe --perf：直接跑性能测试，采样结束写 data/perf.csv 后自动退出 */
    /* --perf-uncapped：同一场景但不锁 60 帧，用来判断显卡/代码是否有余量 */
    int uncapped = argc > 1 && strcmp(argv[1], "--perf-uncapped") == 0;
    int autoPerf = uncapped || (argc > 1 && strcmp(argv[1], "--perf") == 0);
    int quit = 0;
    /* 双击 dist\game.exe 时工作目录是 dist，找不到 assets：
       依次尝试当前目录、exe 所在目录、exe 上一级目录，找到 assets/levels 就切过去。 */
    if (!DirectoryExists("assets/levels")) {
        const char *appDir = GetApplicationDirectory();
        char parent[1024];
        snprintf(parent, sizeof parent, "%s..", appDir);
        const char *candidates[2] = {appDir, parent};
        for (int i = 0; i < 2; i++) {
            char probe[1100];
            snprintf(probe, sizeof probe, "%s/assets/levels", candidates[i]);
            if (DirectoryExists(probe)) {
                ChangeDirectory(candidates[i]);
                break;
            }
        }
    }

    App app;
    memset(&app, 0, sizeof app);
    RankingInit(&app.ranking);
    RankingLoad(&app.ranking, RANKING_PATH, app.rankingNote, sizeof app.rankingNote);
    app.screen = SCREEN_MENU;
    app.editorLevel = 0;

    InitWindow(SCREEN_W, SCREEN_H, "飞机大战");
    if (!UiTextInit()) {
        CloseWindow();
        return 1;
    }
    /* 贴图图集：失败时各模块自动退回几何图形，游戏仍可运行 */
    if (!SpritesInit()) TraceLog(LOG_WARNING, "Sprite atlas failed, using fallback shapes.");
    SetExitKey(KEY_NULL);
    SetTargetFPS(uncapped ? 0 : 60);

    int monitor = GetCurrentMonitor();
    float fitW = ((float)GetMonitorWidth(monitor) - 120.0f) / (float)SCREEN_W;
    float fitH = ((float)GetMonitorHeight(monitor) - 180.0f) / (float)SCREEN_H;
    float windowScale = fminf(fitW, fitH);
    if (windowScale > 2.5f) windowScale = 2.5f;
    if (windowScale < 1.0f) windowScale = 1.0f;
    int winWidth = (int)(SCREEN_W * windowScale);
    int winHeight = (int)(SCREEN_H * windowScale);
    SetWindowSize(winWidth, winHeight);
    SetWindowMinSize(SCREEN_W / 2, SCREEN_H / 2);
    SetWindowState(FLAG_WINDOW_RESIZABLE);

    int posX = (GetMonitorWidth(monitor) - winWidth) / 2;
    int posY = (GetMonitorHeight(monitor) - winHeight) / 2 - 40;
    if (posX < 0) posX = 0;
    if (posY < 0) posY = 0;
    SetWindowPosition(posX, posY);

    RenderTexture2D target = LoadRenderTexture(SCREEN_W, SCREEN_H);
    SetTextureFilter(target.texture, TEXTURE_FILTER_BILINEAR);
    RenderTexture2D editorTarget = LoadRenderTexture(EDITOR_WIDTH, EDITOR_HEIGHT);
    SetTextureFilter(editorTarget.texture, TEXTURE_FILTER_BILINEAR);

    if (autoPerf) StartPerf(&app);

    while (!WindowShouldClose() && !quit) {
        double frameStart = GetTime();
        float dt = GetFrameTime();
        if (!isfinite(dt) || dt < 0.0f) dt = 0.0f;
        if (dt > 0.1f) dt = 0.1f;

        switch (app.screen) {
            case SCREEN_MENU:
                if (IsKeyPressed(KEY_ENTER)) {
                    app.levelError[0] = '\0';
                    app.screen = SCREEN_SELECT;
                } else if (IsKeyPressed(KEY_R)) {
                    app.screen = SCREEN_RANKING;
                } else if (IsKeyPressed(KEY_E)) {
                    OpenEditor(&app);
                } else if (IsKeyPressed(KEY_F9)) {
                    StartPerf(&app);
                }
                break;

            case SCREEN_SELECT: {
                int wanted = -1;
                if (IsKeyPressed(KEY_ONE)) wanted = 0;
                else if (IsKeyPressed(KEY_TWO)) wanted = 1;
                else if (IsKeyPressed(KEY_THREE)) wanted = 2;
                else if (IsKeyPressed(KEY_FOUR)) wanted = 3;
                else if (IsKeyPressed(KEY_FIVE)) wanted = CUSTOM_LEVEL_INDEX;
                if (wanted >= 0) OpenLevel(&app, wanted);
                else if (IsKeyPressed(KEY_ESCAPE)) app.screen = SCREEN_MENU;
                break;
            }

            case SCREEN_PLAYING:
                if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_P)) {
                    app.game.state = LEVEL_PAUSED;
                    app.screen = SCREEN_PAUSED;
                    break;
                }
                if (!app.levelReady) break;
                LevelUpdate(&app.game, dt);
                if (app.game.state == LEVEL_CLEARED) EnterResult(&app, 1);
                else if (app.game.state == LEVEL_FAILED) EnterResult(&app, 0);
                break;

            case SCREEN_PAUSED:
                if (IsKeyPressed(KEY_P) || IsKeyPressed(KEY_ESCAPE)) {
                    app.game.state = LEVEL_RUNNING;
                    app.screen = SCREEN_PLAYING;
                } else if (IsKeyPressed(KEY_M)) {
                    app.screen = SCREEN_MENU;
                }
                break;

            case SCREEN_RESULT:
                if (IsKeyPressed(KEY_R)) {
                    OpenLevel(&app, app.game.levelIndex);
                } else if (HasNextLevel(&app) && IsKeyPressed(KEY_N)) {
                    OpenLevel(&app, app.game.levelIndex + 1);
                } else if (IsKeyPressed(KEY_ENTER)) {
                    app.screen = SCREEN_MENU;
                }
                break;

            case SCREEN_RANKING:
                if (IsKeyPressed(KEY_ESCAPE)) app.screen = SCREEN_MENU;
                break;

            case SCREEN_PERF:
                if (IsKeyPressed(KEY_F10)) {
                    app.screen = SCREEN_MENU;
                    break;
                }
                PerfUpdate(&app.game, dt);
                if (PerfRecordFrame(&app.perf, dt, PerfVisibleBullets(&app.game.pools))) {
                    if (!PerfSaveCsv(&app.perf, "data/perf.csv")) app.perfCsvFailed = 1;
                    if (autoPerf) quit = 1;
                }
                break;

            case SCREEN_EDITOR: {
                if (IsKeyPressed(KEY_E) || IsKeyPressed(KEY_ESCAPE)) {
                    CloseEditor(&app);
                    break;
                }
                Rectangle viewport = ScreenViewport(EDITOR_WIDTH, EDITOR_HEIGHT);
                if (viewport.width > 0 && viewport.height > 0) {
                    Vector2 mouse = GetMousePosition();
                    mouse.x = (mouse.x - viewport.x) * EDITOR_WIDTH / viewport.width;
                    mouse.y = (mouse.y - viewport.y) * EDITOR_HEIGHT / viewport.height;
                    EditorUpdate(&app.editor, mouse);
                }
                break;
            }
        }

        RenderTexture2D frame = app.screen == SCREEN_EDITOR ? editorTarget : target;
        BeginTextureMode(frame);
        ClearBackground(RAYWHITE);
        switch (app.screen) {
            case SCREEN_MENU:    DrawMenu(&app);           break;
            case SCREEN_SELECT:  DrawSelect(&app);         break;
            case SCREEN_PLAYING: DrawWorld(&app);          break;
            case SCREEN_PAUSED:  DrawPaused(&app);         break;
            case SCREEN_RESULT:  DrawResult(&app);         break;
            case SCREEN_RANKING: DrawRanking(&app);        break;
            case SCREEN_PERF:    DrawPerf(&app);           break;
            case SCREEN_EDITOR:  EditorDraw(&app.editor);  break;
        }
        EndTextureMode();

        BeginDrawing();
        ClearBackground(BLACK);
        Rectangle source = {0.0f, 0.0f, (float)frame.texture.width, -(float)frame.texture.height};
        Rectangle dest = ScreenViewport(frame.texture.width, frame.texture.height);
        DrawTexturePro(frame.texture, source, dest, (Vector2){0.0f, 0.0f}, 0.0f, WHITE);
        if (app.screen == SCREEN_PERF) PerfRecordWork(&app.perf, (float)(GetTime() - frameStart));
        EndDrawing();
    }

    UnloadRenderTexture(editorTarget);
    UnloadRenderTexture(target);
    EditorClose(&app.editor);
    SpritesClose();
    UiTextClose();
    CloseWindow();
    return 0;
}
