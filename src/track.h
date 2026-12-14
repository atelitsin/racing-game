#pragma once
// Track system: data-driven closed circuits (.track text files).
// Knows nothing about the car or camera — pure geometry + queries.
#include "raylib.h"
#include <string>
#include <vector>

// One resampled point of the track centerline (uniform arc-length spacing).
struct TrackSample {
    Vector3 pos = {0, 0, 0};      // centerline position
    Vector3 tangent = {0, 0, 1};  // unit heading direction
    Vector3 right = {1, 0, 0};    // unit lateral direction (+ = right of travel)
    float width = 12.0f;           // road width here [m]
    float dist = 0.0f;             // cumulative arc length [m]
    float curvature = 0.0f;         // 1/m, absolute
};

struct Track {
    std::string name;
    std::vector<TrackSample> samples; // closed loop, ~2 m spacing
    float length = 0.0f;              // total lap length [m]
    int startSample = 0;              // sample index of the start/finish line
    Mesh roadMesh = {};               // road + curbs + start line, vertex colors
    bool valid = false;
    std::string error;
};

// Load and triangulate a .track file. On failure returns false and sets err.
bool LoadTrack(const std::string& path, Track& out, std::string& err);
void UnloadTrack(Track& track);

// Query result for a world position.
struct TrackQuery {
    bool valid = false;
    int sampleIndex = 0;      // nearest centerline sample
    float lateral = 0.0f;     // signed offset from centerline (+ = right)
    float halfWidth = 0.0f;   // half road width at sampleIndex
    bool offTrack = false;
    // Suggested surface multipliers to hand to the physics step.
    float muScale = 1.0f;
    float dragScale = 1.0f;
    float rollScale = 1.0f;
};

// Nearest-point query. hintIndex = last known sample (or -1 for full search).
TrackQuery QueryTrack(const Track& track, Vector3 pos, int hintIndex);

// Grid pose just behind the start line: position + heading yaw.
// Yaw convention matches CarState: forward = (sin yaw, 0, cos yaw).
Vector3 TrackStartPose(const Track& track, float& yaw);

// Signed number of samples advanced going from->to along the closed loop,
// result in (-count/2, +count/2]. Use to accumulate lap progress (anti-cheat).
int TrackProgressDelta(int from, int to, int count);