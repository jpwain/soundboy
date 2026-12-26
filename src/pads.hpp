#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace soundboy {
constexpr unsigned padCount = 8, firstNote = 36;
constexpr std::optional<unsigned> padForNote(unsigned note) {
    if (note < firstNote || note >= firstNote + padCount) return {};
    return note - firstNote;
}
using Levels = std::array<int, padCount>;

// One writer (dialog), one reader (one endpoint). Only the middle index is
// shared. The writer recycles retired storage, never the audio worker. A new
// clip takes effect at the next hit so a playing voice keeps its original tail.
class Pad {
    static constexpr unsigned dirty = 4;
    std::array<std::vector<float>, 3> buffers_;
    std::atomic<unsigned> middle_{1};
    unsigned back_ = 2, front_ = 0;
    std::atomic<int64_t> command_{};
    size_t cursor_ = 0;
public:
    void replace(std::vector<float> samples) {
        buffers_[back_] = std::move(samples);
        back_ = middle_.exchange(back_ | dirty) & ~dirty;
    }
    void trigger(int64_t tick) { command_ = tick; }
    void silence() { command_ = -1; }

    // Audio thread only. Multiple hits on the same pad within a block
    // coalesce. Independent pads all start on the next writable frame.
    int64_t beginBlock() {
        const auto tick = command_.exchange(0);
        if (tick < 0) cursor_ = buffers_[front_].size();
        if (tick <= 0) return 0;
        if (middle_.load() & dirty) front_ = middle_.exchange(front_) & ~dirty;
        cursor_ = 0;
        return playing() ? tick : 0;
    }
    bool playing() const { return cursor_ < buffers_[front_].size(); }
    void add(std::span<float> block, float gain) {
        const auto& samples = buffers_[front_];
        const size_t n = (std::min)(block.size(), samples.size() - cursor_);
        for (size_t i = 0; i < n; ++i) block[i] += samples[cursor_ + i] * gain;
        cursor_ += n;
    }
};

struct PadBus {
    std::array<Pad, padCount> pads;
    void silence() { for (auto& pad : pads) pad.silence(); }
};

// Only a fresh press may open a newly armed hold key. Changing the key,
// muting or losing key state must not leave the mic latched open.
class MicGate {
    int key_ = -1;
    bool armed_ = false;
public:
    bool open = false;
    bool update(int key, bool down, bool muted) {
        if (key != key_ || muted) armed_ = false;
        key_ = key;
        if (!down && !muted) armed_ = true;
        const bool next = !muted && (key == 0 || (armed_ && down));
        const bool changed = open != next;
        open = next;
        return changed;
    }
};
} // namespace soundboy
