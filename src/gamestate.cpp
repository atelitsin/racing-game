#include "gamestate.h"

namespace {

constexpr float kCountdownSeconds = 3.0f; // 3, 2, 1, then GO

void ResetLapTracking(GameSession& s)
{
    s.lapTime = 0.0f;
    s.lastLap = 0.0f;
    s.bestLap = 0.0f;
    s.newRecord = false;
    s.lastSample = -1;
    s.progress = 0;
}

} // namespace

void SessionStartRace(GameSession& s)
{
    s.phase = Phase::Countdown;
    s.phaseTime = 0.0f;
    s.menuSelection = 0;
    ResetLapTracking(s);
}

void SessionTick(GameSession& s, const InputState& in, int sampleIndex, float dt)
{
    s.lapJustCompleted = false;
    s.enterRaceRequested = false;
    s.phaseTime += dt;

    switch (s.phase) {
        case Phase::Menu:
            if (in.navUp || in.navDown) {
                s.menuSelection = (s.menuSelection + 1) % 2;
            }
            if (in.confirm) {
                if (s.menuSelection == 0) {
                    SessionStartRace(s);
                } else {
                    s.quitRequested = true;
                }
            } else if (in.back) {
                s.quitRequested = true;
            }
            break;

        case Phase::Countdown:
            // Esc during countdown returns to the menu
            if (in.back) {
                s.phase = Phase::Menu;
                s.phaseTime = 0.0f;
                ResetLapTracking(s);
            } else if (s.phaseTime >= kCountdownSeconds) {
                s.phase = Phase::Racing;
                s.phaseTime = 0.0f;
                s.lapTime = 0.0f;
                s.lastSample = -1;
                s.progress = 0;
                s.enterRaceRequested = true;
            }
            break;

        case Phase::Racing: {
            if (in.back) {
                s.phase = Phase::Menu;
                s.phaseTime = 0.0f;
                ResetLapTracking(s);
                break;
            }
            s.lapTime += dt;

            // anti-cheat: accumulate signed sample progress around the lap
            if (sampleIndex >= 0 && s.totalSamples > 0) {
                if (s.lastSample >= 0) {
                    s.progress += TrackProgressDelta(s.lastSample, sampleIndex,
                                                     s.totalSamples);
                }
                s.lastSample = sampleIndex;
                if (s.progress >= s.totalSamples) {
                    s.progress -= s.totalSamples;
                    s.lastLap = s.lapTime;
                    s.lapTime = 0.0f;
                    if (s.bestLap <= 0.0f || s.lastLap < s.bestLap)
                        s.bestLap = s.lastLap;
                    s.lapJustCompleted = true;
                    // One lap per race (per the spec): finish immediately.
                    s.phase = Phase::Finished;
                    s.phaseTime = 0.0f;
                }
            }
            break;
        }

        case Phase::Finished:
            if (in.confirm || in.back) {
                s.phase = Phase::Menu;
                s.phaseTime = 0.0f;
                s.menuSelection = 0;
            }
            break;
    }
}