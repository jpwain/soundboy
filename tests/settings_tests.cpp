#include "settings.hpp"

#include <windows.h>
#include <fstream>
#include <iostream>
#include <stdexcept>

using namespace soundboy;
#define REQUIRE(expr) do { if (!(expr)) throw std::runtime_error(#expr); } while (false)

int main() try {
    const auto dir = std::filesystem::temp_directory_path() /
        (L"Soundboy-test-" + std::to_wstring(GetCurrentProcessId()));
    REQUIRE(std::filesystem::create_directory(dir));
    Settings expected;
    {
        SettingsFile file;
        REQUIRE(file.open(dir, expected));
        REQUIRE(!expected.hold && expected.key == VK_XBUTTON1);
        expected.hold = true;
        expected.key = VK_XBUTTON2;
        expected.monitoring = false;
        expected.muted = true;
        expected.mic = 9;
        expected.monitor = -33;
        expected.fx = -10;
        expected.selected = 7;
        expected.shortcut = 5;
        expected.levels = {0, -37, 5, 6, 12, -30, 0, 2};
        expected.endpoints = {L"front", L"cable", L"return", L"headphones"};
        expected.midi = L"LPD8";
        expected.sounds[7] = L"C:\\Sounds\\Test \u2605 & \u8a9e.wav";
        REQUIRE(file.save(expected));
        SettingsFile second;
        Settings blank;
        REQUIRE(!second.open(dir, blank) && !second.save(blank));
        Settings invalid = expected;
        invalid.levels[3] = 59;
        REQUIRE(!file.save(invalid));
    }
    {
        SettingsFile file;
        Settings actual;
        REQUIRE(file.open(dir, actual));
        REQUIRE(actual == expected);
        actual.key = 'V';
        REQUIRE(file.save(actual));
    }
    const auto path = dir / "board.dat";
    const auto length = std::filesystem::file_size(path);
    std::filesystem::resize_file(path, length - 1);
    {
        SettingsFile file;
        Settings actual;
        REQUIRE(!file.open(dir, actual) && actual == Settings{});
        REQUIRE(!file.save(expected));
        REQUIRE(std::filesystem::file_size(path) == length - 1);
    }
    std::filesystem::remove(path);
    std::filesystem::remove(dir);
    std::cout << "Settings round trip, locking and recovery passed\n";
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
