#include "car.h"

// raymath.h itself triggers -Wmissing-field-initializers; not our code, silence around the include.
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#include "raymath.h"
#pragma GCC diagnostic pop
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>

static std::string Trim(const std::string& s)
{
    size_t b = s.find_first_not_of(" \t\r\n");
    if (b == std::string::npos) return "";
    size_t e = s.find_last_not_of(" \t\r\n");
    return s.substr(b, e - b + 1);
}

static bool ParseColor(const std::string& v, Color& c)
{
    int r, g, bl, a = 255;
    if (sscanf(v.c_str(), "%d %d %d %d", &r, &g, &bl, &a) >= 3) {
        c = (Color){ (unsigned char)r, (unsigned char)g, (unsigned char)bl, (unsigned char)a };
        return true;
    }
    return false;
}

bool LoadCarParams(const std::string& path, CarParams& out, std::string& err)
{
    std::ifstream f(path);
    if (!f) { err = "cannot open car file: " + path; return false; }

    std::string line;
    while (std::getline(f, line)) {
        size_t hash = line.find('#');
        if (hash != std::string::npos) line = line.substr(0, hash);
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = Trim(line.substr(0, eq));
        std::string val = Trim(line.substr(eq + 1));
        if (key.empty()) continue;

        auto num = [&](const char* k) -> float {
            if (key == k) return strtof(val.c_str(), nullptr);
            return 0.0f;
        };
        (void)num;

        if (key == "mass") out.mass = strtof(val.c_str(), nullptr);
        else if (key == "wheelbase") out.wheelbase = strtof(val.c_str(), nullptr);
        else if (key == "lf") out.lf = strtof(val.c_str(), nullptr);
        else if (key == "lr") out.lr = strtof(val.c_str(), nullptr);
        else if (key == "cgHeight") out.cgHeight = strtof(val.c_str(), nullptr);
        else if (key == "wheelRadius") out.wheelRadius = strtof(val.c_str(), nullptr);
        else if (key == "frontTrack") out.frontTrack = strtof(val.c_str(), nullptr);
        else if (key == "rearTrack") out.rearTrack = strtof(val.c_str(), nullptr);
        else if (key == "bodyWidth") out.bodyWidth = strtof(val.c_str(), nullptr);
        else if (key == "bodyLength") out.bodyLength = strtof(val.c_str(), nullptr);
        else if (key == "bodyHeight") out.bodyHeight = strtof(val.c_str(), nullptr);
        else if (key == "bodyColor") ParseColor(val, out.bodyColor);
        else if (key == "cabinColor") ParseColor(val, out.cabinColor);
        else if (key == "wheelColor") ParseColor(val, out.wheelColor);
        else if (key == "idleRpm") out.idleRpm = strtof(val.c_str(), nullptr);
        else if (key == "maxRpm") out.maxRpm = strtof(val.c_str(), nullptr);
        else if (key == "revLimiterRpm") out.revLimiterRpm = strtof(val.c_str(), nullptr);
        else if (key == "torque") {
            TorquePoint p{};
            if (sscanf(val.c_str(), "%f %f", &p.rpm, &p.torque) == 2) out.torqueCurve.push_back(p);
        }
        else if (key == "gear") out.gearRatios.push_back(strtof(val.c_str(), nullptr));
        else if (key == "finalDrive") out.finalDrive = strtof(val.c_str(), nullptr);
        else if (key == "shiftUpRpm") out.shiftUpRpm = strtof(val.c_str(), nullptr);
        else if (key == "shiftDownRpm") out.shiftDownRpm = strtof(val.c_str(), nullptr);
        else if (key == "shiftTime") out.shiftTime = strtof(val.c_str(), nullptr);
        else if (key == "autoGearbox") out.autoGearbox = (val == "1" || val == "true");
        else if (key == "muFront") out.muFront = strtof(val.c_str(), nullptr);
        else if (key == "muRear") out.muRear = strtof(val.c_str(), nullptr);
        else if (key == "tirePeakSlip") out.tirePeakSlip = strtof(val.c_str(), nullptr);
        else if (key == "tireCurvature") out.tireCurvature = strtof(val.c_str(), nullptr);
        else if (key == "tireLoadSensitivity") out.tireLoadSensitivity = strtof(val.c_str(), nullptr);
        else if (key == "brakeTorque") out.brakeTorque = strtof(val.c_str(), nullptr);
        else if (key == "brakeBiasFront") out.brakeBiasFront = strtof(val.c_str(), nullptr);
        else if (key == "abs") out.absEnabled = strtof(val.c_str(), nullptr);
        else if (key == "drag") out.dragCoefficient = strtof(val.c_str(), nullptr);
        else if (key == "rollingResistance") out.rollingResistance = strtof(val.c_str(), nullptr);
        else if (key == "downforce") out.downforce = strtof(val.c_str(), nullptr);
        else if (key == "maxSteerAngle") out.maxSteerAngle = strtof(val.c_str(), nullptr);
        else if (key == "steerSpeedRef") out.steerSpeedRef = strtof(val.c_str(), nullptr);
        else if (key == "lateralLoadTransfer") out.lateralLoadTransfer = strtof(val.c_str(), nullptr);
        // unknown keys are ignored on purpose (forward compatibility)
    }

    if (out.torqueCurve.empty()) { err = "car file has no torque curve points"; return false; }
    if (out.gearRatios.empty()) { err = "car file has no gear ratios"; return false; }
    out.gearCount = (int)out.gearRatios.size();
    // sort torque curve by rpm
    std::sort(out.torqueCurve.begin(), out.torqueCurve.end(),
              [](const TorquePoint& a, const TorquePoint& b){ return a.rpm < b.rpm; });
    // sanity: lf + lr should equal wheelbase
    if (fabsf((out.lf + out.lr) - out.wheelbase) > 0.01f) {
        out.wheelbase = out.lf + out.lr;
    }
    err.clear();
    return true;
}

// ---------------------------------------------------------------------------
// Procedural low-poly car meshes (late-90s box aesthetic)
// ---------------------------------------------------------------------------

static void TranslateMesh(Mesh& m, float x, float y, float z)
{
    float* v = m.vertices; // flat XYZ per vertex
    for (int i = 0; i < m.vertexCount * 3; i += 3) {
        v[i] += x;
        v[i + 1] += y;
        v[i + 2] += z;
    }
    UpdateMeshBuffer(m, 0, v, sizeof(float) * 3 * m.vertexCount, 0);
}

static void RotateMeshX(Mesh& m, float angle)
{
    Matrix rot = MatrixRotateX(angle);
    float* v = m.vertices;
    for (int i = 0; i < m.vertexCount * 3; i += 3) {
        float x = v[i], y = v[i + 1], z = v[i + 2];
        v[i] = rot.m0 * x + rot.m4 * y + rot.m8 * z;
        v[i + 1] = rot.m1 * x + rot.m5 * y + rot.m9 * z;
        v[i + 2] = rot.m2 * x + rot.m6 * y + rot.m10 * z;
    }
    UpdateMeshBuffer(m, 0, v, sizeof(float) * 3 * m.vertexCount, 0);
}

static void TintMesh(Mesh& m, Color c)
{
    if (m.vertexCount == 0) return;
    Color* cols = (Color*)MemAlloc(sizeof(Color) * m.vertexCount);
    for (int i = 0; i < m.vertexCount; ++i) cols[i] = c;
    UpdateMeshBuffer(m, 1, cols, sizeof(Color) * m.vertexCount, 0);
    MemFree(cols);
}

CarMeshes BuildCarMeshes(const CarParams& p)
{
    CarMeshes m;
    // chassis: a box sitting on the wheels
    Mesh bodyMesh = GenMeshCube(p.bodyWidth, p.bodyHeight, p.bodyLength);
    TranslateMesh(bodyMesh, 0, p.wheelRadius + p.bodyHeight * 0.5f, 0);
    TintMesh(bodyMesh, p.bodyColor);

    // cabin: smaller box toward the rear
    float cabinH = p.bodyHeight * 0.85f;
    Mesh cabinMesh = GenMeshCube(p.bodyWidth * 0.82f, cabinH, p.bodyLength * 0.42f);
    TranslateMesh(cabinMesh, 0, p.wheelRadius + p.bodyHeight + cabinH * 0.5f - 0.05f,
                  p.bodyLength * 0.08f);
    TintMesh(cabinMesh, p.cabinColor);

    m.body = LoadModelFromMesh(bodyMesh);
    UnloadMesh(bodyMesh);
    m.cabin = LoadModelFromMesh(cabinMesh);
    UnloadMesh(cabinMesh);

    // wheel: cylinder along X (axle direction)
    Mesh wheelMesh = GenMeshCylinder(p.wheelRadius, 0.22f, 12);
    RotateMeshX(wheelMesh, PI / 2.0f);
    TintMesh(wheelMesh, p.wheelColor);
    m.wheel = LoadModelFromMesh(wheelMesh);
    UnloadMesh(wheelMesh);

    m.valid = true;
    return m;
}

void DrawCar(const CarMeshes& meshes, const CarState& s, const CarParams& p)
{
    if (!meshes.valid) return;

    // raylib 5.5: DrawModel takes only position/scale; DrawModelEx adds a single-axis
    // rotation. We use the Y axis for yaw. Visual roll/pitch stay physics-side only
    // (see DECISIONS.md).
    const Vector3 up = { 0.0f, 1.0f, 0.0f };
    const Vector3 scale = { 1.0f, 1.0f, 1.0f };
    DrawModelEx(meshes.body, s.pos, up, s.yaw, scale, WHITE);
    DrawModelEx(meshes.cabin, s.pos, up, s.yaw, scale, WHITE);

    // wheels: front pair steers
    const float hw = p.frontTrack * 0.5f;
    const float hr = p.rearTrack * 0.5f;
    const float fx = p.wheelbase - p.lr; // front axle z in local space (CG at origin)
    const float rx = -p.lr;
    const float wy = p.wheelRadius;

    struct WP { float x, z; bool front; };
    const WP wheels[4] = {
        { -hw, fx, true }, { hw, fx, true },
        { -hr, rx, false }, { hr, rx, false },
    };
    for (const auto& w : wheels) {
        // rotate the local wheel offset by yaw on the ground plane
        float lx = w.x, lz = w.z;
        float wx = s.pos.x + lx * cosf(s.yaw) + lz * sinf(s.yaw);
        float wz = s.pos.z - lx * sinf(s.yaw) + lz * cosf(s.yaw);
        Vector3 wpos = { wx, s.pos.y + wy, wz };
        float angle = w.front ? (s.yaw - s.steerAngle) : s.yaw;
        DrawModelEx(meshes.wheel, wpos, up, angle, scale, WHITE);
    }
}

void UnloadCarMeshes(CarMeshes& meshes)
{
    if (meshes.valid) {
        UnloadModel(meshes.body);
        UnloadModel(meshes.cabin);
        UnloadModel(meshes.wheel);
        meshes = {};
    }
}