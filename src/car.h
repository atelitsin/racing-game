#pragma once
// Car model: data-driven parameters (loaded from .car files) + runtime state
// + procedural low-poly meshes built from raylib primitives.
#include "raylib.h"
#include <string>
#include <vector>

// One point of the engine torque curve: (rpm, torque N*m)
struct TorquePoint {
    float rpm;
    float torque;
};

struct CarParams {
    // Mass [kg] and geometry [m]
    float mass = 1100.0f;
    float wheelbase = 2.5f;   // distance between axles
    float lf = 1.15f;         // CG -> front axle
    float lr = 1.35f;         // CG -> rear axle
    float cgHeight = 0.45f;   // CG height
    float wheelRadius = 0.32f;
    float frontTrack = 1.55f;
    float rearTrack = 1.55f;
    float bodyWidth = 1.75f;
    float bodyLength = 4.2f;
    float bodyHeight = 0.55f;
    Color bodyColor = { 190, 40, 40, 255 };
    Color cabinColor = { 50, 50, 60, 255 };
    Color wheelColor = { 25, 25, 25, 255 };

    // Engine
    float idleRpm = 850.0f;
    float maxRpm = 7200.0f;
    float revLimiterRpm = 7000.0f;
    std::vector<TorquePoint> torqueCurve; // rpm -> torque N*m

    // Gearbox
    int gearCount = 5;
    std::vector<float> gearRatios;    // per gear (1.0 = direct)
    float finalDrive = 3.6f;
    float shiftUpRpm = 6200.0f;
    float shiftDownRpm = 2500.0f;
    float shiftTime = 0.15f;           // s of torque cut during shift
    bool autoGearbox = true;

    // Tires (magic-formula style lateral force)
    float muFront = 1.0f;
    float muRear = 0.95f;
    float tirePeakSlip = 0.12f;         // rad, slip angle at peak force
    float tireCurvature = 1.25;          // shape factor
    float tireLoadSensitivity = 0.12f;  // mu drops with vertical load

    // Brakes
    float brakeTorque = 9000.0f;   // N*m per axle at full pedal
    float brakeBiasFront = 0.65f;  // fraction of braking on front axle
    float absEnabled = 1.0f;

    // Aerodynamics & resistance
    float dragCoefficient = 0.75f;   // 0.5*rho*Cd*A lumped [kg/m]
    float rollingResistance = 0.012f; // fraction of weight
    float downforce = 0.0f;            // N per (m/s)^2

    // Steering (keyboard/playability)
    float maxSteerAngle = 0.52f;      // rad at standstill
    float steerResponseLow = 8.0f;    // rad/s approach speed, low speed
    float steerResponseHigh = 2.5f;   // rad/s approach speed, top speed
    float steerSpeedRef = 60.0f;      // m/s where max steer is fully reduced

    // Handling balance knob: lateral load transfer effect on axle grip
    float lateralLoadTransfer = 0.10f;

    // Surface grip multipliers (set by track/physics when off-road)
    float surfaceMuScale = 1.0f;
    float surfaceDragScale = 1.0f;
    float surfaceRollScale = 1.0f;
};

// Runtime state of the car (world pose + dynamics).
struct CarState {
    Vector3 pos = { 0.0f, 0.0f, 0.0f }; // ground contact center
    float yaw = 0.0f;                     // heading, rad (0 = +Z)
    float roll = 0.0f;                     // visual body roll, rad
    float pitch = 0.0f;                     // visual body pitch, rad
    float steerAngle = 0.0f;                 // current road-wheel angle, rad
    float steerTarget = 0.0f;                // driver request, -1..1
    float vx = 0.0f;                         // longitudinal velocity (local, m/s)
    float vy = 0.0f;                         // lateral velocity (local, +right)
    float yawRate = 0.0f;                     // rad/s
    float rpm = 850.0f;
    int gear = 1;                             // 1..gearCount, 0 = N (unused)
    float wheelSpin = 0.0f;                     // wheel rotation angle, rad
    float wheelSlip = 0.0f;                     // 0..1 rear wheelspin (for FX/audio)
    float shiftTimer = 0.0f;                     // >0 while torque is cut
    float accelLong = 0.0f;                      // smoothed long accel m/s^2
    float accelLat = 0.0f;                        // smoothed lateral accel m/s^2
    float speed() const { return vx; }
    float speedKmh() const { return vx * 3.6f; }
    Vector3 forward() const { return { sinf(yaw), 0.0f, cosf(yaw) }; }
    Vector3 right() const { return { cosf(yaw), 0.0f, -sinf(yaw) }; }
};

// Load car parameters from a .car text file (key = value). Returns true on success.
bool LoadCarParams(const std::string& path, CarParams& out, std::string& err);

// Procedural low-poly car meshes built from raylib primitives.
struct CarMeshes {
    Model body = {};    // chassis box
    Model cabin = {};   // cabin box
    Model wheel = {};   // single wheel cylinder, instanced 4x
    bool valid = false;
};
CarMeshes BuildCarMeshes(const CarParams& params);
void DrawCar(const CarMeshes& meshes, const CarState& state, const CarParams& params);
void UnloadCarMeshes(CarMeshes& meshes);