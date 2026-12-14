#include "physics.h"

#include <algorithm>
#include <cmath>

// M1: simple arcade-bicycle kinematics. Replaced by full model in M2.
void PhysicsStep(CarParams& p, CarState& s, const DriverControls& cmd, float dt)
{
    (void)p.autoGearbox;
    const float g = 9.81f;
    float spd = fabsf(s.vx);

    // --- driver steering with speed sensitivity ---
    float steerFactor = p.steerSpeedRef / (p.steerSpeedRef + spd); // ->0 at speed
    s.steerTarget = cmd.steer * p.maxSteerAngle * steerFactor;
    float rate = std::lerp(p.steerResponseLow, p.steerResponseHigh,
                           std::min(spd / p.steerSpeedRef, 1.0f));
    s.steerAngle += std::clamp(s.steerTarget - s.steerAngle, -rate * dt, rate * dt);

    // --- longitudinal (simple) ---
    float vMax = 70.0f;
    float engineA = cmd.throttle * 7.0f * (1.0f - spd / vMax);
    float brakeA = cmd.brake * 9.0f;
    if (cmd.handbrake) brakeA = std::max(brakeA, 5.0f);
    float dragA = 0.0004f * spd * spd * (s.vx >= 0 ? 1 : -1);
    float rollA = p.rollingResistance * g * (s.vx >= 0 ? 1 : -1);

    float ax = engineA - brakeA - dragA - rollA;
    s.vx += ax * dt;
    if (s.vx < 0 && cmd.brake > 0.5f) s.vx = 0.0f; // no reverse in M1

    // --- yaw from bicycle geometry ---
    float L = p.wheelbase;
    s.yawRate = (fabsf(s.vx) > 0.1f) ? s.vx * tanf(s.steerAngle) / L : 0.0f;
    s.yaw += s.yawRate * dt;

    // --- integrate position ---
    s.pos.x += sinf(s.yaw) * s.vx * dt;
    s.pos.z += cosf(s.yaw) * s.vx * dt;

    // --- visuals: roll/pitch, wheel spin, rpm ---
    float latA = s.vx * s.yawRate;
    s.roll = 0.03f * latA;
    s.pitch = -0.02f * ax;
    s.accelLong = ax;
    s.accelLat = latA;
    s.wheelSpin += s.vx / p.wheelRadius * dt;

    // fake rpm for HUD/audio later
    float gearFrac = spd / vMax;
    s.rpm = p.idleRpm + gearFrac * (p.maxRpm - p.idleRpm);
    s.gear = std::clamp((int)(gearFrac * p.gearCount) + 1, 1, p.gearCount);
}