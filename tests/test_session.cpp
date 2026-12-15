// Headless test of game state machine + storage roundtrip.
#include "gamestate.h"
#include "storage.h"
#include "track.h"
#include <cassert>
#include <cstdio>
#include <cmath>

int main()
{
    setvbuf(stdout, 0, _IONBF, 0);
    SetConfigFlags(FLAG_WINDOW_HIDDEN);
    InitWindow(1, 1, "headless-test");
    SaveBestLap("test_track", 42.5f);
    float rec = 0.0f;
    LoadBestLap("test_track", rec);
    assert(std::fabs(rec - 42.5f) < 1e-3f);
    printf("OK: storage roundtrip 42.5\n");

    Track track{};
    std::string err;
    assert(LoadTrack("assets/tracks/gp_ring.track", track, err));
    int N = (int)track.samples.size();
    assert(N > 100);
    printf("OK: track loaded, %d samples, %.0f m\n", N, track.length);

    Track oval{};
    assert(LoadTrack("assets/tracks/oval.track", oval, err));
    assert((int)oval.samples.size() > 100);
    printf("OK: second track loads by file drop only, %.0f m\n", oval.length);
    UnloadTrack(oval);

    GameSession s{};
    s.totalSamples = N;
    LoadBestLap(track.name, s.record);
    InputState in{};
    float dt = 1.0f / 60.0f;
    int sampleIdx = track.startSample;

    assert(s.phase == Phase::Menu);
    in.confirm = true;
    SessionTick(s, in, sampleIdx, dt);
    in.confirm = false;
    assert(s.phase == Phase::Countdown);
    printf("OK: menu -> enterRaceRequested\n");

    if (s.phase == Phase::Countdown) {
        for (int i = 0; i < 300 && s.phase != Phase::Racing; ++i)
            SessionTick(s, in, sampleIdx, dt);
    }
    assert(s.phase == Phase::Racing);
    printf("OK: racing reached\n");

    double lapClock = 0.0;
    while (s.phase == Phase::Racing && lapClock < 600.0) {
        sampleIdx = (sampleIdx + 1) % N;
        SessionTick(s, in, sampleIdx, dt);
        lapClock += dt;
    }
    assert(s.phase == Phase::Finished);
    assert(s.lastLap > 0.0f);
    assert(s.bestLap > 0.0f);
    printf("OK: lap completed, lastLap=%.2fs record=%.2fs\n", s.lastLap, s.record);

    in.back = true;
    SessionTick(s, in, sampleIdx, dt);
    in.back = false;
    assert(s.phase == Phase::Menu);
    printf("OK: finished -> menu\n");

    in.back = true;
    SessionTick(s, in, sampleIdx, dt);
    assert(s.quitRequested);
    printf("OK: quit from menu\n");
    return 0;
}
