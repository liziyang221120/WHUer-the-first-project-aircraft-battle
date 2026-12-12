#include "raylib.h"
#include "collision.h"
#include "level.h"
#include "perf.h"
#include "ranking.h"
#include "editor.h"
#include "ui_text.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

/* 编辑器窗口尺寸；其余界面使用 GAME_WIDTH x GAME_HEIGHT。 */
enum { EDITOR_WIDTH = 1024, EDITOR_HEIGHT = 720 };

/* 前五关为固定关卡 + 自定义关卡（编辑器导出的 custom.txt）。 */
enum { CUSTOM_LEVEL_INDEX = LEVEL_COUNT - 1, LAST_STORY_LEVEL = 3 };

/* 界面状态，绘制部分按这个枚举 switch。 */
typedef enum {
    SCREEN_MENU,
    SCREEN_SELECT,
    SCREEN_PLAYING,
    SCREEN_PAUSED,
    SCREEN_RESULT,
    SCREEN_RANKING,
    SCREEN_PERF,
    SCREEN_EDITOR
} Screen;

typedef struct {
    Screen screen;
    GameSession game;
    int levelReady;
    char levelError[200];

    Ranking ranking;
    char rankingNote[200];

    int resultWin;
    int resultSaved;          /* 本局是否已写榜，防止结算页每帧重复保存 */
    int saveFailed;
    char saveNote[160];

    PerfStats perf;
    int perfCsvFailed;

    LevelEditor editor;
    int editorLevel;          /* 打开编辑器时载入的关卡下标 */
    int playWindowWidth, playWindowHeight;
} App;

static void CenterText(const char *text, int y, int size, Color color)
{
    UiDrawText(text, (GAME_WIDTH - UiMeasureText(text, size)) / 2, y, size, color);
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

    CenterText(TextFormat("编辑器将载入  %s", LevelName(app->editorLevel)),
               424, 14, GRAY);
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
    CenterText(TextFormat("按 1-%d 开始游戏，Esc 返回主菜单", LEVEL_COUNT),
               440, 16, DARKGRAY);
    CenterText("第 5 关使用编辑器保存的自定义关卡",
               466, 13, GRAY);

    if (app->levelError[0]) {
        DrawRectangle(14, 496, 452, 130, (Color){255, 229, 229, 255});
        DrawRectangleLines(14, 496, 452, 130, MAROON);
        UiDrawText("关卡加载失败，请根据提示修改配置后重试", 22, 502, 13, MAROON);
        UiDrawTextWrapped(app->levelError, 22, 526, 432, 14, MAROON);
    }
}

/* HUD 只画状态栏文字，背景条由调用方先画，避免遮住飞机和敌机。 */
static void DrawPlayHud(const GameSession *game)
{
    const CombatStats *stats = &game->stats;
    const Player *player = &game->player;
    float accuracy = stats->shots > 0
                     ? 100.0f * (float)stats->hits / (float)stats->shots : 0.0f;

    UiDrawText(LevelName(game->levelIndex), 10, 4, 18, DARKBLUE);
    UiDrawText(TextFormat("得分 %d   用时 %.1f秒   命中率 %.1f%%",
                        stats->score, stats->seconds, accuracy),
             10, 24, 16, DARKGRAY);
    UiDrawText(TextFormat("生命 %d   火力 %d级   护盾 %s",
                        player->lives, player->fireLevel, player->shield ? "已开启" : "无"),
             10, 42, 16, DARKGRAY);
    UiDrawText(TextFormat("波次 %d/%d   敌机 %d   子弹 %d",
                        game->waves.spawnedCount, game->waves.count,
                        game->enemies.enemyCount, game->bullets.count),
             10, 60, 14, DARKGRAY);
    UiDrawText("方向键移动 / 空格射击 / P 或 Esc 暂停", 10, 78, 14, GRAY);

    /* Boss 血条：底槽固定 360 宽，填充按 hp/maxHp 计算并限制在 0..360。 */
    const Enemy *boss = EnemyFindBoss(&game->enemies);
    if (boss) {
        float filled = boss->maxHp > 0
                       ? 360.0f * (float)boss->hp / (float)boss->maxHp : 0.0f;
        if (filled < 0.0f) filled = 0.0f;
        if (filled > 360.0f) filled = 360.0f;
        Color color = boss->raging ? RED : PURPLE;
        const char *attack = boss->attackStep == 0 ? "入场中"
                             : ((boss->attackStep - 1) % 2 == 0 ? "散射弹幕" : "瞄准射击");
        UiDrawText(TextFormat("首领 %d/%d   %s   %s", boss->hp, boss->maxHp,
                            boss->raging ? "狂暴" : "普通", attack),
                 60, 96, 14, color);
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
    DrawRectangle(0, 0, GAME_WIDTH, 118, (Color){239, 243, 249, 240});
    EnemySystemDraw(&app->game.enemies);
    BulletDrawAll(&app->game.bullets);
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
    const CombatStats *stats = &app->game.stats;
    float accuracy = stats->shots > 0
                     ? 100.0f * (float)stats->hits / (float)stats->shots : 0.0f;

    DrawWorld(app);
    DrawRectangle(25, 174, 430, 310, (Color){225, 232, 245, 250});
    DrawRectangleLines(25, 174, 430, 310, GRAY);

    const char *title = app->resultWin ? "关卡通关" : "游戏结束";
    Color color = app->resultWin ? DARKGREEN : MAROON;
    CenterText(title, 190, 30, color);

    UiDrawText(TextFormat("第 %d 关   得分 %d", app->game.levelIndex + 1,
                        stats->score), 55, 242, 20, DARKBLUE);
    UiDrawText(TextFormat("命中率 %.1f%%   （%d / %d）", accuracy, stats->hits,
                        stats->shots), 55, 272, 18, DARKGRAY);
    UiDrawText(TextFormat("用时 %.1f 秒", stats->seconds), 55, 300, 18, DARKGRAY);
    UiDrawTextWrapped(app->saveNote, 55, 330, 370, 14,
                      app->saveFailed ? MAROON : DARKGREEN);
    if (HasNextLevel(app)) {
        UiDrawText("N 进入下一关", 55, 420, 16, DARKGREEN);
    }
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
            const char *level = entry->level == 5 ? "自定义" :
                                TextFormat("第%d关", entry->level);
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
    if (app->rankingNote[0]) {
        UiDrawTextWrapped(app->rankingNote, 20, 510, 440, 14, MAROON);
    }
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

/* 开一局：先读配置，成功才重置并进入游戏；失败停在选关页显示原因。 */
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

/* 首次进入结算时写一次榜：先写临时文件，成功才替换正式文件。
   失败保留原榜单，只在结算页提示。 */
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

/* 编辑器用更大的窗口；退出时恢复游戏窗口并回到选关页，方便按 5 试玩。 */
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

int main(void)
{
    App app = {0};
    RankingInit(&app.ranking);
    RankingLoad(&app.ranking, RANKING_PATH, app.rankingNote, sizeof app.rankingNote);
    app.screen = SCREEN_MENU;
    app.editorLevel = 0;

    InitWindow(GAME_WIDTH, GAME_HEIGHT, "飞机大战");
    if (!UiTextInit()) {
        CloseWindow();
        return 1;
    }
    SetExitKey(KEY_NULL);
    SetTargetFPS(60);

    /* 逻辑画面固定 480x640，窗口按显示器可用高度放大显示。
       所有绘制先画进 renderTarget，最后等比缩放贴到窗口，逻辑坐标完全不变。
       窗口尺寸按物理像素给（raylib 拿到的就是物理值），留出标题栏和任务栏的余量。 */
    int monitor = GetCurrentMonitor();
    float fitW = ((float)GetMonitorWidth(monitor) - 120.0f) / (float)GAME_WIDTH;
    float fitH = ((float)GetMonitorHeight(monitor) - 180.0f) / (float)GAME_HEIGHT;
    float windowScale = fminf(fitW, fitH);
    if (windowScale > 2.5f) windowScale = 2.5f;
    if (windowScale < 1.0f) windowScale = 1.0f;
    int winWidth = (int)(GAME_WIDTH * windowScale);
    int winHeight = (int)(GAME_HEIGHT * windowScale);
    SetWindowSize(winWidth, winHeight);
    SetWindowMinSize(GAME_WIDTH / 2, GAME_HEIGHT / 2);
    SetWindowState(FLAG_WINDOW_RESIZABLE);

    /* 屏幕正中偏上摆放，避免放大后跑到屏幕外。 */
    int posX = (GetMonitorWidth(monitor) - winWidth) / 2;
    int posY = (GetMonitorHeight(monitor) - winHeight) / 2 - 40;
    if (posX < 0) posX = 0;
    if (posY < 0) posY = 0;
    SetWindowPosition(posX, posY);

    RenderTexture2D target = LoadRenderTexture(GAME_WIDTH, GAME_HEIGHT);
    SetTextureFilter(target.texture, TEXTURE_FILTER_BILINEAR);
    RenderTexture2D editorTarget = LoadRenderTexture(EDITOR_WIDTH, EDITOR_HEIGHT);
    SetTextureFilter(editorTarget.texture, TEXTURE_FILTER_BILINEAR);

    while (!WindowShouldClose()) {
        float dt = GetFrameTime();
        if (!isfinite(dt) || dt < 0.0f) dt = 0.0f;
        if (dt > 0.1f) dt = 0.1f;

        /* 界面输入：切状态的那一帧把更新让开，下一帧再恢复游戏更新。 */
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

            case SCREEN_PLAYING: {
                if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_P)) {
                    LevelTogglePause(&app.game);
                    app.screen = SCREEN_PAUSED;
                    break;
                }
                if (!app.levelReady) break;
                PlayerInput input = {
                    .dx = (float)(IsKeyDown(KEY_RIGHT) - IsKeyDown(KEY_LEFT)),
                    .dy = (float)(IsKeyDown(KEY_DOWN) - IsKeyDown(KEY_UP)),
                    .shoot = IsKeyDown(KEY_SPACE)
                };
                LevelUpdate(&app.game, input, dt);
                if (app.game.state == LEVEL_CLEARED) {
                    EnterResult(&app, 1);
                } else if (app.game.state == LEVEL_FAILED) {
                    EnterResult(&app, 0);
                }
                break;
            }

            case SCREEN_PAUSED:
                if (IsKeyPressed(KEY_P) || IsKeyPressed(KEY_ESCAPE)) {
                    LevelTogglePause(&app.game);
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
                if (PerfRecordFrame(&app.perf, dt,
                                    PerfVisibleBullets(&app.game.bullets))) {
                    if (!PerfSaveCsv(&app.perf, "data/perf.csv")) {
                        app.perfCsvFailed = 1;
                    }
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
            case SCREEN_MENU:    DrawMenu(&app);            break;
            case SCREEN_SELECT:  DrawSelect(&app);          break;
            case SCREEN_PLAYING: DrawWorld(&app);           break;
            case SCREEN_PAUSED:  DrawPaused(&app);          break;
            case SCREEN_RESULT:  DrawResult(&app);          break;
            case SCREEN_RANKING: DrawRanking(&app);         break;
            case SCREEN_PERF:    DrawPerf(&app);            break;
            case SCREEN_EDITOR:  EditorDraw(&app.editor);   break;
        }
        EndTextureMode();

        /* 等比缩放居中，窗口比例不对时四周留黑边，不拉伸变形。 */
        BeginDrawing();
        ClearBackground(BLACK);
        Rectangle source = {0.0f, 0.0f, (float)frame.texture.width, -(float)frame.texture.height};
        Rectangle dest = ScreenViewport(frame.texture.width, frame.texture.height);
        DrawTexturePro(frame.texture, source, dest, (Vector2){0.0f, 0.0f}, 0.0f, WHITE);
        EndDrawing();
    }

    UnloadRenderTexture(editorTarget);
    UnloadRenderTexture(target);
    EditorClose(&app.editor);
    UiTextClose();
    CloseWindow();
    return 0;
}
