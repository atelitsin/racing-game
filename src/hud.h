#pragma once
// All 2D screen-space drawing: race HUD, menu, countdown, finish screen,
// mini-map. Pure display functions over raylib — no game logic here.
#include "raylib.h"
#include "track.h"
#include <string>

// "0:00.000" for seconds > 0, "--:--.---" otherwise.
std::string FormatLapTime(float seconds);

struct HudRaceInfo {
    float speedKmh = 0.0f;
    float rpm = 0.0f;
    float rpmMax = 7000.0f;
    int gear = 1;
    float lapTime = 0.0f;
    float bestLap = 0.0f;   // session best (0 = none)
    float record = 0.0f;    // persistent record (0 = none)
    bool offTrack = false;
    std::string trackName;
    std::string camName;
    bool gamepad = false;
};

void DrawRaceHUD(const HudRaceInfo& info, const Track& track, Vector2 carXZ);
void DrawMiniMap(const Track& track, Vector2 carXZ);
void DrawMenuScreen(int selection, const std::string& trackName, float record,
                    bool gamepad);
void DrawCountdownOverlay(float phaseTime);
void DrawFinishScreen(float lastLap, float bestLap, float record, bool newRecord);