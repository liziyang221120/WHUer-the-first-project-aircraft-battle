#ifndef UI_TEXT_H
#define UI_TEXT_H

#include "raylib.h"

/* 窗口创建后加载一次中文字体，在关闭窗口前释放。 */
int UiTextInit(void);
void UiTextClose(void);
void UiDrawText(const char *text, int x, int y, float size, Color color);
int UiMeasureText(const char *text, float size);
void UiDrawTextWrapped(const char *text, int x, int y, int width,
                       float size, Color color);

#endif
