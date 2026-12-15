#pragma once
// Game states: Menu -> Countdown -> Racing -> Finished -> Menu.
// Owns phase timing, lap timing and the anti-cheat lap progress counter.
// Knows nothing about rendering or raylib input devices beyond InputState.
#include "input.h"
#include "track.h"

enum class Phase { Menu, Countdown, Racing, Finished };

struct GameSession {
    Phase phase = Phase::Menu;
    float phaseTime = 0.0f;   // seconds spent in current phase
    float lapTime = 0.0f;     // current lap timer (Racing only)
    float lastLap = 0.0f;     // lap just completed (0 = none yet)
    float bestLap = 0.0f;     // session best lap (0 = none)
    float record = 0.0f;      // persistent best lap for this track (0 = none)
    bool newRecord = false;   // set on the finish screen when record improved

    int menuSelection = 0;    // 0: Start race, 1: Quit
    bool quitRequested = false;

    // anti-cheat lap progress: accumulated signed count of track samples
    // traversed; a lap completes when it reaches totalSamples.
    int lastSample = -1;
    int progress = 0;
    int totalSamples = 0;

    // events raised by the last SessionTick (consumed by main)
    bool lapJustCompleted = false;
    bool enterRaceRequested = false;
};

// Advance the state machine by `dt` seconds. `sampleIndex` is the car's
// current nearest track sample (-1 if unknown); only used during Racing.
void SessionTick(GameSession& s, const InputState& in, int sampleIndex, float dt);

// Reset per-race state when entering Countdown (called by main).
void SessionStartRace(GameSession& s);