#include "hud.h"

#include "raylib.h"
#include <cmath>
#include <cstdio>
#include <string>

namespace {

const Color kPanelBg = { 10, 12, 16, 200 };
const Color kTextMain = { 235, 235, 235, 255 };
const Color kTextDim = { 150, 155, 160, 255 };
const Color kAccent = { 255, 200, 60, 255 };
const Color kGood = { 120, 230, 120, 255 };
const Color kBad = { 230, 90, 90, 255 };

Color TimeColor(float seconds)
{
    return seconds > 0.0f ? kTextMain : kTextDim;
}

void DrawPanel(int x, int y, int w, int h)
{
    DrawRectangle(x, y, w, h, kPanelBg);
}

} // namespace

std::string FormatLapTime(float seconds)
{
    if (seconds <= 0.0f) return "--:--.---";
    int totalMs = (int)(seconds * 1000.0f + 0.5f);
    int ms = totalMs % 1000;
    int totalSec = totalMs / 1000;
    int min = totalSec / 60;
    int sec = totalSec % 60;
    char buf[32];
    snprintf(buf, sizeof(buf), "%d:%02d.%03d", min, sec, ms);
    return buf;
}

void DrawRaceHUD(const HudRaceInfo& info, const Track& track, Vector2 carXZ)
{
    const int screenW = GetScreenWidth();
    const int screenH = GetScreenHeight();

    // ---- speed + gear (bottom left) ----
    DrawPanel(16, screenH - 116, 260, 100);
    DrawText(TextFormat("%.0f", info.speedKmh), 28, screenH - 108, 64, kTextMain);
    DrawText("km/h", 150, screenH - 62, 20, kTextDim);
    DrawText(info.offTrack ? "OFF TRACK" : TextFormat("gear %d", info.gear),
             28, screenH - 40, 20, info.offTrack ? kBad : kTextDim);

    // ---- rpm bar (above speed) ----
    float rpmFrac = info.rpmMax > 0.0f ? info.rpm / info.rpmMax : 0.0f;
    if (rpmFrac > 1.0f) rpmFrac = 1.0f;
    int barX = 16, barY = screenH - 132, barW = 260, barH = 10;
    DrawRectangle(barX, barY, barW, barH, { 30, 30, 34, 220 });
    Color rpmColor = rpmFrac > 0.92f ? kBad : (rpmFrac > 0.75f ? kAccent : kGood);
    DrawRectangle(barX, barY, (int)(barW * rpmFrac), barH, rpmColor);

    // ---- timers (top left) ----
    DrawPanel(16, 16, 320, 112);
    DrawText(TextFormat("LAP  %s", FormatLapTime(info.lapTime).c_str()),
             28, 26, 28, kTextMain);
    DrawText(TextFormat("BEST %s", FormatLapTime(info.bestLap).c_str()),
             28, 62, 22, kAccent);
    DrawText(TextFormat("RECORD %s", FormatLapTime(info.record).c_str()),
             28, 90, 22, TimeColor(info.record));

    // ---- track name / hints (top right) ----
    std::string nameLine = info.trackName;
    std::string camLine = TextFormat("cam: %s  [C] cam  [R] reset  [Esc] menu",
                                      info.camName.c_str());
    DrawText(nameLine.c_str(), screenW - 16 - TextLength(nameLine.c_str()) * 10,
             16, 20, kTextDim);
    DrawText(camLine.c_str(), screenW - 16 - TextLength(camLine.c_str()) * 8,
             42, 16, kTextDim);

    DrawMiniMap(track, carXZ);
}

void DrawMiniMap(const Track& track, Vector2 carXZ)
{
    const int screenW = GetScreenWidth();
    const int screenH = GetScreenHeight();
    const int boxSize = 170;
    const int margin = 16;
    int ox = screenW - boxSize - margin;
    int oy = screenH - boxSize - margin;

    DrawRectangle(ox, oy, boxSize, boxSize, { 10, 12, 16, 160 });
    if (track.samples.empty()) return;

    // world-space bounds of the track centre line
    float minX = track.samples[0].pos.x, maxX = minX;
    float minZ = track.samples[0].pos.z, maxZ = minZ;
    for (const auto& s : track.samples) {
        if (s.pos.x < minX) minX = s.pos.x;
        if (s.pos.x > maxX) maxX = s.pos.x;
        if (s.pos.z < minZ) minZ = s.pos.z;
        if (s.pos.z > maxZ) maxZ = s.pos.z;
    }
    float spanX = maxX - minX, spanZ = maxZ - minZ;
    float span = (spanX > spanZ ? spanX : spanZ);
    if (span <= 0.0f) span = 1.0f;
    const float pad = 14.0f;
    float scale = (boxSize - 2 * pad) / span;
    float cx = (minX + maxX) * 0.5f;
    float cz = (minZ + maxZ) * 0.5f;

    auto toScreen = [&](float wx, float wz) -> Vector2 {
        float sx = ox + boxSize * 0.5f + (wx - cx) * scale;
        float sy = oy + boxSize * 0.5f - (wz - cz) * scale;
        return { sx, sy };
    };

    // draw the centre line (decimated for very long tracks)
    int n = (int)track.samples.size();
    int step = (n > 400) ? (n / 400) : 1;
    for (int i = 0; i < n; i += step) {
        int j = i + step;
        if (j > n) j -= n;
        Vector2 a = toScreen(track.samples[i].pos.x, track.samples[i].pos.z);
        Vector2 b = toScreen(track.samples[j].pos.x, track.samples[j].pos.z);
        DrawLineEx(a, b, 3.0f, { 90, 95, 105, 220 });
    }

    // car dot
    DrawCircleV(toScreen(carXZ.x, carXZ.y), 4.0f, kAccent);
}

void DrawMenuScreen(int selection, const std::string& trackName, float record,
                    bool gamepad)
{
    const int screenW = GetScreenWidth();
    const int screenH = GetScreenHeight();

    // dim the scene behind the menu
    DrawRectangle(0, 0, screenW, screenH, { 0, 0, 0, 150 });

    const char* title = "R A C I N G";
    int titleY = screenH / 2 - 160;
    DrawText(title, screenW / 2 - TextLength(title) * 18, titleY, 64, kAccent);
    DrawText(trackName.c_str(), screenW / 2 - TextLength(trackName.c_str()) * 5,
             titleY + 80, 20, kTextDim);
    std::string recLine = TextFormat("record: %s", FormatLapTime(record).c_str());
    DrawText(recLine.c_str(), screenW / 2 - TextLength(recLine.c_str()) * 5,
             titleY + 106, 20, TimeColor(record));

    const char* items[2] = { "START RACE", "QUIT" };
    for (int i = 0; i < 2; ++i) {
        bool sel = (i == selection);
        Color c = sel ? kAccent : kTextDim;
        int size = sel ? 32 : 26;
        int y = screenH / 2 + 10 + i * 56;
        int w = TextLength(items[i]) * size;
        DrawText(items[i], screenW / 2 - w / 2, y, size, c);
        if (sel) DrawText(">", screenW / 2 - w / 2 - 30, y, size, c);
    }

    const char* hints = gamepad
        ? "D-pad: navigate    A: select    Start: quit    B: next track"
        : "W/S or arrows: navigate    Enter: select    Esc: quit    T: next track";
    DrawText(hints, screenW / 2 - TextLength(hints) * 4, screenH - 48, 16, kTextDim);
}

void DrawCountdownOverlay(float phaseTime)
{
    const int screenW = GetScreenWidth();
    const int screenH = GetScreenHeight();

    int count = 3 - (int)phaseTime; // 3, 2, 1 during the countdown
    if (count < 1) count = 1;
    if (count > 3) count = 3;

    // pop animation: shrink with the fraction of the current second
    float frac = phaseTime - (float)(int)phaseTime;
    int size = 120 + (int)(40.0f * (1.0f - frac));

    DrawText(TextFormat("%d", count), screenW / 2 - size / 2,
             screenH / 2 - size, size, kAccent);
}

void DrawFinishScreen(float lastLap, float bestLap, float record, bool newRecord)
{
    const int screenW = GetScreenWidth();
    const int screenH = GetScreenHeight();

    DrawRectangle(0, 0, screenW, screenH, { 0, 0, 0, 120 });

    const char* title = "FINISH";
    int y = screenH / 2 - 120;
    DrawText(title, screenW / 2 - TextLength(title) * 30, y, 60, kGood);

    std::string lapLine = TextFormat("lap:   %s", FormatLapTime(lastLap).c_str());
    std::string bestLine = TextFormat("best:  %s", FormatLapTime(bestLap).c_str());
    DrawText(lapLine.c_str(), screenW / 2 - 140, y + 84, 28, kTextMain);
    DrawText(bestLine.c_str(), screenW / 2 - 140, y + 120, 28, kAccent);

    if (newRecord) {
        const char* nr = "NEW RECORD!";
        DrawText(nr, screenW / 2 - TextLength(nr) * 16, y + 164, 32, kAccent);
    } else {
        std::string recLine = TextFormat("record: %s", FormatLapTime(record).c_str());
        DrawText(recLine.c_str(), screenW / 2 - 140, y + 164, 24, kTextDim);
    }

    const char* hint = "Enter / A: back to menu";
    DrawText(hint, screenW / 2 - TextLength(hint) * 4, screenH - 60, 18, kTextDim);
}