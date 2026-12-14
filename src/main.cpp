// M0 skeleton: window + fixed-timestep game loop.
#include "raylib.h"

int main()
{
    InitWindow(1280, 720, "Racing Game");
    SetTargetFPS(60);

    const float physicsHz = 120.0f;
    const float physicsDt = 1.0f / physicsHz;
    float accumulator = 0.0f;
    float prevTime = GetTime();

    while (!WindowShouldClose())
    {
        float now = GetTime();
        float frameTime = now - prevTime;
        prevTime = now;
        if (frameTime > 0.25f) frameTime = 0.25f; // avoid spiral of death
        accumulator += frameTime;

        while (accumulator >= physicsDt)
        {
            // physics step placeholder
            accumulator -= physicsDt;
        }
        float alpha = accumulator / physicsDt; // interpolation factor (unused yet)
        (void)alpha;

        BeginDrawing();
        ClearBackground(RAYWHITE);
        DrawText("M0 skeleton - press ESC to exit", 20, 20, 20, DARKGRAY);
        EndDrawing();

        if (IsKeyPressed(KEY_ESCAPE)) break;
    }

    CloseWindow();
    return 0;
}