#include "enemy.h"
#include "pool.h"
#include "sprites.h"
#include "danmaku.h"
#include "raylib.h"

#include <math.h>
#include <string.h>

/* B：四类敌机 + Boss，出场/移动/攻击/阶段与受击掉落。
   全部用 A 的池槽位；死亡只标 pending，由 C 在帧末统一 PoolEndFrame。 */

static const char *kindNames[5] = {
    "LINE", "SINE", "CHASE", "SHOOT", "BOSS"
};
static const int kindHp[5] = {1, 2, 3, 4, 100};
static const int kindPoints[5] = {100, 150, 220, 300, 5000};
static const float kindRadius[5] = {12, 14, 15, 17, 38};
static const DropKind kindDrops[5] = {
    DROP_FIRE, DROP_SHIELD, DROP_LIFE, DROP_BOMB, DROP_NONE
};
/* 六列波次用的默认速度；七列波次的第 7 列可逐波覆盖。 */
static const float kindSpeed[5] = {60.0f, 60.0f, 60.0f, 60.0f, 100.0f};

/* 难度档：1 = 满屏弹幕（只给 F9 压力测试用），0 = 正式关卡（频率低、间隙大）。 */
static int hardMode;

void EnemySetHardMode(int on) { hardMode = on ? 1 : 0; }

static float ClampFloat(float value, float minimum, float maximum)
{
    if (value < minimum) return minimum;
    if (value > maximum) return maximum;
    return value;
}

int EnemyKindFromName(const char *name, EnemyKind *kind)
{
    for (int i = 0; i < 5; i++) {
        if (strcmp(name, kindNames[i]) == 0) {
            *kind = (EnemyKind)i;
            return 1;
        }
    }
    return 0;
}

int EnemySpawn(Pools *pools, EnemyKind kind, float x, float y, float speed)
{
    int slot = PoolTakeEnemy(pools);
    if (slot == NO_SLOT || kind < ENEMY_LINE || kind > ENEMY_BOSS) return NO_SLOT;

    Enemy *e = &pools->enemies[slot];
    e->kind = kind;
    e->x = e->previousX = e->baseX = x;
    e->y = e->previousY = y;
    e->radius = kindRadius[kind];
    e->speed = speed > 0.0f ? ClampFloat(speed, 10.0f, 400.0f) : kindSpeed[kind];
    e->fireTimer = 0.8f;
    e->hp = e->maxHp = kindHp[kind];
    e->points = kindPoints[kind];
    e->drop = kindDrops[kind];
    e->age = 0.0f;
    e->moveTime = 0.0f;
    e->attackStep = 0;
    e->raging = 0;
    e->arrived = 0;
    e->skillState = 0;
    e->skillCycle = 0;
    e->skillShots = 0;
    e->skillTimer = 6.0f;              /* Boss 到位后约 6 秒放第一个技能 */
    e->skillTime = 0.0f;
    e->summonTimer = 5.0f;
    e->skillX = 0.0f;
    e->skillAngle = 0.0f;
    return slot;
}

EnemyHit EnemyDamage(Enemy *e, int damage)
{
    EnemyHit result = {0};
    if (e == NULL || damage <= 0 || !e->active || e->pending) return result;
    if (e->kind == ENEMY_BOSS && e->skillState == 1) return result;   /* 缩壳冲撞期间无敌 */

    e->hp = damage >= e->hp ? 0 : e->hp - damage;
    if (e->kind == ENEMY_BOSS && !e->raging && e->hp <= e->maxHp / 2) {
        e->raging = 1;
        if (e->fireTimer > 0.9f) e->fireTimer = 0.9f;
        if (e->skillTimer > 1.5f) e->skillTimer = 1.5f;   /* 进入狂暴立刻放技能 */
    }
    if (e->hp > 0) return result;

    /* B 自己标记死亡对象待回收；返回击杀标记、分值、掉落给 C。 */
    e->pending = 1;
    result.killed = 1;
    result.points = e->points;
    result.drop = e->drop;
    return result;
}

/* ---------- Boss 弹幕 ----------
   常态：旋转螺旋（持续）+ 花瓣环 / 蛇形泡泡珠瞄准 交替；
   狂暴：反向螺旋 + 花瓣环 / 先减速停顿再加速的瞄准扇。
   正式关卡用稀疏参数，压力测试用满屏参数。 */
static void BossSpiral(Enemy *boss, Pools *pools, float dt)
{
    int r = boss->raging;
    float iv = hardMode ? (r ? 0.10f : 0.13f) : (r ? 0.32f : 0.45f);
    if ((int)(boss->age / iv) == (int)((boss->age - dt) / iv)) return;
    int arms = hardMode ? (r ? 4 : 3) : (r ? 3 : 2);
    float phase = r ? -boss->moveTime * 2.3f : boss->moveTime * 1.6f;
    ShotStyle s = {.speed = hardMode ? (r ? 125.0f : 110.0f) : (r ? 100.0f : 85.0f),
                   .turn = hardMode ? (r ? -28.0f : 22.0f) : (r ? -18.0f : 14.0f),
                   .spin = 240.0f, .radius = 5.0f,
                   .spriteFirst = SPR_SHELL_FIRST, .spriteCount = SHELL_COUNT};
    DanmakuRing(pools, boss->x, boss->y + 10.0f, arms, phase, &s);
}

static void BossAttack(Enemy *boss, Pools *pools, const Player *p)
{
    int r = boss->raging;
    float ox = boss->x, oy = boss->y + boss->radius + 6.0f;
    float aim = p ? DanmakuAimAngle(ox, oy, p->x, p->y) : 0.0f;
    if (boss->attackStep % 2 == 0) {
        ShotStyle s = {.speed = hardMode ? 100.0f : 85.0f,
                       .turn = hardMode ? (r ? 50.0f : 35.0f) : (r ? 35.0f : 25.0f),
                       .spin = 150.0f, .radius = 5.0f,
                       .spriteFirst = SPR_ORB_FIRST, .spriteCount = ORB_COUNT};
        int count = hardMode ? (r ? 12 : 9) : (r ? 7 : 5);
        DanmakuFlower(pools, ox, boss->y, count, boss->moveTime, &s);
    } else if (!r) {
        ShotStyle s = {.speed = hardMode ? 150.0f : 120.0f,
                       .waveAmp = hardMode ? 18.0f : 12.0f, .waveFreq = 7.0f,
                       .spin = 90.0f, .radius = 5.0f,
                       .spriteFirst = SPR_ORB_FIRST, .spriteCount = ORB_COUNT};
        DanmakuFan(pools, ox, oy, hardMode ? 5 : 3, aim, hardMode ? 0.45f : 0.6f, &s);
    } else {
        ShotStyle s = {.speed = hardMode ? 300.0f : 260.0f, .accel = -320.0f,
                       .spin = 120.0f, .radius = 5.0f,
                       .spriteFirst = SPR_SHELL_FIRST, .spriteCount = SHELL_COUNT};
        if (hardMode) {
            DanmakuFan(pools, ox, oy, 9, aim, 1.0f, &s);
            s.speed = 240.0f;
            DanmakuFan(pools, ox, oy, 6, aim, 0.5f, &s);
        } else {
            DanmakuFan(pools, ox, oy, 5, aim, 0.9f, &s);
        }
    }
    boss->attackStep++;
}

/* ---------- Boss 召唤与二阶段技能 ----------
   召唤：常态每 9 秒、狂暴每 6 秒从龟壳两侧放出两只小恐龙（场上小怪 >= 8 不放）。
   技能轮换：缩壳冲撞（无敌）/ 回旋壳片 / 预警激光；常态每 12 秒一次，狂暴每 3.5 秒一次。
   技能期间 Boss 停止横移与常规弹幕。 */
enum { BOSS_SKILL_NONE, BOSS_SKILL_DASH, BOSS_SKILL_BOOMERANG, BOSS_SKILL_LASER };

#define DASH_ROLL 2.2f      /* 满屏弹跳翻滚时长 */
#define DASH_BACK 0.7f      /* 翻滚结束后回到顶部原位 */
#define BOOMERANG_GAP 0.45f
#define LASER_WARN 1.0f
#define LASER_FIRE 0.4f
#define LASER_BEAMS 3

static float BossHomeX(const Enemy *boss)
{
    return boss->baseX + 65.0f * sinf(boss->moveTime * 0.7f);
}

static int LaserAngles(const Enemy *boss, float *out)
{
    for (int k = 0; k < LASER_BEAMS; k++) out[k] = boss->skillAngle + ((float)k - 1.0f) * 0.45f;
    return LASER_BEAMS;
}

static int CountMinions(const Pools *pools)
{
    int n = 0;
    for (int i = 0; i < ENEMY_CAP; i++) {
        const Enemy *e = &pools->enemies[i];
        if (e->active && !e->pending && e->kind != ENEMY_BOSS) n++;
    }
    return n;
}

static void BossSummon(Enemy *boss, Pools *pools, float dt)
{
    if (hardMode) return;                 /* 压力测试场景保持不变 */
    boss->summonTimer -= dt;
    if (boss->summonTimer > 0.0f) return;
    boss->summonTimer = boss->raging ? 6.0f : 9.0f;
    if (CountMinions(pools) >= 8) return;

    EnemyKind kinds[2];
    if (boss->raging) { kinds[0] = ENEMY_SHOOT; kinds[1] = ENEMY_CHASE; }
    else              { kinds[0] = ENEMY_SINE;  kinds[1] = ENEMY_LINE;  }
    for (int k = 0; k < 2; k++) {
        float x = ClampFloat(boss->x + (k ? 55.0f : -55.0f), 30.0f, SCREEN_W - 30.0f);
        int slot = EnemySpawn(pools, kinds[k], x, boss->y + 25.0f, 55.0f);
        if (slot == NO_SLOT) break;
        Enemy *m = &pools->enemies[slot];
        m->drop = DROP_NONE;              /* 召唤物不掉普通道具，避免刷道具 */
        m->points /= 2;
        m->fireTimer = 1.5f;
    }
}

static void BossStartSkill(Enemy *boss, const Player *p)
{
    boss->skillState = BOSS_SKILL_DASH + boss->skillCycle % 3;
    boss->skillCycle++;
    boss->skillTime = 0.0f;
    boss->skillShots = 0;
    if (boss->skillState == BOSS_SKILL_DASH) {
        /* 朝玩家大致方向冲出，左右错开一点，之后碰墙反弹满屏翻滚 */
        float aim = p ? DanmakuAimAngle(boss->x, boss->y, p->x, p->y) : 0.3f;
        boss->skillAngle = aim + ((boss->skillCycle % 2) ? 0.35f : -0.35f);
        boss->skillX = boss->x;
        boss->skillY = boss->y;
    } else if (boss->skillState == BOSS_SKILL_LASER) {
        /* 预警开始时锁定玩家位置，之后不再追踪，给玩家躲避时间 */
        boss->skillAngle = p ? DanmakuAimAngle(boss->x, boss->y + boss->radius, p->x, p->y) : 0.0f;
    }
}

/* 返回 1 表示技能进行中（Boss 停止横移和常规弹幕）。 */
static int BossUpdateSkill(Enemy *boss, Pools *pools, const Player *p, float dt)
{
    if (boss->skillState == BOSS_SKILL_NONE) {
        boss->skillTimer -= dt;
        if (boss->skillTimer > 0.0f) return 0;
        BossStartSkill(boss, p);
        boss->skillTimer = boss->raging ? (hardMode ? 2.0f : 3.5f)
                                        : (hardMode ? 8.0f : 12.0f);
    }

    boss->skillTime += dt;
    float t = boss->skillTime;
    float ox = boss->x, oy = boss->y + boss->radius;
    int done = 0;

    switch (boss->skillState) {
        case BOSS_SKILL_DASH: {
            if (t < DASH_ROLL) {
                /* 满屏弹跳翻滚：碰四边反弹，每次撞墙撒一圈龟壳片 */
                float sp = hardMode ? 380.0f : 330.0f;
                float minX = boss->radius, maxX = SCREEN_W - boss->radius;
                float minY = 90.0f, maxY = SCREEN_H - boss->radius - 6.0f;
                boss->x += sinf(boss->skillAngle) * sp * dt;
                boss->y += cosf(boss->skillAngle) * sp * dt;
                int bounced = 0;
                if (boss->x < minX) { boss->x = minX; boss->skillAngle = -boss->skillAngle; bounced = 1; }
                else if (boss->x > maxX) { boss->x = maxX; boss->skillAngle = -boss->skillAngle; bounced = 1; }
                if (boss->y < minY) { boss->y = minY; boss->skillAngle = PI - boss->skillAngle; bounced = 1; }
                else if (boss->y > maxY) { boss->y = maxY; boss->skillAngle = PI - boss->skillAngle; bounced = 1; }
                if (bounced) {
                    ShotStyle s = {.speed = hardMode ? 130.0f : 100.0f, .spin = 300.0f, .radius = 5.0f,
                                   .spriteFirst = SPR_SHELL_FIRST, .spriteCount = SHELL_COUNT};
                    DanmakuRing(pools, boss->x, boss->y, hardMode ? 10 : 6, boss->age, &s);
                }
                boss->skillX = boss->x;      /* 记下翻滚终点，供归位插值 */
                boss->skillY = boss->y;
            } else {
                float home = BossHomeX(boss);
                float f = ClampFloat((t - DASH_ROLL) / DASH_BACK, 0.0f, 1.0f);
                f = f * f * (3.0f - 2.0f * f);
                boss->x = boss->skillX + (home - boss->skillX) * f;
                boss->y = boss->skillY + ((float)BOSS_HOLD_Y - boss->skillY) * f;
                if (t >= DASH_ROLL + DASH_BACK) {
                    boss->x = home;
                    boss->y = (float)BOSS_HOLD_Y;
                    done = 1;
                }
            }
            break;
        }
        case BOSS_SKILL_BOOMERANG:
            while (boss->skillShots < 3 && t >= BOOMERANG_GAP * (float)boss->skillShots) {
                float off = ((float)boss->skillShots - 1.0f) * 0.2f;
                int n = hardMode ? 6 : 4;
                ShotStyle s = {.speed = hardMode ? 160.0f : 140.0f, .turn = 115.0f, .spin = 360.0f,
                               .radius = 5.0f,
                               .spriteFirst = SPR_SHELL_FIRST, .spriteCount = SHELL_COUNT};
                DanmakuFan(pools, ox, oy, n, off, 1.3f, &s);
                s.turn = -115.0f;
                s.spin = -360.0f;
                DanmakuFan(pools, ox, oy, n, -off, 1.3f, &s);
                boss->skillShots++;
            }
            done = t >= BOOMERANG_GAP * 3.0f;
            break;
        case BOSS_SKILL_LASER:
            if (t >= LASER_WARN && t < LASER_WARN + LASER_FIRE) {
                float a[LASER_BEAMS];
                int n = LaserAngles(boss, a);
                ShotStyle s = {.speed = 420.0f, .radius = 5.0f,
                               .spriteFirst = SPR_ORB_FIRST, .spriteCount = ORB_COUNT};
                for (int k = 0; k < n; k++) DanmakuShot(pools, ox, oy, a[k], &s, boss->skillShots + k);
                boss->skillShots++;
            }
            done = t >= LASER_WARN + LASER_FIRE;
            break;
        default:
            done = 1;
            break;
    }
    if (done) boss->skillState = BOSS_SKILL_NONE;
    return 1;
}

/* 激光预警线：越接近发射越粗越亮，并闪烁。 */
static void BossDrawWarning(const Enemy *e)
{
    if (e->skillState != BOSS_SKILL_LASER || e->skillTime >= LASER_WARN) return;
    float pr = e->skillTime / LASER_WARN;
    float blink = 0.5f + 0.5f * sinf(e->skillTime * 30.0f);
    Vector2 o = {e->x, e->y + e->radius};
    float a[LASER_BEAMS];
    int n = LaserAngles(e, a);
    for (int k = 0; k < n; k++) {
        Vector2 end = {o.x + sinf(a[k]) * 900.0f, o.y + cosf(a[k]) * 900.0f};
        DrawLineEx(o, end, 1.0f + 3.0f * pr,
                   (Color){255, 60, 60, (unsigned char)(110.0f + 120.0f * pr * blink)});
    }
    DrawCircleV(o, 6.0f + 10.0f * pr, (Color){255, 90, 90, (unsigned char)(80.0f + 100.0f * pr)});
}

const char *EnemyBossSkillName(const Enemy *e)
{
    if (e == NULL) return "";
    switch (e->skillState) {
        case BOSS_SKILL_DASH:      return "缩壳冲撞·无敌";
        case BOSS_SKILL_BOOMERANG: return "回旋壳片";
        case BOSS_SKILL_LASER:     return "预警激光";
        default:                   return "";
    }
}

static void UpdateBoss(Enemy *boss, Pools *pools, const Player *p, float dt)
{
    if (!boss->arrived) {
        boss->y += boss->speed * dt;
        if (boss->y < BOSS_HOLD_Y) return;
        boss->y = BOSS_HOLD_Y;
        boss->arrived = 1;
        boss->baseX = ClampFloat(boss->baseX, 115.0f, SCREEN_W - 115.0f);
    }
    BossSummon(boss, pools, dt);
    if (BossUpdateSkill(boss, pools, p, dt)) return;

    boss->moveTime += dt;
    boss->x = BossHomeX(boss);
    BossSpiral(boss, pools, dt);
    boss->fireTimer -= dt;
    if (boss->fireTimer <= 0.0f) {
        BossAttack(boss, pools, p);
        boss->fireTimer = hardMode ? (boss->raging ? 0.8f : 1.2f)
                                   : (boss->raging ? 1.7f : 2.4f);
    }
}

/* 不耐烦小恐龙：偶数轮朝玩家扔蛇形斑点蛋，奇数轮吐一圈打旋的小火球。 */
static void DinoVolley(Enemy *e, Pools *pools, const Player *p, int index)
{
    float ox = e->x, oy = e->y + e->radius + 6.0f;
    if (e->attackStep % 2 == 0) {
        ShotStyle egg = {.speed = hardMode ? 150.0f : 120.0f,
                         .waveAmp = hardMode ? 14.0f : 10.0f, .waveFreq = 6.0f,
                         .spin = (index % 2) ? 200.0f : -200.0f, .radius = 5.0f,
                         .spriteFirst = SPR_EGG_FIRST, .spriteCount = EGG_COUNT};
        float aim = p ? DanmakuAimAngle(ox, oy, p->x, p->y) : 0.0f;
        DanmakuFan(pools, ox, oy, 3, aim, hardMode ? 0.5f : 0.8f, &egg);
    } else {
        ShotStyle fire = {.speed = hardMode ? 115.0f : 95.0f,
                          .turn = (index % 2) ? 40.0f : -40.0f, .radius = 5.0f,
                          .spriteFirst = SPR_FLAME_FIRST, .spriteCount = FLAME_COUNT};
        DanmakuRing(pools, ox, e->y, hardMode ? 8 : 5, e->age, &fire);
    }
    e->attackStep++;
}

void EnemyUpdateAll(Pools *pools, const Player *p, float dt)
{
    for (int i = 0; i < ENEMY_CAP; i++) {
        Enemy *e = &pools->enemies[i];
        if (!e->active || e->pending) continue;

        e->previousX = e->x;
        e->previousY = e->y;
        e->age += dt;

        if (e->kind == ENEMY_BOSS) {
            UpdateBoss(e, pools, p, dt);
            continue;
        }

        e->y += e->speed * dt;
        switch (e->kind) {
            case ENEMY_LINE:
                break;
            case ENEMY_SINE:
                e->x = e->baseX + 50.0f * sinf(e->age * 3.0f);
                break;
            case ENEMY_CHASE:
                if (p != NULL) {
                    float vx = ClampFloat((p->x - e->x) * 2.0f, -80.0f, 80.0f);
                    e->x += vx * dt;
                }
                break;
            case ENEMY_SHOOT:
                if (e->y - e->radius >= 0.0f && e->y - e->radius <= SCREEN_H) {
                    e->fireTimer -= dt;
                    if (e->fireTimer <= 0.0f) {
                        DinoVolley(e, pools, p, i);
                        e->fireTimer = hardMode ? 1.2f : 2.2f;
                    }
                }
                break;
            default:
                break;
        }
        e->x = ClampFloat(e->x, e->radius, SCREEN_W - e->radius);

        /* 普通敌机完全离场后由 PoolEndFrame 回收，避免阻塞通关和后续波次。 */
        if (e->y - e->radius > SCREEN_H) e->pending = 1;
    }
}

/* 图集不可用时的几何图形回退（原绘制代码）。 */
static void EnemyDrawFallback(const Pools *pools)
{
    for (int i = 0; i < ENEMY_CAP; i++) {
        const Enemy *e = &pools->enemies[i];
        if (!e->active || e->pending) continue;

        Color color;
        switch (e->kind) {
            case ENEMY_LINE:  color = RED;       break;
            case ENEMY_SINE:  color = DARKGREEN; break;
            case ENEMY_CHASE: color = ORANGE;    break;
            case ENEMY_SHOOT: color = PURPLE;    break;
            case ENEMY_BOSS:  color = e->raging ? RED : VIOLET; break;
            default:          color = GRAY;      break;
        }

        switch (e->kind) {
            case ENEMY_LINE:
                DrawRectangle((int)e->x - 12, (int)e->y - 12, 24, 24, color);
                break;
            case ENEMY_SINE:
                DrawCircle((int)e->x, (int)e->y, (int)e->radius, color);
                break;
            case ENEMY_CHASE:
                DrawTriangle((Vector2){e->x, e->y + 15},
                             (Vector2){e->x + 15, e->y - 15},
                             (Vector2){e->x - 15, e->y - 15}, color);
                break;
            case ENEMY_SHOOT:
                DrawCircle((int)e->x, (int)e->y, (int)e->radius, color);
                DrawCircleLines((int)e->x, (int)e->y, (int)e->radius + 3, color);
                DrawRectangle((int)e->x - 4, (int)e->y + 10, 8, 14, color);
                break;
            case ENEMY_BOSS:
                DrawRectangle((int)e->x - 54, (int)e->y - 12, 108, 25, color);
                DrawCircle((int)e->x, (int)e->y, (int)e->radius, color);
                DrawCircle((int)e->x, (int)e->y, 17, DARKPURPLE);
                DrawCircle((int)e->x, (int)e->y, 8, GOLD);
                DrawRectangle((int)e->x - 5, (int)e->y + 22, 10, 22, color);
                break;
            default:
                break;
        }

        if (e->kind == ENEMY_BOSS) { BossDrawWarning(e); continue; }
        int barWidth = (int)(e->radius * 2);
        int barX = (int)(e->x - e->radius);
        int barY = (int)(e->y - e->radius - 8);
        DrawRectangle(barX, barY, barWidth, 3, LIGHTGRAY);
        if (e->maxHp > 0) {
            DrawRectangle(barX, barY, barWidth * e->hp / e->maxHp, 3, color);
        }
    }
}

static Color BarColor(EnemyKind kind)
{
    switch (kind) {
        case ENEMY_LINE:  return (Color){255,  90, 150, 255};
        case ENEMY_SINE:  return (Color){ 40, 200, 170, 255};
        case ENEMY_CHASE: return (Color){255, 140,  40, 255};
        case ENEMY_SHOOT: return (Color){150,  90, 240, 255};
        default:          return GRAY;
    }
}

void EnemyDrawAll(const Pools *pools)
{
    if (!SpritesReady()) {
        EnemyDrawFallback(pools);
        return;
    }

    /* 第一段：全部贴图连续绘制，同一纹理合批 */
    SpritesBegin();
    for (int i = 0; i < ENEMY_CAP; i++) {
        const Enemy *e = &pools->enemies[i];
        if (!e->active || e->pending) continue;
        if (e->kind == ENEMY_BOSS) {
            if (e->skillState == BOSS_SKILL_DASH) {
                /* 缩壳：缩小、偏冷色、高速旋转 */
                SpriteDrawEx(e->raging ? SPR_BOSS_RAGE : SPR_BOSS, e->x, e->y, 0.78f,
                             e->skillTime * 900.0f, (Color){210, 220, 255, 255});
            } else {
                float bob = sinf(e->moveTime * 2.2f) * 2.5f;
                SpriteDraw(e->raging ? SPR_BOSS_RAGE : SPR_BOSS, e->x, e->y + bob, 1.0f, 0.0f);
            }
        } else {
            SpriteId id = (e->kind == ENEMY_LINE || e->kind == ENEMY_SINE)
                          ? SPR_DINO_HAPPY : SPR_DINO_GRUMPY;
            float wobble = sinf(e->age * 6.0f + (float)i) * 6.0f;
            SpriteDraw(id, e->x, e->y, e->radius / 21.0f, wobble);
        }
    }
    SpritesEnd();

    /* 第二段：Boss 激光预警线 + 普通敌机血条 */
    for (int i = 0; i < ENEMY_CAP; i++) {
        const Enemy *e = &pools->enemies[i];
        if (!e->active || e->pending) continue;
        if (e->kind == ENEMY_BOSS) { BossDrawWarning(e); continue; }
        int barWidth = (int)(e->radius * 2);
        int barX = (int)(e->x - e->radius);
        int barY = (int)(e->y - e->radius * 1.9f - 4);
        DrawRectangle(barX, barY, barWidth, 3, (Color){220, 220, 220, 200});
        if (e->maxHp > 0) {
            DrawRectangle(barX, barY, barWidth * e->hp / e->maxHp, 3, BarColor(e->kind));
        }
    }
}

const Enemy *EnemyFindBoss(const Pools *pools)
{
    for (int i = 0; i < ENEMY_CAP; i++) {
        const Enemy *e = &pools->enemies[i];
        if (e->active && !e->pending && e->kind == ENEMY_BOSS) return e;
    }
    return NULL;
}
