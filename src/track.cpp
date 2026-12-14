#include "track.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>

namespace {

std::string Trim(const std::string& s)
{
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

std::string ToLower(std::string s)
{
    for (auto& c : s) c = (char)tolower((unsigned char)c);
    return s;
}

struct ControlPoint {
    Vector3 pos = {0, 0, 0};
    float width = 0.0f; // <=0 -> use global width
};

// Closed Catmull-Rom evaluation, uniform (non-centripetal) parameterization.
Vector3 CatmullRom(const Vector3& p0, const Vector3& p1,
                   const Vector3& p2, const Vector3& p3, float t)
{
    float t2 = t * t, t3 = t2 * t;
    auto comp = [&](float a, float b, float c, float d) {
        return 0.5f * ((2.0f * b) + (-a + c) * t +
                       (2.0f * a - 5.0f * b + 4.0f * c - d) * t2 +
                       (-a + 3.0f * b - 3.0f * c + d) * t3);
    };
    return { comp(p0.x, p1.x, p2.x, p3.x),
             comp(p0.y, p1.y, p2.y, p3.y),
             comp(p0.z, p1.z, p2.z, p3.z) };
}

// Quad accumulator -> one vertex-colored mesh.
// Emits expanded (non-indexed) triangles with flat per-face normals.
struct QuadMesh {
    std::vector<float> verts;
    std::vector<float> colors;

    void Quad(Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color col)
    {
        const Vector3 pts[6] = { a, b, c, a, c, d };
        for (int i = 0; i < 6; ++i) {
            verts.push_back(pts[i].x);
            verts.push_back(pts[i].y);
            verts.push_back(pts[i].z);
            colors.push_back((float)col.r / 255.0f);
            colors.push_back((float)col.g / 255.0f);
            colors.push_back((float)col.b / 255.0f);
            colors.push_back((float)col.a / 255.0f);
        }
    }

    Mesh Build()
    {
        Mesh m = {};
        m.vertexCount = (int)(verts.size() / 3);
        m.triangleCount = (int)(verts.size() / 9);
        std::vector<unsigned char> cols(colors.size());
        for (size_t i = 0; i < colors.size(); ++i)
            cols[i] = (unsigned char)(colors[i] * 255.0f + 0.5f);
        m.vertices = (float*)malloc(verts.size() * sizeof(float));
        m.colors = (unsigned char*)malloc(cols.size());
        m.normals = (float*)malloc(verts.size() * sizeof(float));
        memcpy(m.vertices, verts.data(), verts.size() * sizeof(float));
        memcpy(m.colors, cols.data(), cols.size());
        // flat face normal per triangle (3 vertices share it)
        for (int t = 0; t < m.triangleCount; ++t) {
            const Vector3* v = (const Vector3*)m.vertices;
            Vector3 a = v[t * 3 + 0], b = v[t * 3 + 1], c = v[t * 3 + 2];
            Vector3 ab = { b.x - a.x, b.y - a.y, b.z - a.z };
            Vector3 ac = { c.x - a.x, c.y - a.y, c.z - a.z };
            Vector3 n = { ab.y * ac.z - ab.z * ac.y,
                          ab.z * ac.x - ab.x * ac.z,
                          ab.x * ac.y - ab.y * ac.x };
            float len = sqrtf(n.x * n.x + n.y * n.y + n.z * n.z);
            if (len > 0.0f) { n.x /= len; n.y /= len; n.z /= len; }
            for (int k = 0; k < 3; ++k) {
                m.normals[t * 9 + k * 3 + 0] = n.x;
                m.normals[t * 9 + k * 3 + 1] = n.y;
                m.normals[t * 9 + k * 3 + 2] = n.z;
            }
        }
        UploadMesh(&m, false);
        return m;
    }
};

constexpr float kSampleSpacing = 2.0f;   // target arc-length spacing [m]
constexpr float kRoadY = 0.02f;           // z-fighting offsets above grass
constexpr float kCurbY = 0.035f;
constexpr float kLineY = 0.05f;
constexpr float kCurbWidth = 1.0f;
constexpr float kCurbCurvature = 0.008f; // 1/m, ~R<125 m gets curbs

const Color kAsphaltDark = { 58, 58, 62, 255 };
const Color kAsphaltLight = { 64, 64, 68, 255 };
const Color kCurbRed = { 200, 40, 40, 255 };
const Color kCurbWhite = { 230, 230, 230, 255 };
const Color kCheckerBlack = { 20, 20, 20, 255 };
const Color kCheckerWhite = { 240, 240, 240, 255 };

} // namespace

bool LoadTrack(const std::string& path, Track& out, std::string& err)
{
    out = Track{};
    std::ifstream f(path);
    if (!f) { err = "cannot open track file: " + path; return false; }

    float globalWidth = 12.0f;
    std::vector<ControlPoint> cps;

    std::string line;
    while (std::getline(f, line)) {
        std::string s = Trim(line);
        if (s.empty() || s[0] == '#') continue;
        size_t eq = s.find('=');
        if (eq == std::string::npos) continue;
        std::string key = ToLower(Trim(s.substr(0, eq)));
        std::string val = Trim(s.substr(eq + 1));
        if (key == "name") {
            out.name = val;
        } else if (key == "width") {
            globalWidth = (float)atof(val.c_str());
        } else if (key == "start") {
            out.startSample = atoi(val.c_str());
        } else if (key == "point") {
            std::istringstream ss(val);
            float x = 0, z = 0, y = 0, w = 0;
            int n = 0;
            float vals[4];
            while (n < 4 && (ss >> vals[n])) ++n;
            if (n >= 2) {
                x = vals[0]; z = vals[1];
                if (n >= 3) y = vals[2];
                if (n >= 4) w = vals[3];
                cps.push_back({ { x, y, z }, w });
            }
        }
    }
    f.close();

    if (out.name.empty()) out.name = path;
    if (cps.size() < 4) { err = "track needs at least 4 points: " + path; return false; }
    if (globalWidth <= 0.0f) { err = "track width must be positive: " + path; return false; }
    int cpCount = (int)cps.size();
    out.startSample = ((out.startSample % cpCount) + cpCount) % cpCount;

    // ---- resample closed Catmull-Rom spline to uniform spacing ----
    auto& S = out.samples;
    std::vector<float> segStart(cpCount);
    float acc = 0.0f;

    // First pass: estimate each control segment length for step counts.
    for (int i = 0; i < cpCount; ++i) {
        const ControlPoint& p0 = cps[(i - 1 + cpCount) % cpCount];
        const ControlPoint& p1 = cps[i];
        const ControlPoint& p2 = cps[(i + 1) % cpCount];
        const ControlPoint& p3 = cps[(i + 2) % cpCount];
        float est = 0.0f;
        Vector3 prev = p1.pos;
        for (int k = 1; k <= 8; ++k) {
            Vector3 p = CatmullRom(p0.pos, p1.pos, p2.pos, p3.pos, (float)k / 8.0f);
            float dx = p.x - prev.x, dz = p.z - prev.z;
            est += sqrtf(dx * dx + dz * dz);
            prev = p;
        }
        int steps = std::max(2, (int)ceilf(est / kSampleSpacing));
        segStart[i] = acc;
        acc += est;
        float w0 = p1.width > 0.0f ? p1.width : globalWidth;
        float w1 = p2.width > 0.0f ? p2.width : globalWidth;
        for (int k = 0; k < steps; ++k) {
            float t = (float)k / (float)steps;
            Vector3 p = CatmullRom(p0.pos, p1.pos, p2.pos, p3.pos, t);
            TrackSample s;
            s.pos = p;
            s.width = w0 + (w1 - w0) * t;
            s.dist = segStart[i] + est * t;
            S.push_back(s);
        }
    }
    int n = (int)S.size();
    out.length = acc;

    // ---- tangents, right vectors, curvature ----
    for (int i = 0; i < n; ++i) {
        const Vector3& pPrev = S[(i - 1 + n) % n].pos;
        const Vector3& pNext = S[(i + 1) % n].pos;
        Vector3 t = { pNext.x - pPrev.x, 0.0f, pNext.z - pPrev.z };
        float len = sqrtf(t.x * t.x + t.z * t.z);
        if (len < 1e-6f) len = 1e-6f;
        t.x /= len; t.z /= len; t.y = 0.0f;
        S[i].tangent = t;
        S[i].right = { t.z, 0.0f, -t.x }; // car convention: right=(cos,0,-sin)
    }
    for (int i = 0; i < n; ++i) {
        const Vector3& a = S[i].tangent;
        const Vector3& b = S[(i + 1) % n].tangent;
        float cross = a.z * b.x - a.x * b.z; // y-axis signed angle
        float dot = a.x * b.x + a.z * b.z;
        float dTheta = atan2f(fabsf(cross), dot);
        float ds = (S[(i + 1) % n].dist - S[i].dist);
        if (ds < 1e-4f) ds = kSampleSpacing;
        S[i].curvature = dTheta / ds;
    }

    // ---- build road mesh ----
    QuadMesh qm;
    auto edgeL = [&](const TrackSample& s) {
        return Vector3{ s.pos.x + s.right.x * s.width * 0.5f, kRoadY,
                       s.pos.z + s.right.z * s.width * 0.5f };
    };
    auto edgeR = [&](const TrackSample& s) {
        return Vector3{ s.pos.x - s.right.x * s.width * 0.5f, kRoadY,
                       s.pos.z - s.right.z * s.width * 0.5f };
    };

    for (int i = 0; i < n; ++i) {
        const TrackSample& a = S[i];
        const TrackSample& b = S[(i + 1) % n];
        Color road = ((i / 8) % 2 == 0) ? kAsphaltDark : kAsphaltLight;
        qm.Quad(edgeL(a), edgeL(b), edgeR(b), edgeR(a), road);

        // Curbs on the outside of corners, alternating red/white.
        float kcurv = std::max(a.curvature, b.curvature);
        if (kcurv > kCurbCurvature) {
            Color curb = ((i / 2) % 2 == 0) ? kCurbRed : kCurbWhite;
            // sign of turn decides which edge is "outside"
            Vector3 ta = a.tangent, tb = b.tangent;
            float cross = ta.z * tb.x - ta.x * tb.z;
            Vector3 rA = cross >= 0.0f ? a.right : Vector3{ -a.right.x, 0, -a.right.z };
            Vector3 rB = cross >= 0.0f ? b.right : Vector3{ -b.right.x, 0, -b.right.z };
            auto outA = Vector3{ a.pos.x + rA.x * (a.width * 0.5f + kCurbWidth),
                                kCurbY, a.pos.z + rA.z * (a.width * 0.5f + kCurbWidth) };
            auto outB = Vector3{ b.pos.x + rB.x * (b.width * 0.5f + kCurbWidth),
                                kCurbY, b.pos.z + rB.z * (b.width * 0.5f + kCurbWidth) };
            qm.Quad(edgeL(a), edgeL(b), outB, outA, curb);
            qm.Quad(edgeR(a), edgeR(b), outB, outA, curb);
        }
    }

    // Start/finish line: checkered band across the road, 2 samples long.
    {
        int i0 = out.startSample;
        int i1 = (i0 + 1) % n;
        const TrackSample& a = S[i0];
        const TrackSample& b = S[i1];
        const int cells = 8;
        for (int c = 0; c < cells; ++c) {
            float t0 = (float)c / cells - 0.5f;
            float t1 = (float)(c + 1) / cells - 0.5f;
            auto p = [&](const TrackSample& s, float t) {
                return Vector3{ s.pos.x + s.right.x * s.width * t, kLineY,
                               s.pos.z + s.right.z * s.width * t };
            };
            Color col = ((c % 2) == 0) ? kCheckerWhite : kCheckerBlack;
            qm.Quad(p(a, t0), p(a, t1), p(b, t1), p(b, t0), col);
        }
    }

    out.roadMesh = qm.Build();
    out.valid = true;
    return true;
}

void UnloadTrack(Track& track)
{
    if (track.valid) UnloadMesh(track.roadMesh);
    track = Track{};
}

TrackQuery QueryTrack(const Track& track, Vector3 pos, int hintIndex)
{
    TrackQuery q;
    const auto& S = track.samples;
    int n = (int)S.size();
    if (n == 0) return q;

    auto dist2 = [&](int i) {
        float dx = pos.x - S[i].pos.x;
        float dz = pos.z - S[i].pos.z;
        return dx * dx + dz * dz;
    };

    int best = 0;
    if (hintIndex >= 0 && hintIndex < n) {
        best = hintIndex;
        float bestD = dist2(hintIndex);
        for (int k = 1; k <= 80; ++k) {
            int i = (hintIndex + k) % n;
            float d = dist2(i);
            if (d < bestD) { bestD = d; best = i; }
            i = (hintIndex - k + n) % n;
            d = dist2(i);
            if (d < bestD) { bestD = d; best = i; }
        }
        if (bestD > 100.0f * 100.0f) { // suspiciously far -> full search
            for (int i = 1; i < n; ++i)
                if (dist2(i) < bestD) { bestD = dist2(i); best = i; }
        }
    } else {
        float bestD = dist2(0);
        for (int i = 1; i < n; ++i) {
            float d = dist2(i);
            if (d < bestD) { bestD = d; best = i; }
        }
    }

    const TrackSample& s = S[best];
    float dx = pos.x - s.pos.x;
    float dz = pos.z - s.pos.z;
    q.valid = true;
    q.sampleIndex = best;
    q.lateral = dx * s.right.x + dz * s.right.z;
    q.halfWidth = s.width * 0.5f;
    q.offTrack = fabsf(q.lateral) > q.halfWidth;

    // Surface model: full grip on asphalt, penalized grass.
    if (q.offTrack) {
        q.muScale = 0.55f;
        q.dragScale = 3.0f;
        q.rollScale = 2.5f;
    }
    return q;
}

Vector3 TrackStartPose(const Track& track, float& yaw)
{
    const auto& S = track.samples;
    int n = (int)S.size();
    if (n == 0) { yaw = 0.0f; return { 0, 0, 0 }; }
    // ~10 m behind the start line
    int idx = ((track.startSample - 5) % n + n) % n;
    yaw = atan2f(S[idx].tangent.x, S[idx].tangent.z);
    Vector3 p = S[idx].pos;
    p.y = 0.0f;
    return p;
}

int TrackProgressDelta(int from, int to, int count)
{
    if (count <= 0) return 0;
    int d = ((to - from) % count + count) % count;
    if (d > count / 2) d -= count;
    return d;
}