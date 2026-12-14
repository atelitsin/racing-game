#pragma once
// Camera rig: chase / cockpit / hood. Physics-agnostic.
#include "raylib.h"

enum class CamMode { Chase, Cockpit, Hood, Count };

struct CameraRig {
    CamMode mode = CamMode::Chase;
    Vector3 pos = { 0, 3, -8 };
    Vector3 look = { 0, 0, 0 };
    float shake = 0.0f; // accumulated impact shake (0..1)
    Camera3D cam = {};
};

void CameraInit(CameraRig& rig, Vector3 startPos);
void CameraUpdate(CameraRig& rig, Vector3 carPos, float carYaw, float speed,
                  float longAccel, float dt);
Camera3D GetCamera(const CameraRig& rig);
const char* CamModeName(CamMode m);