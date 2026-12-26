#pragma once

#include <miniaudio.h>
#include "pads.hpp"
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace soundboy {

float peak(std::span<const float> samples);
constexpr int muteDb = -37;
float gainFromDb(int db);
int peakDb(float amplitude);
std::vector<float> convertRecording(std::span<const float> recording, unsigned from, unsigned to);

class Resampler {
public:
    Resampler(unsigned from, unsigned to);
    ~Resampler();
    Resampler(const Resampler&) = delete;
    Resampler& operator=(const Resampler&) = delete;

    void setCorrection(double ppm);
    void reset();
    size_t convert(std::span<const float> source, std::span<float> dest);
    size_t required(size_t frames) const;

private:
    ma_linear_resampler state_{};
    double nominal_;
    unsigned lastNumerator_ = 0;
};

// All methods belong to the audio thread. The two endpoints wake independently.
// Keep the queue in mic frames and never change the test sound's playback rate.
class MicBridge {
public:
    MicBridge(unsigned micRate, unsigned renderRate, size_t targetFrames);
    void push(std::span<const float> frames);
    void pull(std::span<float> dest);
    void discontinuity();
    void closeGate() { discontinuity(); last_ = 0; }

    size_t buffered() const { return count_; }
    double correction() const { return ppm_; }
    uint64_t underruns = 0, overflows = 0;

private:
    void adjust(size_t frames);

    Resampler src_;
    unsigned inRate_, outRate_;
    size_t target_, capacity_;
    // Mirrored ring gives the converter a continuous input span across wrap.
    std::vector<float> buffer_;
    size_t first_ = 0, count_ = 0, elapsed_ = 0;
    bool ready_ = false;
    double filtered_ = 0, integral_ = 0, ppm_ = 0;
    float fade_ = 0, last_ = 0;
};

// Each endpoint owns its own cursors and a preallocated mono scratch buffer.
class Mixer {
public:
    Mixer(PadBus& bus, size_t maxFrames) : bus_(bus), scratch_(maxFrames) {}
    float process(std::span<float> mic, float micGain, float fxGain, const Levels& levels);
    void monitor(std::span<float> output, float gain, const Levels& levels);
    uint64_t limited = 0, starts = 0;
    int64_t lastTick = 0;
    unsigned playing = 0;
private:
    void effects(std::span<float> output, const Levels& levels);
    PadBus& bus_;
    std::vector<float> scratch_;
};

} // namespace soundboy
