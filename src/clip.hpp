#pragma once

#include <cstddef>
#include <filesystem>
#include <span>
#include <vector>

namespace soundboy {

// Decoded before arming. The source file can be moved or removed afterwards.
struct Clip {
    std::vector<float> samples;
    unsigned rate;
    bool truncated;
};

Clip loadWav(const std::filesystem::path& path);
Clip decodeWav(std::span<const std::byte> bytes);

} // namespace soundboy
