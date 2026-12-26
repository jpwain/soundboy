#include "mixer.hpp"

#include <algorithm>
#include <cmath>
#include <utility>
#include <stdexcept>

namespace soundboy {

float peak(std::span<const float> samples) {
    float result = 0;
    for (float sample : samples) result = std::max(result, std::abs(sample));
    return result;
}

float gainFromDb(int db) {
    return db <= muteDb ? 0.f : std::pow(10.f, db / 20.f);
}

int peakDb(float amplitude) {
    return amplitude > 0 ? int(std::lround(20 * std::log10(amplitude))) : -120;
}

static void check(ma_result result) {
    if (result != MA_SUCCESS) throw std::runtime_error("Sample rate conversion failed");
}

Resampler::Resampler(unsigned from, unsigned to) : nominal_(double(from) / to) {
    auto config = ma_linear_resampler_config_init(ma_format_f32, 1, from, to);
    // No anti-alias filter is needed for tiny adjustments around unity.
    if (from == to) config.lpfOrder = 0;
    check(ma_linear_resampler_init(&config, nullptr, &state_));
}

Resampler::~Resampler() { ma_linear_resampler_uninit(&state_, nullptr); }

void Resampler::reset() {
    check(ma_linear_resampler_reset(&state_));
    setCorrection(0);
}

void Resampler::setCorrection(double ppm) {
    // In 0.11.26 the fractional timer is rescaled with a 32-bit product.
    // Keep both denominators below 65536 during live changes. The step
    // is approximately 17 ppm when input and output rates match.
    const unsigned denominator = 60000;
    const unsigned n = unsigned(std::lround(nominal_ * (1 + ppm * 1e-6) * denominator));
    if (n != lastNumerator_) {
        check(ma_linear_resampler_set_rate(&state_, n, denominator));
        lastNumerator_ = n;
    }
}

size_t Resampler::required(size_t frames) const {
    ma_uint64 need = 0;
    check(ma_linear_resampler_get_required_input_frame_count(&state_, frames, &need));
    return size_t(need);
}

size_t Resampler::convert(std::span<const float> source, std::span<float> dest) {
    ma_uint64 read = source.size(), written = dest.size();
    check(ma_linear_resampler_process_pcm_frames(&state_, source.data(), &read, dest.data(), &written));
    if (written != dest.size()) throw std::runtime_error("Incomplete sample rate conversion");
    return size_t(read);
}

std::vector<float> convertRecording(std::span<const float> recording, unsigned from, unsigned to) {
    if (from == to) return {recording.begin(), recording.end()};
    Resampler converter(from, to);
    std::vector<float> out(recording.size() * to / from);
    converter.convert(recording, out);
    return out;
}

MicBridge::MicBridge(unsigned micRate, unsigned renderRate, size_t targetFrames)
    : src_(micRate, renderRate), inRate_(micRate), outRate_(renderRate),
      target_(targetFrames), capacity_(targetFrames * 4), buffer_(capacity_ * 2) {}

void MicBridge::discontinuity() {
    first_ = count_ = elapsed_ = 0;
    filtered_ = integral_ = ppm_ = 0;
    fade_ = 0;
    ready_ = false;
    src_.reset();
}

void MicBridge::push(std::span<const float> frames) {
    if (frames.size() > capacity_ - count_) {
        ++overflows;
        discontinuity();
        frames = frames.last(std::min(frames.size(), target_));
    }
    size_t pos = (first_ + count_) % capacity_;
    for (float sample : frames) {
        buffer_[pos] = buffer_[pos + capacity_] = std::isfinite(sample) ? sample : 0;
        if (++pos == capacity_) pos = 0;
    }
    count_ += frames.size();
}

void MicBridge::adjust(size_t frames) {
    // Compare pre-read occupancy to the priming target. Low-pass packet
    // jitter, then slew a bounded PI controller at approximately 10 Hz.
    const double seconds = double(frames) / outRate_;
    const double error = (double(count_) - double(target_)) / inRate_;
    filtered_ += std::min(1., seconds / .75) * (error - filtered_);
    elapsed_ += frames;
    if (elapsed_ < outRate_ / 10) return;
    integral_ = std::clamp(integral_ + 16000 * filtered_ * elapsed_ / outRate_, -500., 500.);
    const double wanted = std::clamp(250000 * filtered_ + integral_, -500., 500.);
    ppm_ += std::clamp(wanted - ppm_, -20., 20.);
    src_.setCorrection(ppm_);
    elapsed_ = 0;
}

void MicBridge::pull(std::span<float> dest) {
    if (!ready_ && count_ >= target_) ready_ = true;
    if (ready_) {
        adjust(dest.size());
        if (src_.required(dest.size()) > count_) {
            ++underruns;
            discontinuity();
        }
    }
    if (!ready_) {
        const float start = last_;
        const size_t ramp = std::min(dest.size(), size_t(outRate_ / 500));
        for (size_t i = 0; i < dest.size(); ++i)
            dest[i] = i < ramp ? start * (1.f - float(i + 1) / float(ramp)) : 0.f;
        last_ = 0;
        return;
    }
    const auto used = src_.convert({buffer_.data() + first_, count_}, dest);
    first_ = (first_ + used) % capacity_;
    count_ -= used;
    for (float& v : dest) {
        if (fade_ >= 1) break;
        fade_ = std::min(1.f, fade_ + 500.f / outRate_);
        v *= fade_;
    }
    if (!dest.empty()) last_ = dest.back();
}

void Mixer::effects(std::span<float> output, const Levels& levels) {
    std::fill(output.begin(), output.end(), 0.f);
    lastTick = playing = 0;
    for (unsigned i = 0; i < padCount; ++i) {
        auto& pad = bus_.pads[i];
        if (auto hit = pad.beginBlock()) {
            ++starts;
            lastTick = std::max(lastTick, hit);
        }
        if (pad.playing()) {
            playing |= 1u << i;
            pad.add(output, gainFromDb(levels[i]));
        }
    }
}

void Mixer::monitor(std::span<float> output, float gain, const Levels& levels) {
    effects(output, levels);
    for (float& sample : output)
        sample = std::clamp(sample * gain, -.98f, .98f);
}

float Mixer::process(std::span<float> mic, float micGain, float fxGain, const Levels& levels) {
    auto fx = std::span(scratch_).first(mic.size());
    effects(fx, levels);
    float soundPeak = 0;
    for (size_t i = 0; i < mic.size(); ++i) {
        const float sample = fx[i] * fxGain;
        soundPeak = std::max(soundPeak, std::abs(sample));
        const float sum = (std::isfinite(mic[i]) ? mic[i] : 0) * micGain + sample;
        if (std::abs(sum) > .98f) ++limited;
        mic[i] = std::clamp(sum, -.98f, .98f);
    }
    return soundPeak;
}

} // namespace soundboy
