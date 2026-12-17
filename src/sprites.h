#ifndef SPRITES_H
#define SPRITES_H

#include "raylib.h"

/* 贴图模块（C 维护）：启动时用矢量图形把全部角色与子弹画进同一张图集纹理，
   游戏中每个精灵只是一次 DrawTexturePro。所有精灵共用一张纹理，
   raylib 会把 200+ 颗子弹自动合并成极少的绘制批次，满屏弹幕也稳 60FPS。
   图集以预乘 alpha 保存：绘制精灵前调用 SpritesBegin()，结束后 SpritesEnd()。 */

enum {
    FEATHER_COUNT = 6,   /* 玩家羽毛弹：粉/天蓝/青柠/金橙/紫/彩虹 */
    EGG_COUNT = 4,       /* 小恐龙弹：彩色斑点恐龙蛋 */
    FLAME_COUNT = 3,     /* 小恐龙弹：小火球 */
    SHELL_COUNT = 4,     /* Boss 弹：龟壳六角片 */
    ORB_COUNT = 4        /* Boss 弹：泡泡/星光珠 */
};

typedef enum {
    SPR_CHICKEN,
    SPR_FEATHER_FIRST,
    SPR_DINO_HAPPY = SPR_FEATHER_FIRST + FEATHER_COUNT,
    SPR_DINO_GRUMPY,
    SPR_EGG_FIRST,
    SPR_FLAME_FIRST = SPR_EGG_FIRST + EGG_COUNT,
    SPR_BOSS = SPR_FLAME_FIRST + FLAME_COUNT,
    SPR_BOSS_RAGE,
    SPR_SHELL_FIRST,
    SPR_ORB_FIRST = SPR_SHELL_FIRST + SHELL_COUNT,
    SPR_COUNT = SPR_ORB_FIRST + ORB_COUNT
} SpriteId;

/* InitWindow 之后调用；失败返回 0（游戏可退回几何图形绘制）。 */
int SpritesInit(void);
void SpritesClose(void);
int SpritesReady(void);

/* 精灵绘制段：切到预乘混合。段内不要画文字（字体纹理不是预乘的）。 */
void SpritesBegin(void);
void SpritesEnd(void);

/* (x, y) 是精灵锚点（各贴图自定，一般为碰撞圆心），rotationDeg 顺时针。 */
void SpriteDraw(SpriteId id, float x, float y, float scale, float rotationDeg);
/* tint 为普通（非预乘）颜色，函数内部换算；可用于受击闪白、半透明。 */
void SpriteDrawEx(SpriteId id, float x, float y, float scale, float rotationDeg, Color tint);
Vector2 SpriteSize(SpriteId id);

#endif
