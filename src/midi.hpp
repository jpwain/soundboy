#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace soundboy {

struct MidiMessage {
    unsigned type, channel, number, value;

    bool hit() const { return type == 0x90; }
    bool modeHint() const { return type == 0xb0 || type == 0xc0; }
    std::wstring text() const;
};

// WinMM packs the status byte first, then one or two seven-bit data bytes.
// Ignore system traffic (including clock and active sensing).
std::optional<MidiMessage> decodeMidi(uint32_t packed);

struct MidiPort {
    unsigned index;
    std::wstring name;
    bool operator==(const MidiPort&) const = default;
};
int findLpd8(const std::vector<MidiPort>& ports);

struct MidiHistory {
    static constexpr size_t capacity = 8;
    std::array<MidiMessage, capacity> events{};
    uint64_t count = 0, hits = 0;
    std::optional<MidiMessage> lastHit;

    void add(const MidiMessage& message);
    const MidiMessage& newest(size_t offset = 0) const;
    std::wstring log() const;
};

enum class Source { button, shortcut, midi };

struct TriggerCounts {
    uint64_t button = 0, shortcut = 0, midi = 0;
    std::wstring last;
    bool receive(Source source, bool live, const MidiMessage* message = nullptr);
    std::wstring summary() const;
};
} // namespace soundboy
