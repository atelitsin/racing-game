#include "input.h"

#include "raylib.h"
#include <cmath>

void UpdateInput(InputState& in)
{
    // reset edge events
    in.gearUp = in.gearDown = in.cameraToggle = in.confirm = in.back = in.reset = false;
    in.navUp = in.navDown = in.cycleTrack = false;

    float kbThrottle = 0.0f, kbBrake = 0.0f, kbSteer = 0.0f;
    bool kbHandbrake = false;
    bool gpSeen = false;

    // ---- keyboard ----
    if (IsKeyDown(KEY_W) || IsKeyDown(KEY_UP)) kbThrottle = 1.0f;
    if (IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN)) kbBrake = 1.0f;
    if (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT)) kbSteer -= 1.0f;
    if (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) kbSteer += 1.0f;
    kbHandbrake = IsKeyDown(KEY_SPACE);

    if (IsKeyPressed(KEY_ONE)) in.gearDown = true;
    if (IsKeyPressed(KEY_TWO)) in.gearUp = true;
    if (IsKeyPressed(KEY_C)) in.cameraToggle = true;
    if (IsKeyPressed(KEY_ENTER)) in.confirm = true;
    if (IsKeyPressed(KEY_ESCAPE)) in.back = true;
    if (IsKeyPressed(KEY_R)) in.reset = true;
    if (IsKeyPressed(KEY_T)) in.cycleTrack = true;
    if (IsKeyPressed(KEY_W) || IsKeyPressed(KEY_UP)) in.navUp = true;
    if (IsKeyPressed(KEY_S) || IsKeyPressed(KEY_DOWN)) in.navDown = true;

    // ---- gamepad ----
    int gp = 0;
    if (IsGamepadAvailable(gp)) {
        float lx = GetGamepadAxisMovement(gp, GAMEPAD_AXIS_LEFT_X);
        // dead zone
        const float dz = 0.12f;
        float ax = (fabsf(lx) < dz) ? 0.0f : lx;
        float rt = GetGamepadAxisMovement(gp, GAMEPAD_AXIS_RIGHT_TRIGGER);
        float lt = GetGamepadAxisMovement(gp, GAMEPAD_AXIS_LEFT_TRIGGER);
        // triggers report 0..1 on some backends, -1..1 on others
        rt = (rt < 0.0f) ? (rt + 1.0f) * 0.5f : rt;
        lt = (lt < 0.0f) ? (lt + 1.0f) * 0.5f : lt;

        bool analog = fabsf(ax) > dz || rt > 0.02f || lt > 0.02f;
        if (analog) gpSeen = true;

        if (analog) in.steer = ax;
        if (rt > 0.02f) in.throttle = rt;
        if (lt > 0.02f) in.brake = lt;
        in.handbrake = in.handbrake || IsGamepadButtonDown(gp, GAMEPAD_BUTTON_RIGHT_TRIGGER_2);

        if (IsGamepadButtonPressed(gp, GAMEPAD_BUTTON_LEFT_THUMB)) in.handbrake = true;
        if (IsGamepadButtonPressed(gp, GAMEPAD_BUTTON_RIGHT_FACE_DOWN)) in.gearDown = true;
        if (IsGamepadButtonPressed(gp, GAMEPAD_BUTTON_RIGHT_FACE_UP)) in.gearUp = true;
        if (IsGamepadButtonPressed(gp, GAMEPAD_BUTTON_RIGHT_FACE_LEFT)) in.reset = true;
        if (IsGamepadButtonPressed(gp, GAMEPAD_BUTTON_MIDDLE_RIGHT) ||
            IsGamepadButtonPressed(gp, GAMEPAD_BUTTON_MIDDLE_LEFT)) in.cameraToggle = true;
        if (IsGamepadButtonPressed(gp, GAMEPAD_BUTTON_RIGHT_FACE_DOWN)) in.confirm = true;
        if (IsGamepadButtonPressed(gp, GAMEPAD_BUTTON_MIDDLE)) in.back = true;
        if (IsGamepadButtonPressed(gp, GAMEPAD_BUTTON_LEFT_FACE_UP)) in.navUp = true;
        if (IsGamepadButtonPressed(gp, GAMEPAD_BUTTON_LEFT_FACE_DOWN)) in.navDown = true;
        // B button (raylib 5.5 exposes no D-pad buttons; face buttons only)
        if (IsGamepadButtonPressed(gp, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT)) in.cycleTrack = true;
    }

    // keyboard wins when no analog gamepad activity (simple, predictable)
    if (!gpSeen) {
        in.throttle = kbThrottle;
        in.brake = kbBrake;
        in.steer = kbSteer;
    }
    in.handbrake = kbHandbrake || in.handbrake;
    in.gamepad = gpSeen;
}