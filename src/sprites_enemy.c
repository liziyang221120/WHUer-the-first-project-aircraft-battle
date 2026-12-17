#include "sprites_internal.h"

#include <math.h>

/* 普通敌机贴图：开心小恐龙（挥手大笑）、不耐烦小恐龙（半眯眼叉腰），
   以及与之配套的敌弹：彩色斑点恐龙蛋、三色小火球。
   画法与小鸡一致：先整体放大画一遍描边色，再画填色，最后叠高光与五官。 */

static const Color DN_OUT   = {168,  98,  30, 255};
static const Color DN_BODY  = {255, 198,  60, 255};
static const Color DN_SHADE = {242, 160,  42, 255};
static const Color DN_LIGHT = {255, 238, 150, 190};
static const Color DN_BELLY = {255, 242, 196, 255};
static const Color DN_CLAW  = {120,  82,  58, 255};
static const Color DN_PAD   = {255, 150, 145, 170};

static Color DPick(int outline, Color c) { return outline ? DN_OUT : c; }

/* ================= 小恐龙轮廓 ================= */

static void DinoShapes(int outline, int grumpy)
{
    float g = outline ? 1.6f : 0.0f;

    /* 尾巴：从身体左下伸出，尾尖微微上翘 */
    ArtEllipse(12.0f, 53.0f, 8.0f + g, 3.4f + g, -35.0f, DPick(outline, DN_SHADE));
    ArtCircle(6.5f, 48.5f, 2.6f + g, DPick(outline, DN_SHADE));

    /* 双脚 */
    ArtEllipse(20.0f, 62.0f, 6.5f + g, 3.6f + g, 0.0f, DPick(outline, DN_BODY));
    ArtEllipse(37.0f, 62.0f, 6.5f + g, 3.6f + g, 0.0f, DPick(outline, DN_BODY));

    /* 身体 */
    ArtEllipse(28.5f, 45.0f, 14.0f + g, 16.0f + g, 0.0f, DPick(outline, DN_BODY));

    /* 手臂 */
    if (!grumpy) {
        ArtEllipse(12.5f, 35.0f, 4.2f + g, 6.5f + g,  25.0f, DPick(outline, DN_BODY)); /* 举手打招呼 */
        ArtEllipse(45.0f, 42.0f, 4.0f + g, 6.0f + g, -30.0f, DPick(outline, DN_BODY));
    } else {
        ArtEllipse(13.5f, 43.0f, 4.0f + g, 7.0f + g, -35.0f, DPick(outline, DN_BODY)); /* 叉腰 */
        ArtEllipse(43.5f, 44.0f, 3.6f + g, 6.5f + g,  10.0f, DPick(outline, DN_BODY));
    }

    /* 脖子 + 大圆脑袋 */
    ArtEllipse(28.0f, 30.0f, 11.0f + g, 7.0f + g, 0.0f, DPick(outline, DN_BODY));
    ArtEllipse(28.0f, 19.0f, 16.0f + g, 14.0f + g, 0.0f, DPick(outline, DN_BODY));
}

static void DinoClaws(const float (*pts)[2], int n)
{
    for (int i = 0; i < n; i++) ArtCircle(pts[i][0], pts[i][1], 1.15f, DN_CLAW);
}

static void DinoEye(float x, float y, int grumpy)
{
    ArtCircle(x, y, 4.4f, (Color){ 60,  45,  30, 255});
    ArtCircle(x, y, 3.8f, (Color){250, 250, 245, 255});
    ArtCircle(x, y, 3.0f, (Color){ 70, 175,  70, 255});
    ArtCircle(x, y, 2.0f, (Color){ 15,  20,  15, 255});
    ArtCircle(x - 0.9f, y - 1.0f, 0.8f, WHITE);
    if (grumpy) {
        /* 眼皮盖住上半边：身体色遮罩 + 平直的眼睑线 */
        ArtEllipse(x, y - 2.6f, 5.0f, 3.0f, 0.0f, DN_BODY);
        ArtLine(x - 4.4f, y - 0.2f, x + 4.4f, y - 0.2f, 1.1f, DN_OUT);
    }
}

static void BuildDino(SpriteId id, float cellX, int grumpy)
{
    ArtBeginCell(id, cellX, ENEMY_ROW_Y, 56, 68, 0.5f, 0.55f);
    DinoShapes(1, grumpy);
    DinoShapes(0, grumpy);

    /* 软绒质感：头与身体左上高光，右下阴影 */
    ArtGlow(22.0f, 13.0f, 10.0f, DN_LIGHT);
    ArtGlow(34.0f, 24.0f,  7.0f, (Color){DN_SHADE.r, DN_SHADE.g, DN_SHADE.b, 120});
    ArtGlow(21.0f, 40.0f,  8.0f, DN_LIGHT);
    ArtGlow(35.0f, 51.0f,  7.0f, (Color){DN_SHADE.r, DN_SHADE.g, DN_SHADE.b, 150});

    /* 奶油色肚皮 */
    ArtEllipse(29.5f, 47.0f, 9.0f, 11.0f, 0.0f, DN_BELLY);
    ArtGlow(28.0f, 44.0f, 6.0f, (Color){255, 255, 240, 200});

    /* 手掌粉垫与爪子 */
    if (!grumpy) {
        static const float left[3][2]  = {{ 8.6f, 30.2f}, {10.2f, 28.4f}, {12.3f, 28.0f}};
        static const float right[3][2] = {{47.0f, 48.5f}, {49.3f, 47.3f}, {50.5f, 45.3f}};
        ArtGlow(11.5f, 33.0f, 2.8f, DN_PAD);
        ArtGlow(47.0f, 45.0f, 2.6f, DN_PAD);
        DinoClaws(left, 3);
        DinoClaws(right, 3);
    } else {
        static const float right[2][2] = {{41.0f, 51.5f}, {43.2f, 51.8f}};
        DinoClaws(right, 2);
        ArtArc(15.0f, 44.0f, 3.0f, 0.8f, 200.0f, 320.0f, DN_SHADE);  /* 叉腰的手臂折痕 */
    }

    /* 脚爪 */
    static const float feet[6][2] = {
        {16.5f, 64.6f}, {20.0f, 65.2f}, {23.5f, 64.6f},
        {33.5f, 64.6f}, {37.0f, 65.2f}, {40.5f, 64.6f}};
    DinoClaws(feet, 6);

    /* 眼睛 */
    DinoEye(21.5f, 19.0f, grumpy);
    DinoEye(35.5f, 19.0f, grumpy);

    if (!grumpy) {
        /* 张嘴大笑：深色半圆口腔 + 上排白牙 + 粉舌头 */
        ArtArc(28.5f, 25.5f, 2.3f, 4.6f, 0.0f, 180.0f, (Color){110, 45, 50, 255});
        ArtEllipse(28.5f, 28.6f, 2.6f, 1.3f, 0.0f, (Color){240, 120, 130, 255});
        ArtLine(24.4f, 25.9f, 32.6f, 25.9f, 1.0f, WHITE);
        ArtArc(28.5f, 25.5f, 4.9f, 0.7f, 0.0f, 180.0f, DN_OUT);
        ArtGlow(16.5f, 25.0f, 3.4f, (Color){255, 140, 110, 120});
        ArtGlow(40.5f, 25.0f, 3.4f, (Color){255, 140, 110, 120});
    } else {
        /* 嘴角向下的小撇嘴 */
        ArtArc(28.0f, 30.0f, 2.6f, 0.9f, 205.0f, 335.0f, DN_OUT);
        ArtGlow(16.5f, 25.5f, 3.0f, (Color){255, 150, 110, 80});
        ArtGlow(39.5f, 25.5f, 3.0f, (Color){255, 150, 110, 80});
    }
}

/* ================= 敌弹：斑点恐龙蛋 ================= */

static void EggShapes(Color c, float g)
{
    ArtEllipse(8.0f, 11.5f, 6.2f + g, 7.6f + g, 0.0f, c);   /* 下半圆润 */
    ArtEllipse(8.0f,  8.5f, 5.0f + g, 6.3f + g, 0.0f, c);   /* 上半收窄成蛋形 */
}

static void BuildEgg(int index, Color shell, Color spot)
{
    ArtBeginCell((SpriteId)(SPR_EGG_FIRST + index),
                 (float)(124 + index * 20), ENEMY_ROW_Y, 16, 20, 0.5f, 0.55f);
    ArtGlow(8.0f, 10.5f, 8.0f, (Color){shell.r, shell.g, shell.b, 120});
    EggShapes(ArtShade(shell, 0.55f), 1.0f);
    EggShapes(shell, 0.0f);

    /* 右下阴影 + 斑点 */
    ArtGlow(10.5f, 14.5f, 5.0f, (Color){0, 0, 0, 45});
    ArtCircle( 6.0f, 12.5f, 1.6f, spot);
    ArtCircle(10.2f,  9.0f, 1.3f, spot);
    ArtCircle( 9.5f, 15.2f, 1.1f, spot);
    ArtCircle( 5.6f,  7.4f, 0.8f, spot);
    ArtCircle(11.6f, 13.0f, 0.7f, spot);

    /* 左上高光 */
    ArtGlow(5.8f, 7.0f, 3.0f, (Color){255, 255, 255, 200});
    ArtCircle(5.4f, 6.4f, 0.8f, WHITE);
}

/* ================= 敌弹：小火球（尾焰朝上，球体在下） ================= */

static void FlameLayer(float cx, float by, float r, float tipY, Color c)
{
    ArtCircle(cx, by, r, c);
    ArtTri(cx - r * 0.98f, by - r * 0.3f, cx + r * 0.98f, by - r * 0.3f, cx, tipY, c);
}

static void BuildFlame(int index, Color outer, Color mid, Color core)
{
    ArtBeginCell((SpriteId)(SPR_FLAME_FIRST + index),
                 (float)(208 + index * 20), ENEMY_ROW_Y, 16, 24, 0.5f, 0.68f);
    ArtGlow(8.0f, 15.0f, 8.0f, (Color){outer.r, outer.g, outer.b, 150});

    /* 外焰 + 两侧跳动的小火舌 */
    FlameLayer(8.0f, 16.0f, 5.2f, 2.0f, outer);
    ArtTri(3.4f, 15.0f, 6.2f, 12.5f, 3.2f, 6.0f, outer);
    ArtTri(12.6f, 15.5f, 9.8f, 12.5f, 13.0f, 8.0f, outer);

    /* 中焰、焰心 */
    FlameLayer(8.0f, 16.6f, 3.7f, 6.0f, mid);
    FlameLayer(8.0f, 17.2f, 2.2f, 10.5f, core);
    ArtGlow(8.0f, 17.0f, 3.2f, (Color){255, 255, 255, 200});
}

void ArtBuildEnemies(void)
{
    BuildDino(SPR_DINO_HAPPY,   0.0f, 0);
    BuildDino(SPR_DINO_GRUMPY, 60.0f, 1);

    BuildEgg(0, (Color){120, 225, 190, 255}, (Color){ 30, 140, 120, 255}); /* 薄荷 */
    BuildEgg(1, (Color){255, 160, 200, 255}, (Color){200,  60, 120, 255}); /* 樱粉 */
    BuildEgg(2, (Color){140, 200, 255, 255}, (Color){ 40, 100, 200, 255}); /* 天蓝 */
    BuildEgg(3, (Color){200, 165, 255, 255}, (Color){110,  60, 190, 255}); /* 丁香 */

    BuildFlame(0, (Color){255,  90,  40, 255}, (Color){255, 170,  40, 255},
               (Color){255, 245, 180, 255});                               /* 橙红火 */
    BuildFlame(1, (Color){ 60, 200,  90, 255}, (Color){170, 250, 110, 255},
               (Color){240, 255, 220, 255});                               /* 魔法绿火 */
    BuildFlame(2, (Color){ 70, 120, 255, 255}, (Color){120, 210, 255, 255},
               (Color){235, 250, 255, 255});                               /* 冰蓝火 */
}
