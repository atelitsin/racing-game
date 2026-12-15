#pragma once
// Persistent lap records, stored in a text file in the user directory.
// Windows: %APPDATA%\RacingGame\records.txt ; macOS/Linux: $HOME/.racing/records.txt
// File format: one "trackName bestSeconds" pair per line.
#include <string>

std::string RecordsFilePath();
bool LoadBestLap(const std::string& trackName, float& bestSeconds);
void SaveBestLap(const std::string& trackName, float bestSeconds);