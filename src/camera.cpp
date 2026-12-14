#include "camera.h"

#include <cmath>

static float Approach(float cur, float target, float rate, float dt)
{
    // exponential smoothing: frame-rate independent
    float t = 1.0f - expf(-rate * dt);
    return cur + (target - cur) * t;
}

void CameraInit(CameraRig& rig, Vector3 startPos)
{
    rig = {};
    rig.pos = { startPos.x, startPos.y + 3.0f, startPos.z - 8.0f };
}

void CameraUpdate(CameraRig& rig, Vector3 carPos, float carYaw, float speed,
                  float longAccel, float dt)
{
    (void)longAccel; // reserved for future accel-based pullback
    Vector3 fwd = { sinf(carYaw), 0.0f, cosf(carYaw) };

    // speed-dependent chase distance / height (slight lag at speed)
    float spd01 = fminf(speed / 70.0f, 1.0f);
    float dist = 7.0f + 2.5f * spd01;
    float height = 2.6f + 0.6f * spd01;

    Vector3 target = { carPos.x - fwd.x * dist, carPos.y + height, carPos.z - fwd.z * dist };

    if (rig.mode == CamMode::Chase) {
        float rate = 5.0f + 4.0f * spd01; // stiffer at speed -> less jitter, more lag feel
        rig.pos.x = Approach(rig.pos.x, target.x, rate, dt);
        rig.pos.y = Approach(rig.pos.y, target.y, rate * 0.8f, dt);
        rig.pos.z = Approach(rig.pos.z, target.z, rate, dt);
        Vector3 lookTarget = { carPos.x + fwd.x * 6.0f, carPos.y + 1.2f, carPos.z + fwd.z * 6.0f };
        rig.look.x = Approach(rig.look.x, lookTarget.x, 8.0f, dt);
        rig.look.y = Approach(rig.look.y, lookTarget.y, 8.0f, dt);
        rig.look.z = Approach(rig.look.z, lookTarget.z, 8.0f, dt);
    } else {
        // cockpit / hood: rigid attach to the car
        if (rig.mode == CamMode::Cockpit) {
            rig.pos = { carPos.x + fwd.x * 0.2f, carPos.y + 1.18f, carPos.z + fwd.z * 0.2f };
            rig.look = { rig.pos.x + fwd.x * 10.0f, rig.pos.y + 0.25f, rig.pos.z + fwd.z * 10.0f };
        } else { // Hood
            rig.pos = { carPos.x + fwd.x * 1.6f, carPos.y + 0.85f, carPos.z + fwd.z * 1.6f };
            rig.look = { rig.pos.x + fwd.x * 10.0f, rig.pos.y + 0.2f, rig.pos.z + fwd.z * 10.0f };
        }
    }

    rig.shake = fmaxf(0.0f, rig.shake - dt * 3.0f);
}

Camera3D GetCamera(const CameraRig& rig)
{
    Camera3D cam = rig.cam;
    cam.position = rig.pos;
    cam.target = rig.look;
    cam.up = (Vector3){ 0, 1, 0 };
    cam.fovy = 62.0f;
    cam.projection = CAMERA_PERSPECTIVE;
    return cam;
}

const char* CamModeName(CamMode m)
{
    switch (m) {
        case CamMode::Chase: return "CHASE";
        case CamMode::Cockpit: return "COCKPIT";
        case CamMode::Hood: return "HOOD";
        default: return "?";
    }
}