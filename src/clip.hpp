#pragma once

#include <cstddef>
#include <filesystem>
#include <span>
#include <vector>

namespace soundboy {

// Decoded outside the render loops. Restoring a saved slot needs its source file.
struct Clip {
    std::vector<float> samples;
    unsigned rate;
    bool truncated;
};

Clip loadWav(const std::filesystem::path& path);
Clip decodeWav(std::span<const std::byte> bytes);

} // namespace soundboy
