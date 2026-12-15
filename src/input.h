#pragma once
// Input: keyboard + gamepad (raylib). Physics-agnostic: produces analog values.
struct InputState {
    float throttle = 0.0f;  // 0..1
    float brake = 0.0f;     // 0..1
    float steer = 0.0f;     // -1 (left) .. +1 (right)
    bool handbrake = false;

    // edge events (true only on the frame they occur)
    bool gearUp = false;
    bool gearDown = false;
    bool cameraToggle = false;
    bool confirm = false;    // Enter / Space / gamepad A
    bool back = false;       // Esc / gamepad Start
    bool reset = false;      // R key / gamepad Y
    bool navUp = false;      // W/Up key, gamepad D-pad up (menu navigation)
    bool navDown = false;    // S/Down key, gamepad D-pad down (menu navigation)
    bool cycleTrack = false; // T key / gamepad D-pad right (menu: next track)
    bool gamepad = false;    // analog input seen this frame
};

// Poll keyboard + first available gamepad, fill `in`.
void UpdateInput(InputState& in);