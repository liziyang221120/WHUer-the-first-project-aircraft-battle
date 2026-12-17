#include "ui_text.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static Font chineseFont;
static int fontLoaded;

/* 界面使用的字形。添加界面文字时，将新汉字同时补充在这里。 */
static const char chineseGlyphs[] = "·×、。一七上下不与专个中为主义于交从以件位低作使依侧保修停先入关具再写决准减出击分切列初删到前力加动区十升单卡压参叉取口只可右号各名后向启命和器四回围在场均坐型域增处多大失始子字存完定射将少尺尾局屏属左已布帧幕平序应度开弹录形得必性慢戏成或战打护择持按挑换据排提摆撞操收改放效敌散数整文斗新方无早时显晚普景暂暴替最有期未本机束果架查标样根格档检榜横次止每毫没法波活测浏添清游滚火炸点热狂率玩生用画界留的盖目直盾看瞄知碰示秒移程空突窗第类级纵线结继绩续编置能自至节范获菜落行表袭覆见览角计设试误请读调败起超越跃距跳踪车轮载辑过运返进追退选通速道配采重量键长间队限除面顺须预领飞首疾风连缓流羽毛金钟罩技缩壳冲旋片警激光擦（），：；";

int UiTextInit(void)
{
    if (fontLoaded) return 1;
    int codepoints[2048];
    int count = 0;
    for (int codepoint = 32; codepoint <= 126; codepoint++) {
        codepoints[count++] = codepoint;
    }
    const char *cursor = chineseGlyphs;
    while (*cursor && count < (int)(sizeof codepoints / sizeof codepoints[0])) {
        int bytes = 0;
        codepoints[count++] = GetCodepointNext(cursor, &bytes);
        cursor += bytes;
    }

    char systemFont[512];
    const char *windowsDirectory = getenv("WINDIR");
    snprintf(systemFont, sizeof systemFont, "%s/Fonts/simhei.ttf",
             windowsDirectory ? windowsDirectory : "C:/Windows");
    const char *paths[] = {"assets/fonts/chinese.ttf", systemFont};
    for (int i = 0; i < (int)(sizeof paths / sizeof paths[0]); i++) {
        if (!FileExists(paths[i])) continue;
        Font font = LoadFontEx(paths[i], 32, codepoints, count);
        if (!font.texture.id || font.texture.id == GetFontDefault().texture.id) continue;
        int complete = 1;
        int fallbackGlyph = GetGlyphIndex(font, '?');
        for (int j = 95; j < count; j++) {
            if (GetGlyphIndex(font, codepoints[j]) == fallbackGlyph) {
                complete = 0;
                break;
            }
        }
        if (complete) {
            chineseFont = font;
            fontLoaded = 1;
            SetTextureFilter(font.texture, TEXTURE_FILTER_BILINEAR);
            return 1;
        }
        UnloadFont(font);
    }
    TraceLog(LOG_ERROR, "Chinese font missing. Install SimHei or provide assets/fonts/chinese.ttf.");
    return 0;
}

void UiTextClose(void)
{
    if (fontLoaded) UnloadFont(chineseFont);
    chineseFont = (Font){0};
    fontLoaded = 0;
}

void UiDrawText(const char *text, int x, int y, float size, Color color)
{
    Font font = fontLoaded ? chineseFont : GetFontDefault();
    DrawTextEx(font, text, (Vector2){(float)x, (float)y}, size, 1, color);
}

int UiMeasureText(const char *text, float size)
{
    Font font = fontLoaded ? chineseFont : GetFontDefault();
    return (int)ceilf(MeasureTextEx(font, text, size, 1).x);
}

void UiDrawTextWrapped(const char *text, int x, int y, int width,
                       float size, Color color)
{
    char line[512];
    size_t length = 0;
    while (*text) {
        int bytes = 0;
        GetCodepointNext(text, &bytes);
        if (bytes <= 0) break;
        if (*text == '\n') {
            line[length] = '\0';
            UiDrawText(line, x, y, size, color);
            y += (int)size + 4;
            length = 0;
            text += bytes;
            continue;
        }
        if (length + (size_t)bytes >= sizeof line) {
            line[length] = '\0';
            UiDrawText(line, x, y, size, color);
            y += (int)size + 4;
            length = 0;
        }
        memcpy(line + length, text, (size_t)bytes);
        line[length + bytes] = '\0';
        if (length > 0 && UiMeasureText(line, size) > width) {
            line[length] = '\0';
            UiDrawText(line, x, y, size, color);
            y += (int)size + 4;
            length = 0;
            memcpy(line, text, (size_t)bytes);
        }
        length += (size_t)bytes;
        text += bytes;
    }
    line[length] = '\0';
    if (length) UiDrawText(line, x, y, size, color);
}
