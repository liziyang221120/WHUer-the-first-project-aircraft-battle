#include "raylib.h"

int main(void)
{
    const int width = 480;
    const int height = 640;
    const float radius = 12.0f;
    float x = 240.0f;
    float y = 540.0f;
    float enemyX = 240.0f;
    float enemyY = 20.0f;

    InitWindow(width, height, "Plane Game");
    SetExitKey(KEY_NULL);
    SetTargetFPS(60);

    while (!WindowShouldClose()) {
        /* 输入与状态更新：放在绘图之前 */
        float step = 220.0f * GetFrameTime();
        enemyY += 90.0f * GetFrameTime();
        if (IsKeyDown(KEY_LEFT))  x -= step;
        if (IsKeyDown(KEY_RIGHT)) x += step;
        if (IsKeyDown(KEY_UP))    y -= step;
        if (IsKeyDown(KEY_DOWN))  y += step;

        if (x < radius) x = radius;
        if (x > width - radius) x = width - radius;
        if (y < radius) y = radius;
        if (y > height - radius) y = height - radius;

        BeginDrawing();
        ClearBackground(RAYWHITE);
        DrawRectangle((int)enemyX - 12, (int)enemyY - 12, 24, 24, RED);
        DrawCircle((int)x, (int)y, radius, BLUE);
        EndDrawing();
    }

    CloseWindow();
    return 0;
}
