#pragma once

#include "pads.hpp"
#include <filesystem>
#include <string>

namespace soundboy {
// Empty is unassigned. An absolute path names a local WAV. The two
// resource names are reserved and can never collide with absolute paths.
struct Settings {
    std::array<std::wstring, padCount> sounds{L"cow", L"check"};
    Levels levels{};
    int mic = 0, fx = -6, monitor = -12;
    bool muted = false, monitoring = true, hold = false;
    int key = 5, shortcut = 0;
    unsigned selected = 0;
    std::array<std::wstring, 4> endpoints{};
    std::wstring midi = L"*"; // auto-detect one LPD8, empty means Off
    bool operator==(const Settings&) const = default;
};

// Refuse to overwrite an unknown version, damaged file or another instance's settings.
class SettingsFile {
    std::filesystem::path path_;
    void* lock_ = nullptr;
public:
    ~SettingsFile();
    bool open(const std::filesystem::path& dir, Settings& settings);
    bool save(const Settings& settings);
};
std::filesystem::path settingsFolder();
}
