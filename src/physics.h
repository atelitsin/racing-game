#pragma once
// Car physics. Pure simulation core: no raylib input, no rendering.
#include "car.h"

// Analog driver commands, backend-agnostic (keyboard/gamepad both feed this).
struct DriverControls {
    float throttle = 0.0f;  // 0..1
    float brake = 0.0f;     // 0..1
    float steer = 0.0f;     // -1 (left) .. +1 (right)
    bool handbrake = false;
    bool gearUp = false;     // edge, consumed by physics
    bool gearDown = false;   // edge
    bool autoGearbox = true;
};

// One fixed-timestep integration step of the car.
// params may be mutated: surface grip multipliers are written by track queries.
void PhysicsStep(CarParams& params, CarState& state, const DriverControls& cmd, float dt);