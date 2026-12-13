#include "editor.h"

#include "enemy.h"
#include "ui_text.h"
#include "raylib.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

/* 可视化关卡编辑器：编辑《三人对接手册》的六列波次
   （秒数 类型 起始X 起始Y 数量 横向间距），导出为 custom.txt。 */

enum {
    EDITOR_WIDTH = 1024,
    EDITOR_HEIGHT = 720,
    PREVIEW_X = 20,
    PREVIEW_Y = 58,
    PREVIEW_HEIGHT = 640,
    PANEL_X = 522,
    LIST_ROWS = 5
};

static const char *typeNames[5] = {"直线", "摆动", "追踪", "射击", "首领"};
static const char *typeTokens[5] = {"LINE", "SINE", "CHASE", "SHOOT", "BOSS"};
static const Color typeColors[5] = {RED, DARKGREEN, ORANGE, PURPLE, VIOLET};

static Rectangle ButtonRect(float x, float y, float w, float h)
{
    return (Rectangle){x, y, w, h};
}
static int PointInRect(Vector2 point, Rectangle rect)
{
    return CheckCollisionPointRec(point, rect);
}
static WaveEvent *SelectedWave(LevelEditor *editor)
{
    if (editor->selected < 0 || editor->selected >= editor->waves.count) return NULL;
    return &editor->waves.events[editor->selected];
}
static void SetStatus(LevelEditor *editor, const char *message, int isError)
{
    snprintf(editor->status, sizeof editor->status, "%s", message);
    editor->statusIsError = isError;
}

void EditorOpen(LevelEditor *editor, const char *levelPath)
{
    memset(editor, 0, sizeof *editor);
    char error[180] = {0};
    if (!WaveLoad(&editor->waves, levelPath, 0, error, sizeof error)) {
        memset(&editor->waves, 0, sizeof editor->waves);
        snprintf(editor->status, sizeof editor->status, "%s", error);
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
    float newTime = 0.0f;
    if (insertAt > 0) {
        WaveEvent *last = &editor->waves.events[insertAt - 1];
        newTime = last->time + 3.0f;
        if (last->kind == ENEMY_BOSS) {
            insertAt--;
            newTime = editor->waves.events[insertAt].time;
        }
    }
    for (int i = editor->waves.count; i > insertAt; i--) {
        editor->waves.events[i] = editor->waves.events[i - 1];
    }
    WaveEvent wave;
    memset(&wave, 0, sizeof wave);
    wave.time = newTime;
    wave.kind = ENEMY_LINE;
    wave.x = SCREEN_W / 2.0f;
    wave.y = -20.0f;
    wave.count = 1;
    wave.spacing = 0.0f;
    editor->waves.events[insertAt] = wave;
    editor->waves.count++;
    editor->waves.totalEnemies++;
    editor->selected = insertAt;
    if (editor->waves.count > LIST_ROWS) {
        editor->listOffset = editor->waves.count - LIST_ROWS;
    }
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
        const WaveEvent *wave = &waves->events[i];
        float lastX = wave->x + (wave->count - 1) * wave->spacing;
        if (!isfinite(wave->time) || !isfinite(wave->x) ||
            !isfinite(wave->y) || !isfinite(wave->spacing) ||
            wave->time < 0 || wave->x < 0 || wave->x > SCREEN_W ||
            wave->y < -80 || wave->y > SCREEN_H ||
            wave->count < 1 || wave->count > 32 ||
            wave->spacing < 0 || !isfinite(lastX) || lastX > SCREEN_W ||
            (wave->speed != 0 && (wave->speed < 10 || wave->speed > 400))) {
            snprintf(error, errorSize, "第 %d 波参数超出范围，请检查时间、位置和队形。", i + 1);
            return 0;
        }
        if (i > 0 && wave->time < waves->events[i - 1].time) {
            snprintf(error, errorSize, "出场时间必须从早到晚排列，请调整各波时间。");
            return 0;
        }
        if (hasBoss) {
            snprintf(error, errorSize, "首领必须放在最后一波。");
            return 0;
        }
        if (wave->kind == ENEMY_BOSS) {
            if (wave->count != 1 || wave->spacing != 0) {
                snprintf(error, errorSize, "首领只能有 1 架、间距为 0。");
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
    int ok = fprintf(file, "# time TYPE x y [speed] count spacing\n") >= 0;
    for (int i = 0; ok && i < editor->waves.count; i++) {
        const WaveEvent *wave = &editor->waves.events[i];
        /* 原关卡带速度就保留第 7 列，否则写六列用类型默认速度。 */
        if (wave->speed > 0.0f) {
            ok = fprintf(file, "%.2f %s %.2f %.2f %.1f %d %.2f\n",
                         wave->time, typeTokens[wave->kind], wave->x, wave->y,
                         wave->speed, wave->count, wave->spacing) >= 0;
        } else {
            ok = fprintf(file, "%.2f %s %.2f %.2f %d %.2f\n",
                         wave->time, typeTokens[wave->kind], wave->x, wave->y,
                         wave->count, wave->spacing) >= 0;
        }
    }
    if (fclose(file) != 0) ok = 0;
    if (!ok) {
        snprintf(error, sizeof error, "写入 %s 失败。", path);
        SetStatus(editor, error, 1);
        return;
    }
    SetStatus(editor, "已保存到 custom.txt。按 E 返回，按 5 试玩。", 0);
}

static void RemoveSelected(LevelEditor *editor)
{
    if (editor->selected < 0 || editor->selected >= editor->waves.count) return;
    int removedCount = editor->waves.events[editor->selected].count;
    for (int i = editor->selected; i < editor->waves.count - 1; i++) {
        editor->waves.events[i] = editor->waves.events[i + 1];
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

static void DrawFormation(EnemyKind kind, float x, float y, Color color, int selected)
{
    int px = PREVIEW_X + (int)x;
    int py = PREVIEW_Y + (int)((y + 100) * PREVIEW_HEIGHT / 720.0f);
    if (selected) DrawCircleLines(px, py, kind == ENEMY_BOSS ? 23 : 17, color);
    switch (kind) {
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
    FIELD_TIME, FIELD_X, FIELD_Y, FIELD_COUNT, FIELD_SPACING
} EditorNumericField;

static void AdjustField(LevelEditor *editor, EditorNumericField field, float amount)
{
    WaveEvent *wave = SelectedWave(editor);
    if (wave == NULL) return;
    switch (field) {
        case FIELD_TIME:
            wave->time += amount;
            if (wave->time < 0) wave->time = 0;
            for (int i = editor->selected; i > 0 &&
                 editor->waves.events[i].time < editor->waves.events[i - 1].time; i--) {
                WaveEvent previous = editor->waves.events[i - 1];
                editor->waves.events[i - 1] = editor->waves.events[i];
                editor->waves.events[i] = previous;
                editor->selected = i - 1;
            }
            for (int i = editor->selected; i + 1 < editor->waves.count &&
                 editor->waves.events[i].time > editor->waves.events[i + 1].time; i++) {
                WaveEvent next = editor->waves.events[i + 1];
                editor->waves.events[i + 1] = editor->waves.events[i];
                editor->waves.events[i] = next;
                editor->selected = i + 1;
            }
            if (editor->selected < editor->listOffset) editor->listOffset = editor->selected;
            if (editor->selected >= editor->listOffset + LIST_ROWS) {
                editor->listOffset = editor->selected - LIST_ROWS + 1;
            }
            break;
        case FIELD_X:
            wave->x += amount;
            if (wave->x < 0) wave->x = 0;
            {
                float maxX = SCREEN_W - (wave->count - 1) * wave->spacing;
                if (maxX < 0) maxX = 0;
                if (wave->x > maxX) wave->x = maxX;
            }
            break;
        case FIELD_Y:
            wave->y += amount;
            if (wave->y < -80) wave->y = -80;
            if (wave->y > SCREEN_H) wave->y = SCREEN_H;
            break;
        case FIELD_COUNT: {
            int oldCount = wave->count;
            wave->count += (int)amount;
            if (wave->count < 1) wave->count = 1;
            if (wave->count > 32) wave->count = 32;
            if (wave->kind == ENEMY_BOSS) wave->count = 1;
            {
                float maxX = SCREEN_W - (wave->count - 1) * wave->spacing;
                if (maxX >= 0 && wave->x > maxX) wave->x = maxX;
            }
            editor->waves.totalEnemies += wave->count - oldCount;
            break;
        }
        case FIELD_SPACING:
            wave->spacing += amount;
            if (wave->spacing < 0) wave->spacing = 0;
            if (wave->kind == ENEMY_BOSS) wave->spacing = 0;
            if (wave->x + (wave->count - 1) * wave->spacing > SCREEN_W) {
                wave->spacing = wave->count > 1 ?
                    (SCREEN_W - wave->x) / (wave->count - 1) : 0;
            }
            break;
        default: break;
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

    if (PointInRect(mouse, ButtonRect(PANEL_X, 94, 150, 34))) { AddWave(editor); return; }
    if (PointInRect(mouse, ButtonRect(PANEL_X + 160, 94, 150, 34))) { RemoveSelected(editor); return; }
    if (PointInRect(mouse, ButtonRect(PANEL_X, 632, 465, 42))) { ExportWaves(editor); return; }

    if (mouse.x >= PREVIEW_X && mouse.x < PREVIEW_X + SCREEN_W &&
        mouse.y >= PREVIEW_Y && mouse.y < PREVIEW_Y + PREVIEW_HEIGHT) {
        WaveEvent *wave = SelectedWave(editor);
        if (wave != NULL) {
            wave->x = mouse.x - PREVIEW_X;
            if (wave->x < 0) wave->x = 0;
            float maxX = SCREEN_W - (wave->count - 1) * wave->spacing;
            if (maxX < 0) maxX = 0;
            if (wave->x > maxX) wave->x = maxX;
            wave->y = (mouse.y - PREVIEW_Y) * 720.0f / PREVIEW_HEIGHT - 100.0f;
            if (wave->y < -80) wave->y = -80;
            if (wave->y > SCREEN_H) wave->y = SCREEN_H;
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
        WaveEvent *wave = SelectedWave(editor);
        wave->kind = (EnemyKind)((wave->kind + 1) % 5);
        if (wave->kind == ENEMY_BOSS) {
            int oldCount = wave->count;
            wave->count = 1;
            wave->spacing = 0;
            editor->waves.totalEnemies += wave->count - oldCount;
        }
        return;
    }
    const EditorNumericField fields[] = {
        FIELD_TIME, FIELD_X, FIELD_Y, FIELD_COUNT, FIELD_SPACING
    };
    WaveEvent *selectedWave = SelectedWave(editor);
    for (int i = 0; i < 5; i++) {
        int y = 190 + i * 42;
        Rectangle minusRect = ButtonRect(PANEL_X + 340, y, 52, 30);
        Rectangle plusRect = ButtonRect(PANEL_X + 398, y, 52, 30);
        float increment = fields[i] == FIELD_TIME || fields[i] == FIELD_COUNT ? 1 : 5;
        if (fields[i] == FIELD_COUNT && selectedWave->kind == ENEMY_BOSS) continue;
        if (fields[i] == FIELD_SPACING && selectedWave->kind == ENEMY_BOSS) continue;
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

    Rectangle preview = ButtonRect(PREVIEW_X, PREVIEW_Y, SCREEN_W, PREVIEW_HEIGHT);
    DrawRectangleRec(preview, (Color){250, 252, 255, 255});
    DrawRectangleLinesEx(preview, 1, DARKGRAY);
    BeginScissorMode(PREVIEW_X, PREVIEW_Y, SCREEN_W, PREVIEW_HEIGHT);
    for (int x = 0; x <= SCREEN_W; x += 80) {
        DrawLine(PREVIEW_X + x, PREVIEW_Y, PREVIEW_X + x, PREVIEW_Y + PREVIEW_HEIGHT,
                 (Color){225, 230, 238, 255});
    }
    for (int y = -80; y <= 600; y += 100) {
        int py = PREVIEW_Y + (int)((y + 100) * PREVIEW_HEIGHT / 720.0f);
        DrawLine(PREVIEW_X, py, PREVIEW_X + SCREEN_W, py,
                 y == 0 ? (Color){130, 150, 175, 255} : (Color){232, 236, 242, 255});
        UiDrawText(TextFormat("%d", y), PREVIEW_X + 3, py + 2, 11, GRAY);
    }
    UiDrawText("640", PREVIEW_X + 3, PREVIEW_Y + PREVIEW_HEIGHT - 12, 11, GRAY);
    for (int i = 0; i < editor->waves.count; i++) {
        const WaveEvent *wave = &editor->waves.events[i];
        int selected = i == editor->selected;
        Color color = typeColors[wave->kind];
        if (!selected) color.a = 125;
        for (int n = 0; n < wave->count; n++) {
            DrawFormation(wave->kind, wave->x + n * wave->spacing, wave->y, color, selected);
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

    const WaveEvent *wave = editor->selected >= 0 && editor->selected < editor->waves.count ?
                            &editor->waves.events[editor->selected] : NULL;
    Rectangle typeRect = ButtonRect(PANEL_X, 144, 465, 34);
    DrawRectangleRec(typeRect, (Color){240, 243, 248, 255});
    DrawRectangleLinesEx(typeRect, 1, LIGHTGRAY);
    UiDrawText(wave ? TextFormat("敌机类型：%s（点击切换）", typeNames[wave->kind]) :
                             "敌机类型：请先新增或选择波次",
               PANEL_X + 10, 151, 17, wave ? typeColors[wave->kind] : GRAY);
    if (wave != NULL) {
        DrawField("出场时间（秒）", 190, wave->time, 0, 0);
        DrawField("横向位置 X", 232, wave->x, 0, 0);
        DrawField("纵向位置 Y", 274, wave->y, 0, 0);
        DrawField("敌机数量", 316, (float)wave->count, 1, wave->kind == ENEMY_BOSS);
        DrawField("队形间距", 358, wave->spacing, 0, wave->kind == ENEMY_BOSS);
    }

    UiDrawText(TextFormat("波次列表（%d）- 滚轮浏览", editor->waves.count),
               PANEL_X, 415, 17, DARKBLUE);
    for (int row = 0; row < LIST_ROWS; row++) {
        int index = editor->listOffset + row;
        Rectangle rect = ButtonRect(PANEL_X, 438 + row * 27, 465, 24);
        if (index >= editor->waves.count) continue;
        const WaveEvent *item = &editor->waves.events[index];
        DrawRectangleRec(rect, index == editor->selected ?
                        (Color){220, 234, 251, 255} : (Color){240, 243, 248, 255});
        UiDrawText(TextFormat("%02d  %3.0f秒  %-4s  位置 %3.0f,%4.0f  数量 %d",
                              index + 1, item->time, typeNames[item->kind],
                              item->x, item->y, item->count),
                   PANEL_X + 7, 442 + row * 27, 15, DARKGRAY);
    }

    DrawRectangleRec(ButtonRect(PANEL_X, 632, 465, 42), (Color){219, 234, 251, 255});
    UiDrawText("保存关卡：custom.txt（自动覆盖）", PANEL_X + 80, 641, 18, DARKBLUE);
    if (editor->status[0]) {
        Color color = editor->statusIsError ? MAROON : DARKGREEN;
        UiDrawTextWrapped(editor->status, PANEL_X, 680, 475, 13, color);
    }
    UiDrawText("每次点击加减 5；时间和数量每次加减 1", PANEL_X, 610, 13, DARKGRAY);
}
