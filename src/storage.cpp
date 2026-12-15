#include "storage.h"

#include <cstdlib>
#include <fstream>
#include <sstream>

#ifdef _WIN32
#include <direct.h>
#else
#include <sys/stat.h>
#include <sys/types.h>
#endif

namespace {

std::string RecordsDir()
{
    const char* home = nullptr;
#ifdef _WIN32
    home = std::getenv("APPDATA");
    if (!home) home = std::getenv("USERPROFILE");
#else
    home = std::getenv("HOME");
#endif
    std::string base = home ? home : ".";
#ifdef _WIN32
    return base + "\\RacingGame";
#else
    return base + "/.racing";
#endif
}

void EnsureDir(const std::string& path)
{
#ifdef _WIN32
    _mkdir(path.c_str());
#else
    mkdir(path.c_str(), 0755);
#endif
}

} // namespace

std::string RecordsFilePath()
{
    return RecordsDir() + "/records.txt";
}

bool LoadBestLap(const std::string& trackName, float& bestSeconds)
{
    std::ifstream f(RecordsFilePath());
    if (!f) return false;
    std::string line;
    bool found = false;
    while (std::getline(f, line)) {
        // strip comments and trailing whitespace
        size_t hash = line.find('#');
        if (hash != std::string::npos) line = line.substr(0, hash);
        std::istringstream ss(line);
        std::string name;
        float secs = 0.0f;
        if (ss >> name >> secs) {
            if (name == trackName && secs > 0.0f) {
                bestSeconds = secs;
                found = true; // keep reading: last entry wins if duplicated
            }
        }
    }
    return found;
}

void SaveBestLap(const std::string& trackName, float bestSeconds)
{
    if (bestSeconds <= 0.0f) return;
    std::string dir = RecordsDir();
    EnsureDir(dir);
    // read existing lines, replace or append the entry for this track
    std::ostringstream out;
    std::ifstream in(RecordsFilePath());
    std::string line;
    bool replaced = false;
    while (std::getline(in, line)) {
        size_t hash = line.find('#');
        if (hash != std::string::npos) line = line.substr(0, hash);
        std::istringstream ss(line);
        std::string name;
        float secs = 0.0f;
        if (ss >> name >> secs) {
            if (name == trackName) {
                out << trackName << " " << bestSeconds << "\n";
                replaced = true;
                continue;
            }
        }
        if (!line.empty()) out << line << "\n";
    }
    in.close();
    if (!replaced) out << trackName << " " << bestSeconds << "\n";
    std::ofstream f(RecordsFilePath(), std::ios::trunc);
    f << out.str();
}