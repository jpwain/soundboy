#include "settings.hpp"
#include <windows.h>
#include <shlobj.h>
#include <cstring>
#include <fstream>
#include <vector>

namespace soundboy {
namespace {
// Version 1 is a bounded sequence of little-endian 32-bit fields and
// length-prefixed UTF-16 strings. Never deserialize pointers or struct padding.
constexpr int signature = 0x53423001;
struct Archive {
    std::vector<char> bytes;
    size_t pos = 0;
    bool reading = false;

    int number(int value, int low, int high) {
        if (reading) {
            if (bytes.size() - pos < sizeof value) throw 0;
            std::memcpy(&value, bytes.data() + pos, sizeof value);
            pos += sizeof value;
        } else {
            auto data = reinterpret_cast<const char*>(&value);
            bytes.insert(bytes.end(), data, data + sizeof value);
        }
        if (value < low || value > high) throw 0;
        return value;
    }
    void string(std::wstring& s) {
        const auto len = size_t(number(int(s.size()), 0, 32768));
        const auto count = len * sizeof(wchar_t);
        if (reading) {
            if (bytes.size() - pos < count) throw 0;
            s.resize(len);
            std::memcpy(s.data(), bytes.data() + pos, count);
            pos += count;
            if (s.find(L'\0') != s.npos) throw 0;
        } else {
            const auto data = reinterpret_cast<const char*>(s.data());
            bytes.insert(bytes.end(), data, data + count);
        }
    }
    void transfer(Settings& s) {
        number(signature, signature, signature);
        s.mic = number(s.mic, -37, 24);
        s.fx = number(s.fx, -37, 12);
        s.monitor = number(s.monitor, -37, 0);
        s.muted = number(s.muted, 0, 1) != 0;
        s.monitoring = number(s.monitoring, 0, 1) != 0;
        s.hold = number(s.hold, 0, 1) != 0;
        s.key = number(s.key, 1, 254);
        s.shortcut = number(s.shortcut, 0, 5);
        s.selected = unsigned(number(int(s.selected), 0, padCount - 1));
        for (int& level : s.levels) level = number(level, -37, 12);
        for (auto& name : s.sounds) {
            string(name);
            if (!name.empty() && name != L"cow" && name != L"check" &&
                !std::filesystem::path(name).is_absolute()) throw 0;
        }
        for (auto& id : s.endpoints) string(id);
        string(s.midi);
        if (reading && pos != bytes.size()) throw 0;
    }
};
}

std::filesystem::path settingsFolder() {
    PWSTR path = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &path))) return {};
    auto dir = std::filesystem::path(path) / L"Soundboy";
    CoTaskMemFree(path);
    return dir;
}

SettingsFile::~SettingsFile() { if (lock_) CloseHandle(lock_); }

bool SettingsFile::open(const std::filesystem::path& dir, Settings& settings) try {
    if (dir.empty()) return false;
    std::filesystem::create_directories(dir);
    HANDLE lock = CreateFileW((dir / L"board.lock").c_str(), GENERIC_WRITE, 0, nullptr,
                              OPEN_ALWAYS, FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
    if (lock == INVALID_HANDLE_VALUE) return false;
    lock_ = lock;
    const auto path = dir / L"board.dat";
    if (std::filesystem::exists(path)) {
        const auto size = std::filesystem::file_size(path);
        if (!size || size > 1024 * 1024) return false;
        Archive a;
        a.reading = true;
        a.bytes.resize(size);
        std::ifstream input(path, std::ios::binary);
        if (!input.read(a.bytes.data(), std::streamsize(size))) return false;
        Settings next;
        a.transfer(next);
        settings = std::move(next);
    }
    path_ = path;
    return true;
} catch (...) { return false; }

bool SettingsFile::save(const Settings& settings) try {
    if (path_.empty()) return false;
    auto copy = settings;
    Archive a;
    a.transfer(copy);
    const auto tmp = path_.parent_path() / L"board.tmp";
    HANDLE file = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    const bool ok = WriteFile(file, a.bytes.data(), DWORD(a.bytes.size()), &written, nullptr)
        && written == a.bytes.size() && FlushFileBuffers(file);
    CloseHandle(file);
    if (ok && MoveFileExW(tmp.c_str(), path_.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
        return true;
    DeleteFileW(tmp.c_str());
    return false;
} catch (...) { return false; }
}
