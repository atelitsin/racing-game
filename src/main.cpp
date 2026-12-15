// Racing game — entry point and main loop.
// Fixed-timestep physics (120 Hz) + render interpolation.
// State machine: Menu -> Countdown -> Racing -> Finished -> Menu.
#include "camera.h"
#include "car.h"
#include "gamestate.h"
#include "hud.h"
#include "input.h"
#include "physics.h"
#include "storage.h"
#include "track.h"

#include "raylib.h"
// raymath.h itself triggers -Wmissing-field-initializers; not our code, silence around the include.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#include "raymath.h"
#pragma GCC diagnostic pop
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

namespace {

// Collect every *.track file in the given folder, sorted by name.
// Adding a new track = dropping a file in assets/tracks; no code changes needed.
std::vector<std::string> ListTracks(const std::string& dir)
{
    std::vector<std::string> out;
    std::error_code ec;
    if (!std::filesystem::is_directory(dir, ec)) return out;
    for (const auto& e : std::filesystem::directory_iterator(dir, ec)) {
        if (e.is_regular_file() && e.path().extension() == ".track")
            out.push_back(e.path().string());
    }
    std::sort(out.begin(), out.end());
    return out;
}

// Park the car on the grid and reset interpolation/camera state.
void ResetCarToStart(CarState& car, const Track& track, CameraRig& rig)
{
    float yaw = 0.0f;
    car.pos = TrackStartPose(track, yaw);
    car.yaw = yaw;
    car.roll = 0.0f;
    car.pitch = 0.0f;
    car.steerAngle = 0.0f;
    car.steerTarget = 0.0f;
    car.vx = 0.0f;
    car.vy = 0.0f;
    car.yawRate = 0.0f;
    car.rpm = 0.0f;
    car.gear = 1;
    car.wheelSpin = 0.0f;
    car.wheelSlip = 0.0f;
    car.shiftTimer = 0.0f;
    car.accelLong = 0.0f;
    car.accelLat = 0.0f;
    CameraInit(rig, car.pos);
}

// Respawn the car at its nearest track sample, pointing along the tangent.
void RespawnOnTrack(CarState& car, const Track& track)
{
    TrackQuery q = QueryTrack(track, car.pos, -1);
    if (!q.valid) return;
    const TrackSample& s = track.samples[q.sampleIndex];
    car.pos = s.pos;
    car.yaw = atan2f(s.tangent.x, s.tangent.z);
    car.roll = 0.0f;
    car.pitch = 0.0f;
    car.steerAngle = 0.0f;
    car.steerTarget = 0.0f;
    car.vx = 0.0f;
    car.vy = 0.0f;
    car.yawRate = 0.0f;
    car.rpm = 0.0f;
    car.gear = 1;
    car.wheelSpin = 0.0f;
    car.wheelSlip = 0.0f;
    car.shiftTimer = 0.0f;
    car.accelLong = 0.0f;
    car.accelLat = 0.0f;
}

} // namespace

int main()
{
    InitWindow(1280, 720, "Racing");
    SetTargetFPS(60);
    SetExitKey(KEY_NULL); // Esc handled by the state machine

    // ---- data ----
    CarParams params{};
    std::string err;
    if (!LoadCarParams("assets/cars/porsche_like.car", params, err)) {
        printf("Failed to load car: %s\n", err.c_str());
        CloseWindow();
        return 1;
    }
    std::vector<std::string> trackFiles = ListTracks("assets/tracks");
    if (trackFiles.empty()) {
        printf("No .track files found in assets/tracks\n");
        CloseWindow();
        return 1;
    }
    size_t trackIndex = 0;
    Track track{};
    if (!LoadTrack(trackFiles[trackIndex], track, err)) {
        printf("Failed to load track: %s\n", err.c_str());
        CloseWindow();
        return 1;
    }
    CarMeshes meshes = BuildCarMeshes(params);

    // ---- session state ----
    GameSession session{};
    session.totalSamples = (int)track.samples.size();
    LoadBestLap(track.name, session.record);

    CarState car{};
    CameraRig rig;
    ResetCarToStart(car, track, rig);
    // NOTE: a zero-init Material has shader.locs == NULL; raylib's DrawMesh
    // dereferences it unconditionally, so we must use a real default material.
    Material trackMat = LoadMaterialDefault();

    InputState in{};
    DriverControls cmd{};
    cmd.autoGearbox = params.autoGearbox;

    // ---- loop ----
    const float physicsDt = 1.0f / 120.0f;
    float accumulator = 0.0f;
    float prevTime = GetTime();
    int hint = -1; // nearest-sample hint for track queries

    // for render interpolation
    Vector3 prevPos = car.pos;
    float prevYaw = car.yaw;

    while (!WindowShouldClose() && !session.quitRequested) {
        float now = GetTime();
        float frameTime = now - prevTime;
        prevTime = now;
        if (frameTime > 0.25f) frameTime = 0.25f;

        UpdateInput(in);

        // ---- game state machine ----
        TrackQuery frameQuery = QueryTrack(track, car.pos, hint);
        if (frameQuery.valid) hint = frameQuery.sampleIndex;
        SessionTick(session, in, hint, frameTime);

        if (session.enterRaceRequested) {
            ResetCarToStart(car, track, rig);
            prevPos = car.pos;
            prevYaw = car.yaw;
            accumulator = 0.0f;
            hint = track.startSample;
        }
        if (session.lapJustCompleted) {
            if (session.record <= 0.0f || session.lastLap < session.record) {
                session.record = session.lastLap;
                session.newRecord = true;
                SaveBestLap(track.name, session.record);
            } else {
                session.newRecord = false;
            }
        }

        // ---- input -> driver commands ----
        cmd.throttle = cmd.brake = cmd.steer = 0.0f;
        cmd.handbrake = false;
        cmd.gearUp = cmd.gearDown = false;
        if (session.phase == Phase::Racing) {
            cmd.throttle = in.throttle;
            cmd.brake = in.brake;
            cmd.steer = in.steer;
            cmd.handbrake = in.handbrake;
            cmd.gearUp = in.gearUp;
            cmd.gearDown = in.gearDown;
        }
        if (in.cameraToggle) {
            rig.mode = (CamMode)((int)rig.mode + 1 == (int)CamMode::Count
                                         ? 0 : (int)rig.mode + 1);
        }
        // Menu: T cycles through all .track files found on disk.
        if (in.cycleTrack && session.phase == Phase::Menu && trackFiles.size() > 1) {
            Track next{};
            std::string nextErr;
            size_t nextIndex = (trackIndex + 1) % trackFiles.size();
            if (LoadTrack(trackFiles[nextIndex], next, nextErr)) {
                UnloadTrack(track);
                track = next;
                trackIndex = nextIndex;
                session.totalSamples = (int)track.samples.size();
                session.record = 0.0f;
                LoadBestLap(track.name, session.record);
                hint = -1;
            } else {
                printf("Failed to load track %s: %s\n",
                       trackFiles[nextIndex].c_str(), nextErr.c_str());
            }
        }
        if (in.reset && session.phase == Phase::Racing) {
            RespawnOnTrack(car, track);
            prevPos = car.pos;
            prevYaw = car.yaw;
        }

        // ---- physics (Racing phase only, fixed 120 Hz) ----
        prevPos = car.pos;
        prevYaw = car.yaw;
        if (session.phase == Phase::Racing) {
            accumulator += frameTime;
            while (accumulator >= physicsDt) {
                if (frameQuery.valid) {
                    params.surfaceMuScale = frameQuery.muScale;
                    params.surfaceDragScale = frameQuery.dragScale;
                    params.surfaceRollScale = frameQuery.rollScale;
                }
                PhysicsStep(params, car, cmd, physicsDt);
                accumulator -= physicsDt;
            }
        } else {
            accumulator = 0.0f;
        }
        cmd.gearUp = cmd.gearDown = false;

        float alpha = (session.phase == Phase::Racing)
                          ? accumulator / physicsDt : 0.0f;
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

        // ---- render ----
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

        const Vector2 carXZ = { rPos.x, rPos.z };
        switch (session.phase) {
            case Phase::Menu:
                DrawMenuScreen(session.menuSelection, track.name,
                               session.record, in.gamepad);
                break;
            case Phase::Countdown: {
                DrawCountdownOverlay(session.phaseTime);
                HudRaceInfo info;
                info.speedKmh = car.speedKmh();
                info.rpm = car.rpm;
                info.rpmMax = params.maxRpm;
                info.gear = car.gear;
                info.lapTime = 0.0f;
                info.bestLap = session.bestLap;
                info.record = session.record;
                info.trackName = track.name;
                info.camName = CamModeName(rig.mode);
                info.gamepad = in.gamepad;
                DrawRaceHUD(info, track, carXZ);
                break;
            }
            case Phase::Racing: {
                HudRaceInfo info;
                info.speedKmh = car.speedKmh();
                info.rpm = car.rpm;
                info.rpmMax = params.maxRpm;
                info.gear = car.gear;
                info.lapTime = session.lapTime;
                info.bestLap = session.bestLap;
                info.record = session.record;
                info.offTrack = frameQuery.valid && frameQuery.offTrack;
                info.trackName = track.name;
                info.camName = CamModeName(rig.mode);
                info.gamepad = in.gamepad;
                DrawRaceHUD(info, track, carXZ);
                break;
            }
            case Phase::Finished:
                DrawFinishScreen(session.lastLap, session.bestLap,
                                 session.record, session.newRecord);
                break;
        }
        EndDrawing();
    }

    UnloadCarMeshes(meshes);
    UnloadTrack(track);
    UnloadMaterial(trackMat);
    CloseWindow();
    return 0;
}