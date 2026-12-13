#ifndef EDITOR_H
#define EDITOR_H

#include "raylib.h"
#include "waves.h"

typedef struct {
    WaveSet waves;
    int selected;
    int listOffset;
    char status[180];
    int statusIsError;
} LevelEditor;

void EditorOpen(LevelEditor *editor, const char *levelPath);
void EditorClose(LevelEditor *editor);
void EditorUpdate(LevelEditor *editor, Vector2 mouse);
void EditorDraw(const LevelEditor *editor);

#endif
