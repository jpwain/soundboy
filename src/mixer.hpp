#pragma once

#include <miniaudio.h>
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

// Each render endpoint owns its own cursor in that endpoint's sample rate.
// The local renderer has no microphone input and overwrites its entire buffer.
class EffectPlayer {
public:
    explicit EffectPlayer(std::vector<float> sound);
    void trigger() { cursor_ = 0; }
    float next() { return cursor_ < sound_.size() ? sound_[cursor_++] : 0.f; }
    void render(std::span<float> output, float gain);
private:
    std::vector<float> sound_;
    size_t cursor_ = sound_.size();
};

class Mixer {
public:
    explicit Mixer(std::vector<float> sound);
    void trigger() { effect_.trigger(); }
    float process(std::span<float> mic, float micGain, float testGain);
    uint64_t limited = 0;
private:
    EffectPlayer effect_;
};

} // namespace soundboy
