#include "raylib.h"
#include "collision.h"
#include "level.h"
#include "perf.h"
#include "ranking.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

/* 六个界面状态，绘制部分按这个枚举 switch。 */
typedef enum {
    SCREEN_MENU,
    SCREEN_SELECT,
    SCREEN_PLAYING,
    SCREEN_PAUSED,
    SCREEN_RESULT,
    SCREEN_RANKING,
    SCREEN_PERF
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
} App;

static void CenterText(const char *text, int y, int size, Color color)
{
    DrawText(text, (GAME_WIDTH - MeasureText(text, size)) / 2, y, size, color);
}

/* ---------------- 界面绘制 ---------------- */

static void DrawMenu(const App *app)
{
    CenterText("PLANE GAME", 120, 44, DARKBLUE);
    CenterText("Four levels and one boss", 176, 18, GRAY);

    DrawText("ENTER   select level", 120, 260, 22, DARKGRAY);
    DrawText("R       ranking", 120, 302, 22, DARKGRAY);
    DrawText("F9      performance test", 120, 344, 22, DARKGRAY);

    CenterText("Close the window (X) to quit", 430, 16, LIGHTGRAY);

    if (app->rankingNote[0]) {
        DrawText(app->rankingNote, 14, 600, 12, MAROON);
    }
}

static void DrawSelect(const App *app)
{
    CenterText("SELECT LEVEL", 56, 32, DARKBLUE);
    for (int i = 0; i < LEVEL_COUNT; i++) {
        int y = 140 + i * 66;
        DrawText(TextFormat("%d   %s", i + 1, LevelName(i)), 60, y, 22, DARKBLUE);
        DrawText(LevelPath(i), 96, y + 28, 12, GRAY);
    }
    CenterText("Press 1-4 to start   ESC back to menu", 448, 16, DARKGRAY);

    if (app->levelError[0]) {
        DrawRectangle(14, 496, 452, 66, (Color){255, 229, 229, 255});
        DrawRectangleLines(14, 496, 452, 66, MAROON);
        DrawText("Config error. Fix the file, then pick a level again.", 22, 502, 13, MAROON);
        DrawText(app->levelError, 22, 522, 11, MAROON);
    }
}

/* HUD 只画状态栏文字，背景条由调用方先画，避免遮住飞机和敌机。 */
static void DrawPlayHud(const GameSession *game)
{
    const CombatStats *stats = &game->stats;
    const Player *player = &game->player;
    float accuracy = stats->shots > 0
                     ? 100.0f * (float)stats->hits / (float)stats->shots : 0.0f;

    DrawText(LevelName(game->levelIndex), 10, 4, 18, DARKBLUE);
    DrawText(TextFormat("Score %d   Time %.1fs   Hit %.1f%%",
                        stats->score, stats->seconds, accuracy),
             10, 24, 16, DARKGRAY);
    DrawText(TextFormat("Lives %d   Fire %d   Shield %s",
                        player->lives, player->fireLevel, player->shield ? "ON" : "OFF"),
             10, 42, 16, DARKGRAY);
    DrawText(TextFormat("Waves %d/%d   Enemy %d   Bullets %d",
                        game->waves.spawnedCount, game->waves.count,
                        game->enemies.enemyCount, game->bullets.count),
             10, 60, 14, DARKGRAY);
    DrawText("Arrows move / SPACE fire / P or ESC pause", 10, 78, 14, GRAY);

    /* Boss 血条：底槽固定 360 宽，填充按 hp/maxHp 计算并限制在 0..360。 */
    const Enemy *boss = EnemyFindBoss(&game->enemies);
    if (boss) {
        float filled = boss->maxHp > 0
                       ? 360.0f * (float)boss->hp / (float)boss->maxHp : 0.0f;
        if (filled < 0.0f) filled = 0.0f;
        if (filled > 360.0f) filled = 360.0f;
        Color color = boss->raging ? RED : PURPLE;
        const char *attack = boss->attackStep == 0 ? "ENTERING"
                             : ((boss->attackStep - 1) % 2 == 0 ? "SPREAD" : "AIMED");
        DrawText(TextFormat("BOSS %d/%d   %s   %s", boss->hp, boss->maxHp,
                            boss->raging ? "RAGE" : "NORMAL", attack),
                 60, 96, 14, color);
        DrawRectangle(60, 112, 360, 6, LIGHTGRAY);
        DrawRectangle(60, 112, (int)filled, 6, color);
    }

    if (stats->pickupNoticeTime > 0.0f) {
        DrawText(TextFormat("Picked up: %s", DropName(stats->lastDrop)),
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
    CenterText("PAUSED", 262, 30, DARKBLUE);
    CenterText("P or ESC resume", 316, 18, DARKGRAY);
    CenterText("M back to menu", 346, 18, DARKGRAY);
    CenterText("Time, waves and collisions are frozen.", 372, 13, GRAY);
}

static void DrawResult(const App *app)
{
    const CombatStats *stats = &app->game.stats;
    float accuracy = stats->shots > 0
                     ? 100.0f * (float)stats->hits / (float)stats->shots : 0.0f;

    DrawWorld(app);
    DrawRectangle(25, 196, 430, 250, (Color){225, 232, 245, 250});
    DrawRectangleLines(25, 196, 430, 250, GRAY);

    const char *title = app->resultWin ? "LEVEL CLEAR" : "GAME OVER";
    Color color = app->resultWin ? DARKGREEN : MAROON;
    CenterText(title, 208, 30, color);

    DrawText(TextFormat("Level %d   Score %d", app->game.levelIndex + 1,
                        stats->score), 55, 254, 20, DARKBLUE);
    DrawText(TextFormat("Accuracy %.1f%%   (%d / %d)", accuracy, stats->hits,
                        stats->shots), 55, 284, 18, DARKGRAY);
    DrawText(TextFormat("Time %.1f s", stats->seconds), 55, 310, 18, DARKGRAY);
    DrawText(app->saveNote, 55, 340, 14, app->saveFailed ? MAROON : DARKGREEN);
    DrawText("R retry same level   ENTER menu", 55, 404, 16, DARKGRAY);
}

static void DrawRanking(const App *app)
{
    CenterText("RANKING   TOP 10", 40, 30, DARKBLUE);

    if (app->ranking.count == 0) {
        CenterText("No scores yet. Play a level to fill the board.", 240, 17, GRAY);
    } else {
        DrawText("Rank  Level      Score    Accuracy     Time", 24, 96, 14, GRAY);
        DrawRectangle(24, 116, 432, 2, LIGHTGRAY);
        for (int i = 0; i < app->ranking.count; i++) {
            const ScoreEntry *entry = &app->ranking.items[i];
            DrawText(TextFormat("%2d.    L%d   %8d    %6.1f%%   %6.1f s",
                                i + 1, entry->level, entry->score,
                                RankingAccuracy(entry), entry->seconds),
                     24, 128 + i * 34, 17, DARKBLUE);
        }
    }

    CenterText("ESC back to menu", 588, 16, DARKGRAY);
    if (app->rankingNote[0]) {
        DrawText(app->rankingNote, 20, 612, 12, MAROON);
    }
}

static void DrawPerf(const App *app)
{
    DrawWorld(app);
    PerfDrawHud(&app->game, &app->perf);
    if (app->perfCsvFailed) {
        DrawText("data/perf.csv write failed", 16, 268, 14, MAROON);
    }
}

/* ---------------- 流程控制 ---------------- */

/* 开一局：先让 B 读配置，成功才重置并进入游戏；失败停在选关页显示原因。 */
static int OpenLevel(App *app, int index)
{
    if (!LevelStart(&app->game, index, app->levelError, sizeof app->levelError)) {
        app->levelReady = 0;
        return 0;
    }
    app->levelReady = 1;
    app->resultSaved = 0;
    app->saveFailed = 0;
    app->saveNote[0] = '\0';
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
                 placed ? "Saved to ranking (top 10)." : "Saved; not in top 10.");
    } else {
        app->saveFailed = 1;
        snprintf(app->saveNote, sizeof app->saveNote, "Save failed: %.120s", error);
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

int main(void)
{
    App app = {0};
    RankingInit(&app.ranking);
    RankingLoad(&app.ranking, RANKING_PATH, app.rankingNote, sizeof app.rankingNote);
    app.screen = SCREEN_MENU;

    InitWindow(GAME_WIDTH, GAME_HEIGHT, "Plane Game");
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
        }

        BeginTextureMode(target);
        ClearBackground(RAYWHITE);
        switch (app.screen) {
            case SCREEN_MENU:    DrawMenu(&app);     break;
            case SCREEN_SELECT:  DrawSelect(&app);   break;
            case SCREEN_PLAYING: DrawWorld(&app);    break;
            case SCREEN_PAUSED:  DrawPaused(&app);   break;
            case SCREEN_RESULT:  DrawResult(&app);   break;
            case SCREEN_RANKING: DrawRanking(&app);  break;
            case SCREEN_PERF:    DrawPerf(&app);     break;
        }
        EndTextureMode();

        /* 等比缩放居中，窗口比例不对时四周留黑边，不拉伸变形。 */
        BeginDrawing();
        ClearBackground(BLACK);
        float scale = fminf((float)GetScreenWidth() / (float)GAME_WIDTH,
                            (float)GetScreenHeight() / (float)GAME_HEIGHT);
        Rectangle source = {0.0f, 0.0f, (float)GAME_WIDTH, -(float)GAME_HEIGHT};
        Rectangle dest = {(GetScreenWidth() - GAME_WIDTH * scale) * 0.5f,
                          (GetScreenHeight() - GAME_HEIGHT * scale) * 0.5f,
                          GAME_WIDTH * scale, GAME_HEIGHT * scale};
        DrawTexturePro(target.texture, source, dest, (Vector2){0.0f, 0.0f}, 0.0f, WHITE);
        EndDrawing();
    }

    UnloadRenderTexture(target);
    CloseWindow();
    return 0;
}