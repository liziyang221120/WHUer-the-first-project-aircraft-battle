#ifndef SPRITES_INTERNAL_H
#define SPRITES_INTERNAL_H

/* 贴图模块内部头文件：只给 sprites*.c 使用。
   所有 Art* 坐标都以"最终像素"为单位、相对当前格左上角，
   内部自动乘 ATLAS_SS 做 2 倍超采样，再由 mipmap 缩小得到平滑边缘。 */

#include "raylib.h"
#include "sprites.h"

#define ATLAS_SS 2.0f
#define ATLAS_W 512
#define ATLAS_H 512

/* 图集分区（最终像素）：
   玩家区   y   0 ~  67：小鸡 64x64 @ (0,0)；羽毛 16x32 @ (FEATHER_X0 + i*FEATHER_STEP, 0)
   敌机区   y  72 ~ 143：两只小恐龙、恐龙蛋、小火球
   Boss 区  y 148 ~ 511：龟壳 Boss 两态、龟壳片、泡泡珠
   格与格之间至少留 4px，避免 mipmap 采样串色。 */
#define FEATHER_X0 72
#define FEATHER_STEP 20
#define ENEMY_ROW_Y 72
#define BOSS_ROW_Y 148

void ArtBeginCell(SpriteId id, float x, float y, float w, float h,
                  float pivotX, float pivotY);
Vector2 ArtP(float x, float y);
void ArtCircle(float x, float y, float r, Color c);
void ArtEllipse(float x, float y, float rx, float ry, float angleDeg, Color c);
void ArtTri(float x1, float y1, float x2, float y2, float x3, float y3, Color c);
void ArtLine(float x1, float y1, float x2, float y2, float thick, Color c);
/* 圆弧：角度单位度，0 指向右、90 指向下。 */
void ArtArc(float x, float y, float r, float thick, float a0, float a1, Color c);
/* 径向柔光：中心为 inner，向外渐隐到全透明。 */
void ArtGlow(float x, float y, float r, Color inner);
/* 以 (cx, cy) 为中心的扇形填充，pts 为局部坐标的闭合轮廓（星形也可）。 */
void ArtFan(float cx, float cy, const Vector2 *pts, int n, Color c);
Color ArtMix(Color a, Color b, float t);
Color ArtShade(Color c, float k);

/* 各组贴图的绘制入口，分文件实现。 */
void ArtBuildPlayer(void);   /* sprites.c */
void ArtBuildEnemies(void);  /* sprites_enemy.c */
void ArtBuildBoss(void);     /* sprites_boss.c */

#endif
