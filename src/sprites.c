#include "sprites_internal.h"
#include "rlgl.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* 图集核心 + 玩家小鸡 + 羽毛弹。
   启动时以 2 倍分辨率把所有角色画进一张渲染纹理，回读成图片后翻转上传并生成 mipmap。
   绘制期间使用"颜色预乘、alpha 正确累加"的混合，图集即为预乘 alpha，
   缩小采样时半透明边缘不会出现黑边。 */

typedef struct { float x, y, w, h, pivotX, pivotY; } SpriteCell;

static SpriteCell cells[SPR_COUNT];
static Texture2D atlas;
static int ready;
static float cellX, cellY;   /* 当前格左上角（超采样像素） */

/* ================= 绘制辅助 ================= */

void ArtBeginCell(SpriteId id, float x, float y, float w, float h,
                  float pivotX, float pivotY)
{
    int index = (int)id;
    if (index < 0 || index >= SPR_COUNT) return;
    cells[index] = (SpriteCell){x, y, w, h, pivotX, pivotY};
    cellX = x * ATLAS_SS;
    cellY = y * ATLAS_SS;
}

Vector2 ArtP(float x, float y)
{
    return (Vector2){cellX + x * ATLAS_SS, cellY + y * ATLAS_SS};
}

void ArtCircle(float x, float y, float r, Color c)
{
    DrawCircleV(ArtP(x, y), r * ATLAS_SS, c);
}

void ArtEllipse(float x, float y, float rx, float ry, float angleDeg, Color c)
{
    enum { SEG = 32 };
    float ca = cosf(angleDeg * DEG2RAD);
    float sa = sinf(angleDeg * DEG2RAD);
    Vector2 center = ArtP(x, y);
    Vector2 prev = center;
    for (int i = 0; i <= SEG; i++) {
        float t = (float)i / (float)SEG * 2.0f * PI;
        float ex = cosf(t) * rx;
        float ey = sinf(t) * ry;
        Vector2 p = ArtP(x + ex * ca - ey * sa, y + ex * sa + ey * ca);
        if (i > 0) DrawTriangle(center, prev, p, c);
        prev = p;
    }
}

void ArtTri(float x1, float y1, float x2, float y2, float x3, float y3, Color c)
{
    DrawTriangle(ArtP(x1, y1), ArtP(x2, y2), ArtP(x3, y3), c);
}

void ArtLine(float x1, float y1, float x2, float y2, float thick, Color c)
{
    DrawLineEx(ArtP(x1, y1), ArtP(x2, y2), thick * ATLAS_SS, c);
}

void ArtArc(float x, float y, float r, float thick, float a0, float a1, Color c)
{
    float inner = (r - thick * 0.5f) * ATLAS_SS;
    float outer = (r + thick * 0.5f) * ATLAS_SS;
    DrawRing(ArtP(x, y), inner < 0.0f ? 0.0f : inner, outer, a0, a1, 24, c);
}

void ArtGlow(float x, float y, float r, Color inner)
{
    /* 两圈渐变：中心 a -> 半径一半处 a/2 -> 边缘 0，比线性更柔和。 */
    enum { SEG = 36 };
    Vector2 c = ArtP(x, y);
    float R = r * ATLAS_SS;
    unsigned char midA = (unsigned char)(inner.a / 2);
    rlCheckRenderBatchLimit(SEG * 9);
    rlBegin(RL_TRIANGLES);
    for (int i = 0; i < SEG; i++) {
        float a0 = (float)i / SEG * 2.0f * PI;
        float a1 = (float)(i + 1) / SEG * 2.0f * PI;
        float c0 = cosf(a0), s0 = sinf(a0), c1 = cosf(a1), s1 = sinf(a1);
        float h = R * 0.5f;
        /* 内圈三角 */
        rlColor4ub(inner.r, inner.g, inner.b, inner.a); rlVertex2f(c.x, c.y);
        rlColor4ub(inner.r, inner.g, inner.b, midA);    rlVertex2f(c.x + c0 * h, c.y + s0 * h);
        rlColor4ub(inner.r, inner.g, inner.b, midA);    rlVertex2f(c.x + c1 * h, c.y + s1 * h);
        /* 外圈两三角 */
        rlColor4ub(inner.r, inner.g, inner.b, midA); rlVertex2f(c.x + c0 * h, c.y + s0 * h);
        rlColor4ub(inner.r, inner.g, inner.b, 0);    rlVertex2f(c.x + c0 * R, c.y + s0 * R);
        rlColor4ub(inner.r, inner.g, inner.b, 0);    rlVertex2f(c.x + c1 * R, c.y + s1 * R);
        rlColor4ub(inner.r, inner.g, inner.b, midA); rlVertex2f(c.x + c0 * h, c.y + s0 * h);
        rlColor4ub(inner.r, inner.g, inner.b, 0);    rlVertex2f(c.x + c1 * R, c.y + s1 * R);
        rlColor4ub(inner.r, inner.g, inner.b, midA); rlVertex2f(c.x + c1 * h, c.y + s1 * h);
    }
    rlEnd();
}

void ArtFan(float cx, float cy, const Vector2 *pts, int n, Color c)
{
    for (int i = 0; i < n; i++) {
        const Vector2 *a = &pts[i];
        const Vector2 *b = &pts[(i + 1) % n];
        ArtTri(cx, cy, a->x, a->y, b->x, b->y, c);
    }
}

Color ArtMix(Color a, Color b, float t)
{
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    return (Color){
        (unsigned char)(a.r + (b.r - a.r) * t),
        (unsigned char)(a.g + (b.g - a.g) * t),
        (unsigned char)(a.b + (b.b - a.b) * t),
        (unsigned char)(a.a + (b.a - a.a) * t)};
}

Color ArtShade(Color c, float k)
{
    float r = c.r * k, g = c.g * k, b = c.b * k;
    return (Color){(unsigned char)(r > 255.0f ? 255.0f : r),
                   (unsigned char)(g > 255.0f ? 255.0f : g),
                   (unsigned char)(b > 255.0f ? 255.0f : b), c.a};
}

/* ================= 玩家：黄色小鸡 ================= */

static const Color CK_OUT    = {150,  96,  20, 255};
static const Color CK_BODY   = {255, 211,  52, 255};
static const Color CK_SHADE  = {236, 172,  28, 255};
static const Color CK_LIGHT  = {255, 240, 160, 200};
static const Color CK_COMB   = {228,  42,  36, 255};
static const Color CK_FEET   = {246, 180,  44, 255};

static Color Pick(int outline, Color c) { return outline ? CK_OUT : c; }

/* outline=1 时所有形状放大 g 并统一描边色，先画；再 outline=0 填色，得到卡通粗描边。 */
static void ChickenShapes(int outline)
{
    float g = outline ? 1.6f : 0.0f;
    static const float tailAngle[5] = {198.0f, 216.0f, 234.0f, 252.0f, 270.0f};
    for (int i = 0; i < 5; i++) {
        float a = tailAngle[i] * DEG2RAD;
        float len = (i == 2) ? 10.0f : 9.0f;
        ArtEllipse(21.0f + cosf(a) * len, 34.0f + sinf(a) * len, 9.0f + g, 3.7f + g,
                   tailAngle[i], Pick(outline, (i % 2) ? CK_SHADE : CK_BODY));
    }
    ArtEllipse(29.0f, 56.0f, 5.5f + g, 3.0f + g, 0.0f, Pick(outline, CK_FEET));
    ArtEllipse(41.0f, 56.0f, 5.5f + g, 3.0f + g, 0.0f, Pick(outline, CK_FEET));
    ArtCircle(33.0f, 10.5f, 3.6f + g, Pick(outline, CK_COMB));
    ArtCircle(38.0f,  8.5f, 4.1f + g, Pick(outline, CK_COMB));
    ArtCircle(43.2f, 10.8f, 3.4f + g, Pick(outline, CK_COMB));
    ArtEllipse(34.0f, 41.0f, 15.5f + g, 15.5f + g, 0.0f, Pick(outline, CK_BODY));
    ArtEllipse(34.0f, 46.0f, 16.0f + g, 10.5f + g, 0.0f, Pick(outline, CK_BODY));
    ArtEllipse(36.0f, 29.0f, 12.0f + g,  8.0f + g, 0.0f, Pick(outline, CK_BODY));
    ArtCircle(37.0f, 21.0f, 11.5f + g, Pick(outline, CK_BODY));
}

static void BuildChicken(void)
{
    ArtBeginCell(SPR_CHICKEN, 0, 0, 64, 64, 0.55f, 0.58f);
    ChickenShapes(1);
    ChickenShapes(0);

    /* 黏土质感：左上高光、右下阴影 */
    ArtGlow(29.0f, 31.0f, 15.0f, CK_LIGHT);
    ArtGlow(39.0f, 47.0f, 8.0f, (Color){CK_SHADE.r, CK_SHADE.g, CK_SHADE.b, 170});
    ArtGlow(33.0f, 16.0f, 6.0f, (Color){255, 252, 220, 150});

    /* 尾羽中线 */
    static const float tailAngle[5] = {198.0f, 216.0f, 234.0f, 252.0f, 270.0f};
    for (int i = 0; i < 5; i++) {
        float a = tailAngle[i] * DEG2RAD;
        ArtLine(21.0f + cosf(a) * 3.0f, 34.0f + sinf(a) * 3.0f,
                21.0f + cosf(a) * 16.0f, 34.0f + sinf(a) * 16.0f, 0.8f,
                (Color){255, 236, 150, 200});
    }

    /* 翅膀 */
    ArtEllipse(29.0f, 42.0f, 9.6f, 8.6f, -15.0f, CK_OUT);
    ArtEllipse(29.0f, 42.0f, 8.0f, 7.0f, -15.0f, CK_BODY);
    ArtGlow(27.0f, 39.0f, 6.0f, CK_LIGHT);
    ArtArc(31.0f, 45.0f, 5.0f, 0.9f, 30.0f, 120.0f, CK_SHADE);
    ArtArc(30.0f, 47.0f, 3.2f, 0.8f, 40.0f, 120.0f, CK_SHADE);

    /* 鸡冠高光 */
    ArtCircle(37.0f, 7.2f, 1.3f, (Color){255, 150, 130, 255});
    ArtCircle(42.6f, 9.6f, 0.9f, (Color){255, 150, 130, 255});

    /* 眼睛：深色外圈 + 草绿虹膜 + 黑瞳 + 高光 */
    const float eyes[2] = {32.0f, 42.0f};
    for (int i = 0; i < 2; i++) {
        ArtCircle(eyes[i], 20.0f, 2.9f, (Color){45, 40, 30, 255});
        ArtCircle(eyes[i], 20.0f, 2.3f, (Color){125, 195, 95, 255});
        ArtCircle(eyes[i], 20.0f, 1.5f, (Color){20, 20, 20, 255});
        ArtCircle(eyes[i] - 0.7f, 19.3f, 0.6f, WHITE);
    }
    /* 微笑 + 腮红 */
    ArtArc(37.0f, 23.4f, 3.2f, 0.9f, 25.0f, 155.0f, CK_OUT);
    ArtGlow(28.8f, 25.0f, 3.6f, (Color){255, 140, 110, 130});
    ArtGlow(45.2f, 25.0f, 3.6f, (Color){255, 140, 110, 130});
    /* 脚趾分隔 */
    ArtLine(29.0f, 54.5f, 29.0f, 58.5f, 0.6f, CK_SHADE);
    ArtLine(41.0f, 54.5f, 41.0f, 58.5f, 0.6f, CK_SHADE);
}

/* ================= 玩家弹：彩色鸡羽毛 ================= */

/* t: 0 = 羽根（下），1 = 羽尖（上） */
static float FeatherY(float t) { return 25.0f - 22.0f * t; }
static float FeatherShaftX(float t) { return 8.0f + 0.9f * sinf(PI * t); }

static float FeatherHalfWidth(float t, int right)
{
    float w = 5.4f * sqrtf(sinf(PI * t)) * (0.78f + 0.30f * t);
    float notch = right ? 0.62f : 0.38f;      /* 羽片裂口，左右错开更自然 */
    float d = fabsf(t - notch);
    if (d < 0.07f) w *= 0.55f + 0.45f * (d / 0.07f);
    return w;
}

static Color FeatherColor(Color base, Color tip, int rainbow, float t)
{
    if (rainbow) return ColorFromHSV(340.0f - 290.0f * t, 0.62f, 1.0f);
    return ArtMix(base, tip, t);
}

static void FeatherVane(Color base, Color tip, int rainbow, float grow, int outline, Color outColor)
{
    enum { STRIPS = 18 };
    for (int k = 0; k < STRIPS; k++) {
        float t0 = (float)k / STRIPS, t1 = (float)(k + 1) / STRIPS;
        float x0 = FeatherShaftX(t0), x1 = FeatherShaftX(t1);
        float y0 = FeatherY(t0), y1 = FeatherY(t1);
        Color col = outline ? outColor : FeatherColor(base, tip, rainbow, t0);
        for (int side = -1; side <= 1; side += 2) {
            float w0 = FeatherHalfWidth(t0, side > 0) + grow;
            float w1 = FeatherHalfWidth(t1, side > 0) + grow;
            Color c = (!outline && side > 0) ? ArtShade(col, 0.86f) : col;
            ArtTri(x0, y0, x1, y1, x1 + side * w1, y1, c);
            ArtTri(x0, y0, x1 + side * w1, y1, x0 + side * w0, y0, c);
        }
    }
}

static void BuildFeather(int index, Color base, Color tip, int rainbow)
{
    ArtBeginCell((SpriteId)(SPR_FEATHER_FIRST + index),
                 (float)(FEATHER_X0 + index * FEATHER_STEP), 0, 16, 32, 0.5f, 0.42f);
    Color outC = ArtShade(base, 0.55f);

    ArtGlow(8.0f, 13.0f, 8.0f, (Color){base.r, base.g, base.b, 110});
    FeatherVane(base, tip, rainbow, 0.8f, 1, outC);
    ArtLine(FeatherShaftX(0.0f), FeatherY(0.0f), 8.0f, 30.5f, 1.9f, outC);
    FeatherVane(base, tip, rainbow, 0.0f, 0, outC);

    /* 羽枝纹理：从羽轴斜向上发散的细亮线 */
    for (int k = 1; k <= 6; k++) {
        float t = (float)k / 7.0f;
        float sx = FeatherShaftX(t), sy = FeatherY(t);
        ArtLine(sx, sy, sx - FeatherHalfWidth(t, 0) * 0.85f, sy - 2.2f, 0.35f,
                (Color){255, 255, 255, 120});
        ArtLine(sx, sy, sx + FeatherHalfWidth(t, 1) * 0.85f, sy - 2.2f, 0.35f,
                (Color){255, 255, 255, 90});
    }
    /* 羽轴 */
    for (int k = 0; k < 8; k++) {
        float t0 = (float)k / 8.0f, t1 = (float)(k + 1) / 8.0f;
        ArtLine(FeatherShaftX(t0), FeatherY(t0), FeatherShaftX(t1), FeatherY(t1),
                0.8f, (Color){255, 255, 245, 230});
    }
    ArtLine(FeatherShaftX(0.0f), FeatherY(0.0f), 8.0f, 30.0f, 0.9f, (Color){255, 250, 235, 255});
    /* 根部绒毛 + 羽尖亮点 */
    Color fluff = ArtMix(base, WHITE, 0.55f);
    ArtCircle(6.6f, 25.6f, 1.5f, fluff);
    ArtCircle(9.4f, 26.3f, 1.3f, fluff);
    ArtCircle(7.8f, 27.4f, 1.1f, fluff);
    ArtGlow(7.2f, 7.5f, 2.6f, (Color){255, 255, 255, 170});
}

void ArtBuildPlayer(void)
{
    BuildChicken();
    BuildFeather(0, (Color){255, 100, 170, 255}, (Color){255, 205, 232, 255}, 0); /* 樱粉 */
    BuildFeather(1, (Color){ 55, 165, 255, 255}, (Color){170, 238, 255, 255}, 0); /* 天蓝 */
    BuildFeather(2, (Color){ 80, 196,  70, 255}, (Color){215, 250, 140, 255}, 0); /* 青柠 */
    BuildFeather(3, (Color){255, 135,  30, 255}, (Color){255, 228,  95, 255}, 0); /* 金橙 */
    BuildFeather(4, (Color){150,  88, 232, 255}, (Color){228, 184, 255, 255}, 0); /* 薰衣紫 */
    BuildFeather(5, (Color){235,  80, 120, 255}, (Color){255, 255, 255, 255}, 1); /* 彩虹 */
}

/* ================= 图集生命周期与绘制 ================= */

int SpritesInit(void)
{
    if (ready) return 1;
    memset(cells, 0, sizeof cells);

    RenderTexture2D rt = LoadRenderTexture((int)(ATLAS_W * ATLAS_SS), (int)(ATLAS_H * ATLAS_SS));
    if (rt.id == 0) return 0;

    BeginTextureMode(rt);
    ClearBackground(BLANK);
    rlDisableBackfaceCulling();              /* 任意顶点顺序都能画出三角形 */
    rlSetBlendFactorsSeparate(RL_SRC_ALPHA, RL_ONE_MINUS_SRC_ALPHA,
                              RL_ONE, RL_ONE_MINUS_SRC_ALPHA,
                              RL_FUNC_ADD, RL_FUNC_ADD);
    BeginBlendMode(BLEND_CUSTOM_SEPARATE);   /* 颜色预乘、alpha 正确叠加 */

    ArtBuildPlayer();
    ArtBuildEnemies();
    ArtBuildBoss();

    EndBlendMode();
    rlDrawRenderBatchActive();               /* 先把剩余三角形画完再恢复剔除 */
    rlEnableBackfaceCulling();
    EndTextureMode();

    Image image = LoadImageFromTexture(rt.texture);
    UnloadRenderTexture(rt);
    if (image.data == NULL) return 0;
    ImageFlipVertical(&image);               /* 渲染纹理上下颠倒 */
    if (getenv("SPRITES_DUMP")) ExportImage(image, "data/atlas.png");  /* 调试：导出图集检查 */
    atlas = LoadTextureFromImage(image);
    UnloadImage(image);
    if (atlas.id == 0) return 0;

    GenTextureMipmaps(&atlas);               /* 2 倍图缩到 1 倍显示，靠 mipmap 抗锯齿 */
    SetTextureFilter(atlas, TEXTURE_FILTER_TRILINEAR);
    ready = 1;
    return 1;
}

void SpritesClose(void)
{
    if (ready) UnloadTexture(atlas);
    atlas = (Texture2D){0};
    ready = 0;
}

int SpritesReady(void) { return ready; }

void SpritesBegin(void) { BeginBlendMode(BLEND_ALPHA_PREMULTIPLY); }
void SpritesEnd(void) { EndBlendMode(); }

void SpriteDrawEx(SpriteId id, float x, float y, float scale, float rotationDeg, Color tint)
{
    int index = (int)id;
    if (!ready || index < 0 || index >= SPR_COUNT) return;
    const SpriteCell *c = &cells[index];
    if (c->w <= 0.0f) return;

    float w = c->w * scale, h = c->h * scale;
    Rectangle src = {c->x * ATLAS_SS, c->y * ATLAS_SS, c->w * ATLAS_SS, c->h * ATLAS_SS};
    Rectangle dst = {x, y, w, h};
    Vector2 origin = {w * c->pivotX, h * c->pivotY};
    Color pm = {(unsigned char)(tint.r * tint.a / 255), (unsigned char)(tint.g * tint.a / 255),
                (unsigned char)(tint.b * tint.a / 255), tint.a};
    DrawTexturePro(atlas, src, dst, origin, rotationDeg, pm);
}

void SpriteDraw(SpriteId id, float x, float y, float scale, float rotationDeg)
{
    SpriteDrawEx(id, x, y, scale, rotationDeg, WHITE);
}

Vector2 SpriteSize(SpriteId id)
{
    int index = (int)id;
    if (index < 0 || index >= SPR_COUNT) return (Vector2){0.0f, 0.0f};
    return (Vector2){cells[index].w, cells[index].h};
}
