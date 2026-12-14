// Racing game — entry point and main loop.
// Fixed-timestep physics (120 Hz) + render interpolation.
#include "car.h"
#include "camera.h"
#include "input.h"
#include "physics.h"
#include "track.h"

#include "raylib.h"
#include "raymath.h"
#include <cmath>
#include <cstdio>
#include <string>

int main()
{
    InitWindow(1280, 720, "Racing — M1");
    SetTargetFPS(60);
    SetExitKey(KEY_NULL); // Esc handled by input module

    // ---- data ----
    CarParams params{};
    std::string err;
    if (!LoadCarParams("assets/cars/porsche_like.car", params, err)) {
        printf("Failed to load car: %s\n", err.c_str());
        CloseWindow();
        return 1;
    }
    Track track{};
    if (!LoadTrack("assets/tracks/gp_ring.track", track, err)) {
        printf("Failed to load track: %s\n", err.c_str());
        CloseWindow();
        return 1;
    }
    CarMeshes meshes = BuildCarMeshes(params);
    CarState car{};
    float startYaw = 0.0f;
    car.pos = TrackStartPose(track, startYaw);
    car.yaw = startYaw;
    CameraRig rig;
    CameraInit(rig, car.pos);
    Material trackMat = {};

    InputState in{};
    DriverControls cmd{};
    cmd.autoGearbox = params.autoGearbox;

    // ---- loop ----
    const float physicsDt = 1.0f / 120.0f;
    float accumulator = 0.0f;
    float prevTime = GetTime();

    // for render interpolation
    Vector3 prevPos = car.pos;
    float prevYaw = car.yaw;

    bool quit = false;
    while (!quit && !WindowShouldClose()) {
        float now = GetTime();
        float frameTime = now - prevTime;
        prevTime = now;
        if (frameTime > 0.25f) frameTime = 0.25f;
        accumulator += frameTime;

        UpdateInput(in);
        cmd.throttle = in.throttle;
        cmd.brake = in.brake;
        cmd.steer = in.steer;
        cmd.handbrake = in.handbrake;
        cmd.gearUp = in.gearUp;
        cmd.gearDown = in.gearDown;

        if (in.back) quit = true;

        if (in.cameraToggle) {
            rig.mode = (CamMode)((int)rig.mode + 1 == (int)CamMode::Count
                                        ? 0 : (int)rig.mode + 1);
        }

        prevPos = car.pos;
        prevYaw = car.yaw;
        while (accumulator >= physicsDt) {
            TrackQuery q = QueryTrack(track, car.pos, -1);
            if (q.valid) {
                params.surfaceMuScale = q.muScale;
                params.surfaceDragScale = q.dragScale;
                params.surfaceRollScale = q.rollScale;
            }
            PhysicsStep(params, car, cmd, physicsDt);
            accumulator -= physicsDt;
        }
        cmd.gearUp = cmd.gearDown = false;

        float alpha = accumulator / physicsDt;
        Vector3 rPos = { prevPos.x + (car.pos.x - prevPos.x) * alpha,
                         prevPos.y,
                         prevPos.z + (car.pos.z - prevPos.z) * alpha };
        // yaw interpolation (shortest arc)
        float dyaw = car.yaw - prevYaw;
        while (dyaw > PI) dyaw -= 2 * PI;
        while (dyaw < -PI) dyaw += 2 * PI;
        float rYaw = prevYaw + dyaw * alpha;

        CameraUpdate(rig, rPos, rYaw, car.vx, car.accelLong, frameTime);
        Camera3D cam = GetCamera(rig);

        BeginDrawing();
        ClearBackground((Color){ 135, 180, 235, 255 });
        BeginMode3D(cam);
        DrawPlane((Vector3){ 0, 0, 0 }, (Vector2){ 2000, 2000 },
                  (Color){ 74, 130, 60, 255 });
        DrawMesh(track.roadMesh, trackMat, MatrixIdentity());
        CarState rCar = car;
        rCar.pos = rPos;
        rCar.yaw = rYaw;
        DrawCar(meshes, rCar, params);
        EndMode3D();

        DrawText(TextFormat("%.0f km/h", car.speedKmh()), 20, 20, 32, DARKBLUE);
        DrawText(TextFormat("Gear %d  %.0f rpm", car.gear, car.rpm), 20, 56, 20, DARKGRAY);
        DrawText(TextFormat("cam: %s  [C] cycle  [Esc] quit",
                            CamModeName(rig.mode)), 20, 690, 16, DARKGRAY);
        EndDrawing();
    }

    UnloadCarMeshes(meshes);
    UnloadTrack(track);
    CloseWindow();
    return 0;
}