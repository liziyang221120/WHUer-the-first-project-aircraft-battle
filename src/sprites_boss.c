#include "sprites_internal.h"

#include <math.h>

/* Boss 贴图：缩在龟壳里只露脸的"嫌弃脸"黏土乌龟（普通 / 狂暴两态），
   以及 Boss 弹：六角龟壳片、星光泡泡珠。
   绘制顺序：整体描边 -> 龟壳拱顶与鳞甲 -> 壳内凹陷 -> 脸 -> 壳沿压在额头 -> 下壳托住下巴。 */

typedef struct {
    Color out, seam, scute, light, shade, cavity;
    Color face, faceLight, faceShade, blush, rim, rimShade, rimLight, dark;
} BossPalette;

static const BossPalette CALM = {
    .out = {160, 110, 40, 255},      .seam = {205, 150, 50, 255},
    .scute = {246, 200, 86, 255},    .light = {255, 240, 170, 180},
    .shade = {190, 120, 30, 140},    .cavity = {196, 140, 60, 255},
    .face = {252, 222, 120, 255},    .faceLight = {255, 246, 195, 190},
    .faceShade = {225, 170, 70, 150},.blush = {255, 130, 100, 150},
    .rim = {252, 234, 176, 255},     .rimShade = {226, 196, 130, 255},
    .rimLight = {255, 250, 225, 220},.dark = {60, 40, 25, 255}
};

static const BossPalette RAGE = {
    .out = {150, 50, 30, 255},       .seam = {200, 80, 40, 255},
    .scute = {250, 140, 70, 255},    .light = {255, 210, 150, 180},
    .shade = {170, 40, 20, 150},     .cavity = {170, 70, 40, 255},
    .face = {255, 200, 110, 255},    .faceLight = {255, 236, 180, 180},
    .faceShade = {230, 120, 60, 150},.blush = {255, 70, 60, 190},
    .rim = {255, 220, 170, 255},     .rimShade = {225, 150, 110, 255},
    .rimLight = {255, 245, 220, 220},.dark = {70, 20, 15, 255}
};

static void Hex(float cx, float cy, float r, float rotDeg, Color c)
{
    Vector2 pts[6];
    for (int k = 0; k < 6; k++) {
        float a = (rotDeg + 60.0f * (float)k) * DEG2RAD;
        pts[k] = (Vector2){cx + cosf(a) * r, cy + sinf(a) * r};
    }
    ArtFan(cx, cy, pts, 6, c);
}

/* ================= Boss：龟壳小黄脸 ================= */

static void BossFaceCalm(const BossPalette *p)
{
    /* 半眯的嫌弃眼：平直眼睑 + 下方露出一点眼珠 */
    ArtEllipse(42.0f, 59.2f, 3.4f, 1.4f, 4.0f, p->dark);
    ArtEllipse(63.0f, 59.2f, 3.4f, 1.4f, -4.0f, p->dark);
    ArtLine(36.5f, 57.0f, 47.5f, 58.4f, 2.2f, p->dark);
    ArtLine(57.5f, 58.4f, 68.5f, 57.0f, 2.2f, p->dark);
    ArtLine(36.5f, 57.0f, 34.8f, 55.6f, 1.2f, p->dark);   /* 眼尾小睫毛 */
    ArtLine(68.5f, 57.0f, 70.2f, 55.6f, 1.2f, p->dark);
    /* 波浪撇嘴 */
    ArtArc(49.2f, 71.0f, 3.0f, 1.1f, 200.0f, 340.0f, p->dark);
    ArtArc(55.0f, 71.0f, 3.0f, 1.1f, 200.0f, 340.0f, p->dark);
}

static void BossFaceRage(const BossPalette *p)
{
    /* 竖眉 + 发红光的眼 */
    ArtLine(34.0f, 51.0f, 47.0f, 55.5f, 2.6f, p->dark);
    ArtLine(57.0f, 55.5f, 70.0f, 51.0f, 2.6f, p->dark);
    ArtGlow(42.0f, 59.0f, 5.0f, (Color){255, 60, 30, 200});
    ArtGlow(63.0f, 59.0f, 5.0f, (Color){255, 60, 30, 200});
    ArtCircle(42.0f, 59.0f, 2.8f, (Color){220, 30, 25, 255});
    ArtCircle(63.0f, 59.0f, 2.8f, (Color){220, 30, 25, 255});
    ArtCircle(42.0f, 59.0f, 1.2f, (Color){255, 235, 130, 255});
    ArtCircle(63.0f, 59.0f, 1.2f, (Color){255, 235, 130, 255});
    /* 咬牙 */
    ArtEllipse(52.5f, 70.5f, 6.2f, 2.7f, 0.0f, p->dark);
    ArtLine(47.0f, 70.5f, 58.0f, 70.5f, 0.9f, WHITE);
    ArtLine(50.0f, 68.6f, 50.0f, 72.4f, 0.5f, WHITE);
    ArtLine(55.0f, 68.6f, 55.0f, 72.4f, 0.5f, WHITE);
}

static void BossRageExtras(void)
{
    /* 右上角的生气符号（四段弧） */
    Color red = {235, 40, 40, 255};
    ArtArc(92.0f, 14.0f, 3.4f, 1.6f,   0.0f,  90.0f, red);
    ArtArc(100.0f, 14.0f, 3.4f, 1.6f,  90.0f, 180.0f, red);
    ArtArc(92.0f, 22.0f, 3.4f, 1.6f, 270.0f, 360.0f, red);
    ArtArc(100.0f, 22.0f, 3.4f, 1.6f, 180.0f, 270.0f, red);
    /* 左侧冒蒸汽 */
    Color steam = {255, 255, 255, 190};
    ArtCircle(12.0f, 34.0f, 4.0f, steam);
    ArtCircle(8.0f, 27.0f, 3.2f, steam);
    ArtCircle(10.5f, 20.5f, 2.4f, steam);
}

static void BuildBoss(SpriteId id, float cellX, int rage)
{
    const BossPalette *p = rage ? &RAGE : &CALM;
    ArtBeginCell(id, cellX, BOSS_ROW_Y, 120, 108, 0.5f, 0.52f);
    if (rage) ArtGlow(60.0f, 54.0f, 58.0f, (Color){255, 70, 40, 110});

    /* 描边 */
    ArtEllipse(64.0f, 46.0f, 51.8f, 39.8f, 0.0f, p->out);
    ArtEllipse(56.0f, 88.0f, 45.8f, 15.8f, 0.0f, p->out);

    /* 龟壳拱顶：接缝色打底，鳞甲片叠上去，缝隙自然露出 */
    ArtEllipse(64.0f, 46.0f, 50.0f, 38.0f, 0.0f, p->seam);
    ArtEllipse(66.0f, 19.0f, 15.0f,  9.0f,  -5.0f, p->scute);
    ArtEllipse(40.0f, 24.0f, 11.0f,  8.0f, -25.0f, p->scute);
    ArtEllipse(92.0f, 30.0f, 12.0f, 11.0f,  25.0f, p->scute);
    ArtEllipse(105.0f, 52.0f, 7.5f, 13.0f,  10.0f, p->scute);
    ArtEllipse(90.0f, 63.0f, 10.0f, 10.0f,   0.0f, p->scute);
    ArtEllipse(74.0f, 40.0f, 11.0f, 10.0f,   0.0f, p->scute);
    ArtGlow(62.0f, 15.0f, 10.0f, p->light);
    ArtGlow(88.0f, 25.0f,  8.0f, p->light);
    ArtGlow(38.0f, 21.0f,  6.0f, p->light);
    ArtGlow(96.0f, 62.0f, 10.0f, p->shade);

    /* 壳内凹陷 + 脸 */
    ArtEllipse(52.0f, 61.0f, 31.0f, 26.0f, 0.0f, p->cavity);
    ArtEllipse(52.0f, 63.0f, 26.0f, 23.0f, 0.0f, p->face);
    ArtGlow(44.0f, 55.0f, 14.0f, p->faceLight);
    ArtGlow(68.0f, 74.0f, 12.0f, p->faceShade);
    ArtGlow(33.0f, 68.0f, 7.0f, p->blush);
    ArtGlow(72.0f, 68.0f, 7.0f, p->blush);
    if (rage) BossFaceRage(p); else BossFaceCalm(p);

    /* 壳沿：压在额头上方的奶油色厚边，两端圆头 */
    ArtArc(52.0f, 61.0f, 30.0f, 9.6f, 182.0f, 358.0f, p->out);
    ArtCircle(22.0f, 60.0f, 4.8f, p->out);
    ArtCircle(82.0f, 60.0f, 4.8f, p->out);
    ArtArc(52.0f, 61.0f, 30.0f, 6.6f, 182.0f, 358.0f, p->rim);
    ArtCircle(22.0f, 60.0f, 3.3f, p->rim);
    ArtCircle(82.0f, 60.0f, 3.3f, p->rim);
    ArtArc(52.0f, 60.0f, 30.0f, 1.6f, 205.0f, 300.0f, p->rimLight);

    /* 下壳：托住下巴的前沿（重描一次描边，盖住脸的下半） */
    ArtEllipse(56.0f, 88.0f, 45.8f, 15.8f, 0.0f, p->out);
    ArtEllipse(56.0f, 88.0f, 44.0f, 14.0f, 0.0f, p->rimShade);
    ArtEllipse(56.0f, 86.5f, 41.0f, 11.5f, 0.0f, p->rim);
    ArtGlow(42.0f, 84.0f, 11.0f, p->rimLight);
    ArtGlow(80.0f, 89.0f, 7.0f, p->shade);

    if (rage) BossRageExtras();
}

/* ================= Boss 弹：六角龟壳片 ================= */

static void BuildShellChip(int index, Color base, Color edge)
{
    ArtBeginCell((SpriteId)(SPR_SHELL_FIRST + index),
                 (float)(248 + index * 24), BOSS_ROW_Y, 20, 20, 0.5f, 0.5f);
    ArtGlow(10.0f, 10.0f, 10.0f, (Color){base.r, base.g, base.b, 130});
    Hex(10.0f, 10.0f, 7.8f, 30.0f, edge);
    Hex(10.0f, 10.0f, 6.4f, 30.0f, base);
    Hex(10.0f, 10.0f, 3.6f, 30.0f, ArtMix(base, WHITE, 0.35f));
    ArtGlow(10.5f, 12.5f, 4.0f, (Color){0, 0, 0, 40});
    ArtGlow(8.0f, 7.5f, 3.2f, (Color){255, 255, 255, 190});
    ArtCircle(7.6f, 7.0f, 0.9f, WHITE);
}

/* ================= Boss 弹：星光泡泡珠 ================= */

static void BuildOrb(int index, Color c)
{
    ArtBeginCell((SpriteId)(SPR_ORB_FIRST + index),
                 (float)(248 + index * 24), BOSS_ROW_Y + 24, 20, 20, 0.5f, 0.5f);
    ArtGlow(10.0f, 10.0f, 10.0f, (Color){c.r, c.g, c.b, 170});
    ArtCircle(10.0f, 10.0f, 6.2f, ArtShade(c, 0.7f));
    ArtCircle(10.0f, 10.0f, 5.4f, c);

    Vector2 star[10];
    for (int k = 0; k < 10; k++) {
        float r = (k % 2) ? 2.2f : 4.8f;
        float a = (-90.0f + 36.0f * (float)k) * DEG2RAD;
        star[k] = (Vector2){10.0f + cosf(a) * r, 10.0f + sinf(a) * r};
    }
    ArtFan(10.0f, 10.0f, star, 10, (Color){255, 255, 240, 235});
    ArtGlow(10.0f, 10.0f, 2.6f, WHITE);
    ArtArc(10.0f, 10.0f, 4.6f, 0.9f, 200.0f, 260.0f, (Color){255, 255, 255, 200});
}

void ArtBuildBoss(void)
{
    BuildBoss(SPR_BOSS,        0.0f, 0);
    BuildBoss(SPR_BOSS_RAGE, 124.0f, 1);

    BuildShellChip(0, (Color){255, 190,  60, 255}, (Color){170, 100,  20, 255}); /* 琥珀 */
    BuildShellChip(1, (Color){255, 120, 100, 255}, (Color){170,  50,  50, 255}); /* 珊瑚 */
    BuildShellChip(2, (Color){ 90, 210, 150, 255}, (Color){ 30, 120,  80, 255}); /* 翡翠 */
    BuildShellChip(3, (Color){110, 180, 255, 255}, (Color){ 40,  90, 180, 255}); /* 天蓝 */

    BuildOrb(0, (Color){255,  90, 150, 255});  /* 玫红 */
    BuildOrb(1, (Color){ 40, 210, 220, 255});  /* 青碧 */
    BuildOrb(2, (Color){160, 100, 255, 255});  /* 紫罗兰 */
    BuildOrb(3, (Color){255, 215,  40, 255});  /* 柠檬黄 */
}
