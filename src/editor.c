#include "editor.h"

#include "game_types.h"
#include "ui_text.h"
#include "raylib.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

enum {
    EDITOR_WIDTH = 1024,
    EDITOR_HEIGHT = 720,
    PREVIEW_X = 20,
    PREVIEW_Y = 58,
    PREVIEW_HEIGHT = 640,
    PANEL_X = 522,
    LIST_ROWS = 5
};

static const char *typeNames[ENEMY_TYPE_COUNT] = {
    "直线", "摆动", "追踪", "射击", "首领"
};

static const char *typeTokens[ENEMY_TYPE_COUNT] = {
    "LINE", "SINE", "CHASE", "SHOOT", "BOSS"
};

static const Color typeColors[ENEMY_TYPE_COUNT] = {
    RED, DARKGREEN, ORANGE, PURPLE, VIOLET
};

static Rectangle ButtonRect(float x, float y, float width, float height)
{
    return (Rectangle){x, y, width, height};
}
static int PointInRect(Vector2 point, Rectangle rect)
{
    return CheckCollisionPointRec(point, rect);
}

static EnemyWave *SelectedWave(LevelEditor *editor)
{
    if (editor->selected < 0 || editor->selected >= editor->waves.count) return NULL;
    return &editor->waves.items[editor->selected];
}

static void SetStatus(LevelEditor *editor, const char *message, int isError)
{
    snprintf(editor->status, sizeof editor->status, "%s", message);
    editor->statusIsError = isError;
}

void EditorOpen(LevelEditor *editor, const char *levelPath)
{
    memset(editor, 0, sizeof *editor);
    if (!WaveLoad(&editor->waves, levelPath, editor->status, sizeof editor->status)) {
        editor->waves = (WaveSet){0};
        editor->statusIsError = 1;
    } else {
        editor->selected = editor->waves.count > 0 ? 0 : -1;
        SetStatus(editor, "先选择波次，再点击左侧画面摆放敌机。", 0);
    }
}

void EditorClose(LevelEditor *editor)
{
    memset(editor, 0, sizeof *editor);
}

static void AddWave(LevelEditor *editor)
{
    if (editor->waves.count >= WAVE_CAP) {
        SetStatus(editor, "最多只能添加 128 波。", 1);
        return;
    }
    int insertAt = editor->waves.count;
    float newTime = 0;
    if (insertAt > 0) {
        EnemyWave *last = &editor->waves.items[insertAt - 1];
        newTime = last->time + 3.0f;
        if (last->type == ENEMY_BOSS) {
            insertAt--;
            newTime = editor->waves.items[insertAt].time;
        }
    }
    for (int i = editor->waves.count; i > insertAt; i--) {
        editor->waves.items[i] = editor->waves.items[i - 1];
    }
    editor->waves.items[insertAt] = (EnemyWave){
        .time = newTime,
        .type = ENEMY_LINE,
        .x = GAME_WIDTH / 2.0f,
        .y = -20,
        .speed = 60,
        .count = 1,
        .spacing = 0
    };
    editor->waves.count++;
    editor->waves.totalEnemies++;
    editor->selected = insertAt;
    if (editor->waves.count > LIST_ROWS) editor->listOffset = editor->waves.count - LIST_ROWS;
    SetStatus(editor, "已新增波次：点击左侧画面设置位置。", 0);
}

static int ValidateWaves(const WaveSet *waves, char *error, size_t errorSize)
{
    if (waves->count == 0) {
        snprintf(error, errorSize, "请至少添加一波敌机。");
        return 0;
    }
    int hasBoss = 0;
    for (int i = 0; i < waves->count; i++) {
        const EnemyWave *wave = &waves->items[i];
        float lastX = wave->x + (wave->count - 1) * wave->spacing;
        if (!isfinite(wave->time) || !isfinite(wave->x) || !isfinite(wave->y) ||
            !isfinite(wave->speed) || !isfinite(wave->spacing) ||
            wave->time < 0 || wave->x < 20 || wave->x > GAME_WIDTH - 20 ||
            wave->y < -100 || wave->y > GAME_HEIGHT - 20 ||
            wave->speed < 1 || wave->speed > 400 ||
            wave->count < 1 || wave->count > 32 ||
            wave->spacing < 0 || !isfinite(lastX) || lastX > GAME_WIDTH - 20) {
            snprintf(error, errorSize, "第 %d 波参数超出范围，请检查时间、位置、速度和队形。", i + 1);
            return 0;
        }
        if (i > 0 && wave->time < waves->items[i - 1].time) {
            snprintf(error, errorSize, "出场时间必须从早到晚排列，请调整各波时间。");
            return 0;
        }
        if (hasBoss) {
            snprintf(error, errorSize, "首领必须放在最后一波。");
            return 0;
        }
        if (wave->type == ENEMY_BOSS) {
            if (wave->count != 1 || wave->spacing != 0 || wave->y > BOSS_HOLD_Y) {
                snprintf(error, errorSize, "首领只能有 1 架、间距为 0，位置不能低于停留线。");
                return 0;
            }
            hasBoss = 1;
        }
    }
    return 1;
}

static void ExportWaves(LevelEditor *editor)
{
    char error[180];
    if (!ValidateWaves(&editor->waves, error, sizeof error)) {
        SetStatus(editor, error, 1);
        return;
    }
    const char *path = "assets/levels/custom.txt";
    FILE *file = fopen(path, "w");
    if (file == NULL) {
        snprintf(error, sizeof error, "无法保存 %s，请检查关卡目录。", path);
        SetStatus(editor, error, 1);
        return;
    }
    int ok = fprintf(file, "# time TYPE x y speed count spacing\n") >= 0;
    for (int i = 0; ok && i < editor->waves.count; i++) {
        const EnemyWave *wave = &editor->waves.items[i];
        ok = fprintf(file, "%.2f %s %.2f %.2f %.2f %d %.2f\n",
                     wave->time, typeTokens[wave->type], wave->x, wave->y,
                     wave->speed, wave->count, wave->spacing) >= 0;
    }
    if (fclose(file) != 0) ok = 0;
    if (!ok) {
        snprintf(error, sizeof error, "写入 %s 失败。", path);
        SetStatus(editor, error, 1);
        return;
    }
    snprintf(error, sizeof error, "已保存到 custom.txt。按 E 返回，按 5 试玩。");
    SetStatus(editor, error, 0);
}

static void RemoveSelected(LevelEditor *editor)
{
    if (editor->selected < 0 || editor->selected >= editor->waves.count) return;
    int removedCount = editor->waves.items[editor->selected].count;
    for (int i = editor->selected; i < editor->waves.count - 1; i++) {
        editor->waves.items[i] = editor->waves.items[i + 1];
    }
    editor->waves.count--;
    editor->waves.totalEnemies -= removedCount;
    if (editor->waves.count == 0) editor->selected = -1;
    else if (editor->selected >= editor->waves.count) editor->selected = editor->waves.count - 1;
    if (editor->listOffset > editor->waves.count - LIST_ROWS) {
        editor->listOffset = editor->waves.count > LIST_ROWS ? editor->waves.count - LIST_ROWS : 0;
    }
    SetStatus(editor, "已删除选中波次。", 0);
}

static void DrawFormation(EnemyType type, float x, float y, Color color, int selected)
{
    int px = PREVIEW_X + (int)x;
    int py = PREVIEW_Y + (int)((y + 100) * PREVIEW_HEIGHT / 720.0f);
    if (selected) DrawCircleLines(px, py, type == ENEMY_BOSS ? 23 : 17, color);
    switch (type) {
        case ENEMY_LINE: DrawRectangle(px - 10, py - 10, 20, 20, color); break;
        case ENEMY_SINE: DrawCircle(px, py, 11, color); break;
        case ENEMY_CHASE:
            DrawTriangle((Vector2){(float)px, (float)py + 12},
                         (Vector2){(float)px + 12, (float)py - 10},
                         (Vector2){(float)px - 12, (float)py - 10}, color);
            break;
        case ENEMY_SHOOT:
            DrawCircle(px, py, 12, color);
            DrawCircleLines(px, py, 15, color);
            break;
        case ENEMY_BOSS:
            DrawRectangle(px - 27, py - 11, 54, 22, color);
            DrawCircle(px, py, 18, color);
            DrawCircle(px, py, 7, DARKPURPLE);
            break;
        default: break;
    }
}

typedef enum {
    FIELD_TIME,
    FIELD_X,
    FIELD_Y,
    FIELD_SPEED,
    FIELD_COUNT,
    FIELD_SPACING
} EditorNumericField;

static void AdjustField(LevelEditor *editor, EditorNumericField field, float amount)
{
    EnemyWave *wave = SelectedWave(editor);
    if (wave == NULL) return;
    switch (field) {
        case FIELD_TIME:
            wave->time += amount;
            if (wave->time < 0) wave->time = 0;
            for (int i = editor->selected; i > 0 &&
                 editor->waves.items[i].time < editor->waves.items[i - 1].time; i--) {
                EnemyWave previous = editor->waves.items[i - 1];
                editor->waves.items[i - 1] = editor->waves.items[i];
                editor->waves.items[i] = previous;
                editor->selected = i - 1;
            }
            for (int i = editor->selected; i + 1 < editor->waves.count &&
                 editor->waves.items[i].time > editor->waves.items[i + 1].time; i++) {
                EnemyWave next = editor->waves.items[i + 1];
                editor->waves.items[i + 1] = editor->waves.items[i];
                editor->waves.items[i] = next;
                editor->selected = i + 1;
            }
            if (editor->selected < editor->listOffset) editor->listOffset = editor->selected;
            if (editor->selected >= editor->listOffset + LIST_ROWS)
                editor->listOffset = editor->selected - LIST_ROWS + 1;
            break;
        case FIELD_X:
            wave->x += amount;
            if (wave->x < 20) wave->x = 20;
            {
                float maxX = GAME_WIDTH - 20 - (wave->count - 1) * wave->spacing;
                if (maxX < 20) maxX = 20;
                if (wave->x > maxX) wave->x = maxX;
            }
            break;
        case FIELD_Y:
            wave->y += amount;
            if (wave->y < -100) wave->y = -100;
            if (wave->y > GAME_HEIGHT - 20) wave->y = GAME_HEIGHT - 20;
            if (wave->type == ENEMY_BOSS && wave->y > BOSS_HOLD_Y) wave->y = BOSS_HOLD_Y;
            break;
        case FIELD_SPEED:
            wave->speed += amount;
            if (wave->speed < 1) wave->speed = 1;
            if (wave->speed > 400) wave->speed = 400;
            break;
        case FIELD_COUNT: {
            int oldCount = wave->count;
            wave->count += (int)amount;
            if (wave->count < 1) wave->count = 1;
            if (wave->count > 32) wave->count = 32;
            if (wave->type == ENEMY_BOSS) wave->count = 1;
            {
                float maxX = GAME_WIDTH - 20 - (wave->count - 1) * wave->spacing;
                if (maxX >= 20 && wave->x > maxX) wave->x = maxX;
            }
            editor->waves.totalEnemies += wave->count - oldCount;
            break;
        }
        case FIELD_SPACING:
            wave->spacing += amount;
            if (wave->spacing < 0) wave->spacing = 0;
            if (wave->type == ENEMY_BOSS) wave->spacing = 0;
            if (wave->x + (wave->count - 1) * wave->spacing > GAME_WIDTH - 20) {
                wave->spacing = wave->count > 1 ?
                    (GAME_WIDTH - 20 - wave->x) / (wave->count - 1) : 0;
            }
            break;
    }
}

void EditorUpdate(LevelEditor *editor, Vector2 mouse)
{
    float wheel = GetMouseWheelMove();
    if (wheel != 0 && PointInRect(mouse, ButtonRect(PANEL_X, 458, 480, 148))) {
        int maxOffset = editor->waves.count > LIST_ROWS ? editor->waves.count - LIST_ROWS : 0;
        editor->listOffset -= (int)wheel;
        if (editor->listOffset < 0) editor->listOffset = 0;
        if (editor->listOffset > maxOffset) editor->listOffset = maxOffset;
    }

    if (!IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) return;

    if (PointInRect(mouse, ButtonRect(PANEL_X, 94, 150, 34))) {
        AddWave(editor);
        return;
    }
    if (PointInRect(mouse, ButtonRect(PANEL_X + 160, 94, 150, 34))) {
        RemoveSelected(editor);
        return;
    }
    if (PointInRect(mouse, ButtonRect(PANEL_X, 632, 465, 42))) {
        ExportWaves(editor);
        return;
    }
    if (mouse.x >= PREVIEW_X && mouse.x < PREVIEW_X + GAME_WIDTH &&
        mouse.y >= PREVIEW_Y && mouse.y < PREVIEW_Y + PREVIEW_HEIGHT) {
        EnemyWave *wave = SelectedWave(editor);
        if (wave != NULL) {
            wave->x = mouse.x - PREVIEW_X;
            if (wave->x < 20) wave->x = 20;
            float maxX = GAME_WIDTH - 20 - (wave->count - 1) * wave->spacing;
            if (maxX < 20) maxX = 20;
            if (wave->x > maxX) wave->x = maxX;
            wave->y = (mouse.y - PREVIEW_Y) * 720.0f / PREVIEW_HEIGHT - 100;
            if (wave->y < -100) wave->y = -100;
            if (wave->y > GAME_HEIGHT - 20) wave->y = GAME_HEIGHT - 20;
            if (wave->type == ENEMY_BOSS && wave->y > BOSS_HOLD_Y) wave->y = BOSS_HOLD_Y;
            SetStatus(editor, "位置已设置。", 0);
        } else {
            SetStatus(editor, "请先新增或选择一个波次。", 1);
        }
        return;
    }
    for (int row = 0; row < LIST_ROWS; row++) {
        Rectangle rect = ButtonRect(PANEL_X, 468 + row * 27, 465, 24);
        int index = editor->listOffset + row;
        if (PointInRect(mouse, rect) && index < editor->waves.count) {
            editor->selected = index;
            return;
        }
    }
    if (SelectedWave(editor) == NULL) return;

    if (PointInRect(mouse, ButtonRect(PANEL_X, 144, 465, 34))) {
        EnemyWave *wave = SelectedWave(editor);
        wave->type = (EnemyType)((wave->type + 1) % ENEMY_TYPE_COUNT);
        if (wave->type == ENEMY_BOSS) {
            int oldCount = wave->count;
            wave->count = 1;
            wave->spacing = 0;
            if (wave->y > BOSS_HOLD_Y) wave->y = BOSS_HOLD_Y;
            editor->waves.totalEnemies += wave->count - oldCount;
        }
        return;
    }
    const EditorNumericField fields[] = {
        FIELD_TIME, FIELD_X, FIELD_Y, FIELD_SPEED, FIELD_COUNT, FIELD_SPACING
    };
    EnemyWave *selectedWave = SelectedWave(editor);
    for (int i = 0; i < 6; i++) {
        int y = 190 + i * 42;
        Rectangle minusRect = ButtonRect(PANEL_X + 340, y, 52, 30);
        Rectangle plusRect = ButtonRect(PANEL_X + 398, y, 52, 30);
        float increment = fields[i] == FIELD_TIME ? 1 :
                          (fields[i] == FIELD_COUNT ? 1 : 5);
        if (fields[i] == FIELD_COUNT && selectedWave->type == ENEMY_BOSS) continue;
        if (fields[i] == FIELD_SPACING && selectedWave->type == ENEMY_BOSS) continue;
        if (PointInRect(mouse, minusRect) || PointInRect(mouse, plusRect)) {
            float direction = PointInRect(mouse, minusRect) ? -1 : 1;
            AdjustField(editor, fields[i], direction * increment);
            return;
        }
    }
}

static void DrawField(const char *label, int y,
                      float value, int isInteger, int disabled)
{
    UiDrawText(label, PANEL_X, y + 7, 17, DARKGRAY);
    Rectangle valueRect = ButtonRect(PANEL_X + 142, y, 170, 30);
    Color textColor = disabled ? GRAY : DARKBLUE;
    DrawRectangleRec(valueRect, disabled ? (Color){231, 234, 239, 255} :
                                      (Color){240, 243, 248, 255});
    DrawRectangleLinesEx(valueRect, 1, LIGHTGRAY);
    if (isInteger) {
        UiDrawText(TextFormat("%d", (int)value), (int)valueRect.x + 9, y + 6, 17, textColor);
    } else {
        UiDrawText(TextFormat("%.1f", value), (int)valueRect.x + 9, y + 6, 17, textColor);
    }
    Color buttonColor = disabled ? (Color){235, 236, 239, 255} : (Color){224, 234, 247, 255};
    DrawRectangleRec(ButtonRect(PANEL_X + 340, y, 52, 30), buttonColor);
    DrawRectangleRec(ButtonRect(PANEL_X + 398, y, 52, 30), buttonColor);
    UiDrawText("-", PANEL_X + 359, y + 3, 21, disabled ? GRAY : DARKBLUE);
    UiDrawText("+", PANEL_X + 417, y + 3, 21, disabled ? GRAY : DARKBLUE);
}

void EditorDraw(const LevelEditor *editor)
{
    DrawRectangle(0, 0, EDITOR_WIDTH, EDITOR_HEIGHT, (Color){247, 249, 252, 255});
    UiDrawText("关卡编辑器", 20, 12, 24, DARKBLUE);
    UiDrawText("选波次 > 点画布摆位置 > 用加减调整 > 保存", 220, 18, 17, DARKGRAY);
    UiDrawText("按 E 返回游戏", 825, 18, 15, DARKGRAY);

    Rectangle preview = ButtonRect(PREVIEW_X, PREVIEW_Y, GAME_WIDTH, PREVIEW_HEIGHT);
    DrawRectangleRec(preview, (Color){250, 252, 255, 255});
    DrawRectangleLinesEx(preview, 1, DARKGRAY);
    BeginScissorMode(PREVIEW_X, PREVIEW_Y, GAME_WIDTH, PREVIEW_HEIGHT);
    for (int x = 0; x <= GAME_WIDTH; x += 80) {
        DrawLine(PREVIEW_X + x, PREVIEW_Y, PREVIEW_X + x, PREVIEW_Y + PREVIEW_HEIGHT,
                 (Color){225, 230, 238, 255});
    }
    for (int y = -100; y <= 600; y += 100) {
        int py = PREVIEW_Y + (int)((y + 100) * PREVIEW_HEIGHT / 720.0f);
        DrawLine(PREVIEW_X, py, PREVIEW_X + GAME_WIDTH, py,
                 y == 0 ? (Color){130, 150, 175, 255} : (Color){232, 236, 242, 255});
        UiDrawText(TextFormat("%d", y), PREVIEW_X + 3, py + 2, 11, GRAY);
    }
    DrawLine(PREVIEW_X, PREVIEW_Y + PREVIEW_HEIGHT, PREVIEW_X + GAME_WIDTH,
             PREVIEW_Y + PREVIEW_HEIGHT, (Color){232, 236, 242, 255});
    UiDrawText("620", PREVIEW_X + 3, PREVIEW_Y + PREVIEW_HEIGHT - 12, 11, GRAY);
    int gameTop = PREVIEW_Y + (int)(100 * PREVIEW_HEIGHT / 720.0f);
    UiDrawText("游戏区域", PREVIEW_X + 8, gameTop + 4, 13, GRAY);
    for (int i = 0; i < editor->waves.count; i++) {
        const EnemyWave *wave = &editor->waves.items[i];
        int selected = i == editor->selected;
        Color color = typeColors[wave->type];
        if (!selected) color.a = 125;
        for (int n = 0; n < wave->count; n++) {
            DrawFormation(wave->type, wave->x + n * wave->spacing, wave->y,
                          color, selected);
        }
        if (selected) {
            int labelY = PREVIEW_Y + (int)((wave->y + 100) * PREVIEW_HEIGHT / 720.0f) - 25;
            UiDrawText(TextFormat("%.0f秒", wave->time), PREVIEW_X + (int)wave->x - 15,
                      labelY, 13, color);
        }
    }
    EndScissorMode();
    UiDrawText("点击画布可放置队形；左侧标尺为 Y 坐标", PREVIEW_X, 704, 14, DARKGRAY);

    UiDrawText("波次操作", PANEL_X, 58, 19, DARKBLUE);
    DrawRectangleRec(ButtonRect(PANEL_X, 94, 150, 34), (Color){219, 234, 251, 255});
    DrawRectangleRec(ButtonRect(PANEL_X + 160, 94, 150, 34), (Color){249, 225, 225, 255});
    UiDrawText("+ 新增一波", PANEL_X + 12, 101, 17, DARKBLUE);
    UiDrawText("删除选中波次", PANEL_X + 169, 102, 16, MAROON);

    const EnemyWave *wave = editor->selected >= 0 && editor->selected < editor->waves.count ?
                            &editor->waves.items[editor->selected] : NULL;
    Rectangle typeRect = ButtonRect(PANEL_X, 144, 465, 34);
    DrawRectangleRec(typeRect, (Color){240, 243, 248, 255});
    DrawRectangleLinesEx(typeRect, 1, LIGHTGRAY);
    UiDrawText(wave ? TextFormat("敌机类型：%s（点击切换）", typeNames[wave->type]) :
                             "敌机类型：请先新增或选择波次",
              PANEL_X + 10, 151, 17, wave ? typeColors[wave->type] : GRAY);
    if (wave != NULL) {
        DrawField("出场时间（秒）", 190, wave->time, 0, 0);
        DrawField("横向位置 X", 232, wave->x, 0, 0);
        DrawField("纵向位置 Y", 274, wave->y, 0, 0);
        DrawField("下落速度", 316, wave->speed, 0, 0);
        DrawField("敌机数量", 358, (float)wave->count, 1, wave->type == ENEMY_BOSS);
        DrawField("队形间距", 400, wave->spacing, 0, wave->type == ENEMY_BOSS);
    }

    UiDrawText(TextFormat("波次列表（%d）- 滚轮浏览", editor->waves.count),
              PANEL_X, 445, 17, DARKBLUE);
    for (int row = 0; row < LIST_ROWS; row++) {
        int index = editor->listOffset + row;
        Rectangle rect = ButtonRect(PANEL_X, 468 + row * 27, 465, 24);
        if (index >= editor->waves.count) continue;
        const EnemyWave *item = &editor->waves.items[index];
        DrawRectangleRec(rect, index == editor->selected ?
                        (Color){220, 234, 251, 255} : (Color){240, 243, 248, 255});
        UiDrawText(TextFormat("%02d  %3.0f秒  %-4s  位置 %3.0f,%4.0f  数量 %d",
                                     index + 1, item->time, typeNames[item->type],
                                     item->x, item->y, item->count),
                  PANEL_X + 7, 472 + row * 27, 15, DARKGRAY);
    }

    DrawRectangleRec(ButtonRect(PANEL_X, 632, 465, 42), (Color){219, 234, 251, 255});
    UiDrawText("保存关卡：custom.txt（自动覆盖）", PANEL_X + 80, 641, 18, DARKBLUE);
    if (editor->status[0]) {
        Color color = editor->statusIsError ? MAROON : DARKGREEN;
        UiDrawTextWrapped(editor->status, PANEL_X, 680, 475, 13, color);
    }
    UiDrawText("每次点击加减 5；时间和数量每次加减 1", PANEL_X, 610, 13, DARKGRAY);
}
