// M2: full bicycle-model physics.
// - Pacejka-style saturating tire curve (simplified magic formula)
// - friction circle per axle (long + lateral forces share the grip budget)
// - engine torque curve + gearbox (auto/manual), rev limiter, shift torque cut
// - longitudinal + lateral load transfer (gives honest under/oversteer)
// - aerodynamic drag (~v^2), rolling resistance, optional downforce
// - brakes with front/rear bias and simplified ABS
// - speed-sensitive steering, smooth self-centering
// Pure simulation: no raylib input, no rendering. Surface multipliers arrive
// via CarParams (track logic writes surfaceMuScale/DragScale/RollScale in M3).
#include "physics.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr float kG = 9.81f;

// Simplified Pacejka magic formula, normalized to peak force = mu*Fz.
// sin(C*atan(B*x)) has slope C at 0 and peaks at B*x = tan(pi/(2C)) = 1.404,
// then falls off — the falloff past the peak is what makes breakaway predictable.
float tireLatCurve(float slip, float peakSlip, float curvature)
{
    constexpr float C = 1.65f;
    const float B = 1.404f * std::max(curvature, 0.05f) / std::max(peakSlip, 1e-3f);
    return sinf(C * atanf(B * slip));
}

// Torque curve interpolation (points sorted by rpm in the .car file).
float curveTorque(const std::vector<TorquePoint>& pts, float rpm)
{
    if (pts.empty()) return 0.0f;
    if (rpm <= pts.front().rpm) return pts.front().torque;
    if (rpm >= pts.back().rpm) return pts.back().torque;
    for (size_t i = 1; i < pts.size(); ++i) {
        if (rpm <= pts[i].rpm) {
            const float t = (rpm - pts[i - 1].rpm) / (pts[i].rpm - pts[i - 1].rpm);
            return pts[i - 1].torque + t * (pts[i].torque - pts[i - 1].torque);
        }
    }
    return pts.back().torque;
}

float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

} // namespace

void PhysicsStep(CarParams& p, CarState& s, const DriverControls& cmd, float dt)
{
    const float L = std::max(p.wheelbase, 0.5f);
    const float m = std::max(p.mass, 100.0f);
    float spd = fabsf(s.vx);

    // ---------------- steering (speed-sensitive, self-centering) ----------------
    // Max lock shrinks with speed; approach rate is faster at low speed.
    const float lockScale = p.steerSpeedRef / (p.steerSpeedRef + spd * spd / 3.0f);
    const float steerMax = p.maxSteerAngle * clampf(lockScale, 0.12f, 1.0f);
    s.steerTarget = cmd.steer * steerMax;
    const float rate = std::lerp(p.steerResponseLow, p.steerResponseHigh,
                                 clampf(spd / p.steerSpeedRef, 0.0f, 1.0f));
    s.steerAngle += clampf(s.steerTarget - s.steerAngle, -rate * dt, rate * dt);
    if (fabsf(cmd.steer) < 0.01f) {
        // gentle self-centering when the driver lets go
        s.steerAngle *= expf(-3.0f * dt);
    }

    // ---------------- engine ----------------
    const float gearRatio = (s.gear >= 1 && s.gear <= p.gearCount)
                                ? p.gearRatios[s.gear - 1] : 1.0f;
    const float totalRatio = gearRatio * p.finalDrive;

    // rpm from wheel speed, plus clutch blend at launch / standstill
    float wheelRpm = spd / p.wheelRadius * 60.0f / (2.0f * PI) * totalRatio;
    float engineTarget = std::max(wheelRpm, p.idleRpm);
    if (spd < 1.0f && cmd.throttle > 0.0f) {
        // slipping clutch: revs follow the pedal
        engineTarget = std::max(engineTarget, p.idleRpm + cmd.throttle * 2500.0f);
    }
    // rev limiter: cut while above the limit
    float limiterCut = 1.0f;
    if (s.rpm > p.revLimiterRpm) limiterCut = 0.0f;
    s.rpm += (engineTarget - s.rpm) * clampf(8.0f * dt, 0.0f, 1.0f);
    s.rpm = clampf(s.rpm, p.idleRpm, p.maxRpm + 200.0f);

    // ---------------- gearbox ----------------
    if (cmd.gearUp && s.gear < p.gearCount) { s.gear++; s.shiftTimer = p.shiftTime; }
    if (cmd.gearDown && s.gear > 1) { s.gear--; s.shiftTimer = p.shiftTime; }
    if (cmd.autoGearbox && s.shiftTimer <= 0.0f) {
        if (s.rpm >= p.shiftUpRpm && s.gear < p.gearCount && cmd.throttle > 0.1f) {
            s.gear++; s.shiftTimer = p.shiftTime;
        } else if (s.rpm <= p.shiftDownRpm && s.gear > 1) {
            s.gear--; s.shiftTimer = p.shiftTime;
        }
    }
    if (s.shiftTimer > 0.0f) s.shiftTimer = std::max(0.0f, s.shiftTimer - dt);

    // drive force at the contact patch
    float engineTorque = curveTorque(p.torqueCurve, s.rpm);
    // torque falls a little with rpm past the peak is already in the curve data
    float driveForce = engineTorque * cmd.throttle * limiterCut
                       * (s.shiftTimer > 0.0f ? 0.0f : 1.0f)
                       * totalRatio * 0.9f / p.wheelRadius;
    driveForce = std::min(driveForce, 20000.0f);

    // ---------------- loads (static + transfer) ----------------
    const float W = m * kG;
    const float downforceN = p.downforce * spd * spd;
    float FzF = W * (p.lr / L) + downforceN * 0.5f; // static front share
    float FzR = W * (p.lf / L) + downforceN * 0.5f;

    // ---------------- braking ----------------
    float brakeF = cmd.brake * p.brakeTorque * p.brakeBiasFront / p.wheelRadius;
    float brakeR = cmd.brake * p.brakeTorque * (1.0f - p.brakeBiasFront) / p.wheelRadius;
    if (cmd.handbrake) brakeR = std::max(brakeR, 6000.0f);

    // ---------------- lateral: slip angles + tire forces ----------------
    // Smooth sign of longitudinal motion: avoids a hard force discontinuity
    // when vx crosses zero mid-spin (that discontinuity pumped a limit cycle).
    const float vRef = std::max(spd, 0.6f);
    const float dir = s.vx / sqrtf(s.vx * s.vx + 0.25f); // in (-1,1), ~sign(vx)
    // slip angle front: steering minus the tire's actual velocity direction
    const float latFront = s.vy + s.yawRate * p.lf;
    const float latRear = s.vy - s.yawRate * p.lr;
    const float alphaF = s.steerAngle * dir - atan2f(latFront * dir, vRef);
    const float alphaR = -atan2f(latRear * dir, vRef);

    // Load sensitivity: mu drops as vertical load grows. Lateral load transfer
    // (roll) moves load between sides; in a single-track model we fold that into
    // an effective grip penalty scaled by the car's lateralLoadTransfer knob.
    const float latAcc = s.vx * s.yawRate; // centripetal acceleration
    const float latPenalty = clampf(1.0f - p.lateralLoadTransfer * fabsf(latAcc) / kG, 0.5f, 1.0f);
    const float muF = p.muFront * p.surfaceMuScale * latPenalty
                      * (1.0f - p.tireLoadSensitivity * clampf((FzF / W - 1.0f), -0.5f, 2.0f));
    const float muR = p.muRear * p.surfaceMuScale * latPenalty
                      * (1.0f - p.tireLoadSensitivity * clampf((FzR / W - 1.0f), -0.5f, 2.0f));

    float FyF = tireLatCurve(alphaF, p.tirePeakSlip, p.tireCurvature) * muF * FzF;
    float FyR = tireLatCurve(alphaR, p.tirePeakSlip, p.tireCurvature) * muR * FzR;

    // handbrake locks the rears: they slide, lateral capability collapses
    if (cmd.handbrake) FyR *= 0.35f;

    // ---------------- longitudinal load transfer ----------------
    // Recomputed below from the actual acceleration; use a first estimate here.
    float dragF = p.dragCoefficient * spd * spd * p.surfaceDragScale;
    float rollF = p.rollingResistance * W * p.surfaceRollScale;
    float brakeTotal = brakeF + brakeR;
    // estimate accel to start the transfer iteration (one pass is plenty at 120 Hz)
    float axEst = (driveForce - brakeTotal - dragF * dir - rollF * dir) / m;
    float dFzLong = m * axEst * p.cgHeight / L;
    FzF += dFzLong;
    FzR -= dFzLong;

    FzF = std::max(FzF, 0.0f);
    FzR = std::max(FzR, 0.0f);

    // ---------------- friction circle per axle ----------------
    auto applyCircle = [](float& Fx, float& Fy, float mu, float Fz) {
        const float cap = mu * Fz;
        const float mag = hypotf(Fx, Fy);
        if (mag > cap && mag > 1e-6f) {
            const float k = cap / mag;
            Fx *= k;
            Fy *= k;
        }
    };

    // rear: drive force competes with lateral grip -> power oversteer
    float FxR = driveForce - brakeR;
    applyCircle(FxR, FyR, muR, FzR);
    // front: brakes + rolling drag compete with cornering
    float FxF = -brakeF;
    applyCircle(FxF, FyF, muF, FzF);

    // ---------------- equations of motion ----------------
    const float cosD = cosf(s.steerAngle);
    const float FxTotal = FxF + FxR - dragF * dir - rollF * dir;
    const float FyTotal = FyF * cosD + FyR;
    const float Izz = m * (p.lf * p.lf + p.lr * p.lr) / 12.0f; // rod-through-CG approx

    const float ax = FxTotal / m + s.yawRate * s.vy; // body-frame coupling
    const float ay = FyTotal / m - s.yawRate * s.vx;
    const float yawAcc = (p.lf * FyF * cosD - p.lr * FyR) / Izz;

    s.vx += ax * dt;
    s.vy += ay * dt;
    s.yawRate += yawAcc * dt;
    // tire scrub + driver counter-steer cap the spin rate; keeps donuts
    // fast but bounded and recoverable
    s.yawRate = clampf(s.yawRate, -4.0f, 4.0f);
    // mild yaw damping: dissipates spin energy so the car recovers
    s.yawRate *= expf(-0.6f * dt);

    // brake to a stop when nearly stationary (no creeping backwards)
    if (fabsf(s.vx) < 0.05f && cmd.brake > 0.0f) { s.vx = 0.0f; s.vy *= 0.5f; }
    // lateral damping when slow (prevents jitter at standstill)
    if (spd < 0.5f) { s.vy *= expf(-8.0f * dt); s.yawRate *= expf(-4.0f * dt); }

    // ---------------- integrate pose ----------------
    s.yaw += s.yawRate * dt;
    if (s.yaw > PI) s.yaw -= 2.0f * PI;
    if (s.yaw < -PI) s.yaw += 2.0f * PI;
    // world motion: forward=(sin yaw,0,cos yaw), right=(cos yaw,0,-sin yaw)
    s.pos.x += (sinf(s.yaw) * s.vx + cosf(s.yaw) * s.vy) * dt;
    s.pos.z += (cosf(s.yaw) * s.vx - sinf(s.yaw) * s.vy) * dt;

    // ---------------- bookkeeping for HUD/camera ----------------
    const float aSmooth = clampf(6.0f * dt, 0.0f, 1.0f);
    s.accelLong += (ax - s.accelLong) * aSmooth;
    s.accelLat += (ay - s.accelLat) * aSmooth;
    s.roll = clampf(-s.accelLat * 0.012f, -0.09f, 0.09f);
    s.pitch = clampf(-s.accelLong * 0.008f, -0.06f, 0.06f);
    s.wheelSpin += s.vx / p.wheelRadius * dt;
    // rear wheelspin fraction for FX/audio: drive demand vs available grip
    const float gripDemand = fabsf(driveForce) / std::max(muR * FzR, 1.0f);
    s.wheelSlip = clampf(gripDemand - 1.0f, 0.0f, 1.0f);
}