#include "raylib.h"
#include "game_types.h"
#include "player.h"
#include "pool.h"
#include "bullet.h"
#include <stdio.h>

int main(void)
{
    Player player = {0};
    Pools pools;
    Stats stats = {0};
    float enemyX = 240.0f;
    float enemyY = 20.0f;

    PlayerReset(&player);   
    PoolInit(&pools);       

    InitWindow(SCREEN_W, SCREEN_H, "Plane Game");
    SetTargetFPS(60);

    while (!WindowShouldClose()) {
        float dt = GetFrameTime();
        float dx = 0.0f, dy = 0.0f;
        enemyY += 90.0f * dt;

        if (IsKeyDown(KEY_LEFT))  dx -= 1.0f;
        if (IsKeyDown(KEY_RIGHT)) dx += 1.0f;
        if (IsKeyDown(KEY_UP))    dy -= 1.0f;
        if (IsKeyDown(KEY_DOWN))  dy += 1.0f;
        MovePlayer(&player, dx, dy, dt);

        if (player.x < player.radius) player.x = player.radius;
        if (player.x > SCREEN_W - player.radius) player.x = SCREEN_W - player.radius;
        if (player.y < player.radius) player.y = player.radius;
        if (player.y > SCREEN_H - player.radius) player.y = SCREEN_H - player.radius;

        PlayerUpdate(&player, &pools, &stats, dt);   
        BulletUpdateAll(&pools, dt);                 

        BeginDrawing();
        ClearBackground(RAYWHITE);
        DrawRectangle((int)enemyX - 12, (int)enemyY - 12, 24, 24, RED);
        BulletDrawAll(&pools);                       
        DrawCircle((int)player.x, (int)player.y, player.radius, BLUE);
        DrawText(TextFormat("shots: %d", stats.shots), 10, 10, 20, DARKGRAY);
        EndDrawing();

        PoolEndFrame(&pools);                   
    }

    CloseWindow();
    return 0;
}
