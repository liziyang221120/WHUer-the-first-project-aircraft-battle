#include "enemy.h"

#include <math.h>
#include <string.h>

static const char *typeNames[ENEMY_TYPE_COUNT] = {
    "LINE", "SINE", "CHASE", "SHOOT", "BOSS"
};
static const int typeHp[ENEMY_TYPE_COUNT] = {1, 2, 3, 4, 120};
static const int typePoints[ENEMY_TYPE_COUNT] = {100, 150, 220, 300, 5000};
static const float typeRadius[ENEMY_TYPE_COUNT] = {12, 14, 15, 17, 38};
static const DropKind typeDrops[ENEMY_TYPE_COUNT] = {
    DROP_FIRE, DROP_SHIELD, DROP_LIFE, DROP_BOMB, DROP_NONE
};

static float ClampFloat(float value, float minimum, float maximum)
{
    if (value < minimum) return minimum;
    if (value > maximum) return maximum;
    return value;
}

int EnemyTypeFromName(const char *name, EnemyType *type)
{
    for (int i = 0; i < ENEMY_TYPE_COUNT; i++) {
        if (strcmp(name, typeNames[i]) == 0) {
            *type = (EnemyType)i;
            return 1;
        }
    }
    return 0;
}

Color EnemyTypeColor(EnemyType type)
{
    switch (type) {
        case ENEMY_LINE: return RED;
        case ENEMY_SINE: return DARKGREEN;
        case ENEMY_CHASE: return ORANGE;
        case ENEMY_SHOOT: return PURPLE;
        case ENEMY_BOSS: return VIOLET;
        default: return GRAY;
    }
}

void EnemySystemInit(EnemySystem *system)
{
    *system = (EnemySystem){0};
    system->enemyFreeHead = 0;
    for (int i = 0; i < ENEMY_CAP; i++) {
        system->enemies[i].nextFree = i + 1;
    }
    system->enemies[ENEMY_CAP - 1].nextFree = -1;
}

int EnemySpawn(EnemySystem *system, EnemyType type,
               float x, float y, float speed)
{
    int index = system->enemyFreeHead;
    if (index == -1 || type < ENEMY_LINE || type >= ENEMY_TYPE_COUNT) {
        return -1;
    }

    Enemy *enemy = &system->enemies[index];
    system->enemyFreeHead = enemy->nextFree;
    *enemy = (Enemy){
        .active = 1,
        .nextFree = -1,
        .type = type,
        .x = x,
        .y = y,
        .previousX = x,
        .previousY = y,
        .baseX = x,
        .speed = speed,
        .radius = typeRadius[type],
        .fireTimer = 0.8f,
        .hp = typeHp[type],
        .maxHp = typeHp[type],
        .points = typePoints[type],
        .drop = typeDrops[type]
    };
    system->enemyCount++;
    return index;
}

static void ReleaseEnemy(EnemySystem *system, int index)
{
    Enemy *enemy = &system->enemies[index];
    enemy->active = 0;
    enemy->pending = 0;
    enemy->nextFree = system->enemyFreeHead;
    system->enemyFreeHead = index;
    system->enemyCount--;
}

void EnemyMarkRemove(EnemySystem *system, int index)
{
    if (index >= 0 && index < ENEMY_CAP && system->enemies[index].active &&
        system->enemies[index].type != ENEMY_BOSS) {
        system->enemies[index].pending = 1;
    }
}

/* A kill result is produced once, before the slot is recycled. */
EnemyHit EnemyDamage(EnemySystem *system, int index, int damage)
{
    EnemyHit result = {0};
    if (index < 0 || index >= ENEMY_CAP || damage <= 0) return result;
    Enemy *enemy = &system->enemies[index];
    if (!enemy->active || enemy->pending) return result;
    enemy->hp = damage >= enemy->hp ? 0 : enemy->hp - damage;
    if (enemy->type == ENEMY_BOSS && !enemy->raging &&
        enemy->hp <= enemy->maxHp / 2) {
        enemy->raging = 1;
        if (enemy->fireTimer > 0.9f) enemy->fireTimer = 0.9f;
    }
    if (enemy->hp > 0) return result;

    enemy->pending = 1;
    result.killed = 1;
    result.bossKilled = enemy->type == ENEMY_BOSS;
    result.points = enemy->points;
    result.drop = enemy->drop;
    result.x = enemy->x;
    result.y = enemy->y;
    return result;
}

static void BossAttack(Enemy *boss, BulletPool *bullets, float playerX, float playerY)
{
    float speed = boss->raging ? 160.0f : 125.0f;
    float originY = boss->y + boss->radius + 6;
    if (boss->attackStep % 2 == 0) {
        int count = boss->raging ? 11 : 7;
        float step = boss->raging ? 0.14f : 0.22f;
        for (int i = 0; i < count; i++) {
            float angle = (i - (count - 1) * 0.5f) * step;
            BulletSpawn(bullets, SIDE_ENEMY, boss->x, originY,
                        sinf(angle) * speed, cosf(angle) * speed, 5);
        }
    } else {
        float dx = playerX - boss->x;
        float dy = playerY - originY;
        float length = sqrtf(dx * dx + dy * dy);
        if (length < 0.001f) {
            dx = 0;
            dy = 1;
            length = 1;
        }
        dx /= length;
        dy /= length;
        int count = boss->raging ? 3 : 1;
        for (int i = 0; i < count; i++) {
            float angle = (i - (count - 1) * 0.5f) * 0.12f;
            float vx = dx * cosf(angle) - dy * sinf(angle);
            float vy = dx * sinf(angle) + dy * cosf(angle);
            BulletSpawn(bullets, SIDE_ENEMY, boss->x, originY,
                        vx * speed, vy * speed, 5);
        }
    }
    boss->attackStep++;
}

static void UpdateBoss(Enemy *boss, BulletPool *bullets, float playerX,
                       float playerY, float dt, int screenWidth)
{
    if (!boss->arrived) {
        boss->y += boss->speed * dt;
        if (boss->y < BOSS_HOLD_Y) return;
        boss->y = BOSS_HOLD_Y;
        boss->arrived = 1;
        boss->baseX = ClampFloat(boss->baseX, 115, screenWidth - 115);
    }
    boss->moveTime += dt;
    boss->x = boss->baseX + 65.0f * sinf(boss->moveTime * 0.7f);
    boss->fireTimer -= dt;
    if (boss->fireTimer <= 0) {
        BossAttack(boss, bullets, playerX, playerY);
        boss->fireTimer = boss->raging ? 0.9f : 1.5f;
    }
}

void EnemySystemUpdate(EnemySystem *system, BulletPool *bullets,
                       float playerX, float playerY, float dt,
                       int screenWidth, int screenHeight)
{
    for (int i = 0; i < ENEMY_CAP; i++) {
        Enemy *enemy = &system->enemies[i];
        if (!enemy->active || enemy->pending) continue;

        enemy->previousX = enemy->x;
        enemy->previousY = enemy->y;
        enemy->age += dt;
        if (enemy->type == ENEMY_BOSS) {
            UpdateBoss(enemy, bullets, playerX, playerY, dt, screenWidth);
            continue;
        }
        enemy->y += enemy->speed * dt;

        switch (enemy->type) {
            case ENEMY_LINE:
                break;
            case ENEMY_SINE:
                enemy->x = enemy->baseX + 50.0f * sinf(enemy->age * 3.0f);
                break;
            case ENEMY_CHASE: {
                float vx = ClampFloat((playerX - enemy->x) * 2.0f, -80.0f, 80.0f);
                enemy->x += vx * dt;
                break;
            }
            case ENEMY_SHOOT:
                if (enemy->y - enemy->radius >= 0.0f &&
                    enemy->y - enemy->radius <= screenHeight) {
                    enemy->fireTimer -= dt;
                    if (enemy->fireTimer <= 0.0f) {
                        BulletSpawn(bullets, SIDE_ENEMY, enemy->x,
                                    enemy->y + enemy->radius + 6, 0, 190, 5);
                        enemy->fireTimer = 1.2f;
                    }
                }
                break;
            default:
                break;
        }
        enemy->x = ClampFloat(enemy->x, enemy->radius,
                              screenWidth - enemy->radius);
    }

}

void EnemySystemEndFrame(EnemySystem *system, int screenHeight)
{
    for (int i = 0; i < ENEMY_CAP; i++) {
        Enemy *enemy = &system->enemies[i];
        if (enemy->active &&
            (enemy->pending || (enemy->type != ENEMY_BOSS &&
                                enemy->y - enemy->radius > screenHeight))) {
            ReleaseEnemy(system, i);
        }
    }
}

void EnemySystemDraw(const EnemySystem *system)
{
    for (int i = 0; i < ENEMY_CAP; i++) {
        const Enemy *enemy = &system->enemies[i];
        if (!enemy->active || enemy->pending) continue;

        Color color = EnemyTypeColor(enemy->type);
        if (enemy->raging) color = RED;
        switch (enemy->type) {
            case ENEMY_LINE:
                DrawRectangle((int)enemy->x - 12, (int)enemy->y - 12,
                              24, 24, color);
                break;
            case ENEMY_SINE:
                DrawCircleV((Vector2){enemy->x, enemy->y}, enemy->radius, color);
                break;
            case ENEMY_CHASE:
                DrawTriangle((Vector2){enemy->x, enemy->y + 15},
                             (Vector2){enemy->x + 15, enemy->y - 15},
                             (Vector2){enemy->x - 15, enemy->y - 15}, color);
                break;
            case ENEMY_SHOOT:
                DrawCircleV((Vector2){enemy->x, enemy->y}, enemy->radius, color);
                DrawCircleLines((int)enemy->x, (int)enemy->y,
                                enemy->radius + 3, color);
                DrawRectangle((int)enemy->x - 4, (int)enemy->y + 10,
                              8, 14, color);
                break;
            case ENEMY_BOSS:
                DrawRectangle((int)enemy->x - 54, (int)enemy->y - 12, 108, 25, color);
                DrawCircleV((Vector2){enemy->x, enemy->y}, enemy->radius, color);
                DrawCircleV((Vector2){enemy->x, enemy->y}, 17, DARKPURPLE);
                DrawCircleV((Vector2){enemy->x, enemy->y}, 8, GOLD);
                DrawRectangle((int)enemy->x - 5, (int)enemy->y + 22, 10, 22, color);
                break;
            default:
                break;
        }

        if (enemy->type == ENEMY_BOSS) continue;
        int barWidth = (int)(enemy->radius * 2);
        int barX = (int)(enemy->x - enemy->radius);
        int barY = (int)(enemy->y - enemy->radius - 8);
        DrawRectangle(barX, barY, barWidth, 3, LIGHTGRAY);
        DrawRectangle(barX, barY, barWidth * enemy->hp / enemy->maxHp, 3, color);
    }

}

const Enemy *EnemyFindBoss(const EnemySystem *system)
{
    for (int i = 0; i < ENEMY_CAP; i++) {
        const Enemy *enemy = &system->enemies[i];
        if (enemy->active && !enemy->pending && enemy->type == ENEMY_BOSS) return enemy;
    }
    return NULL;
}
