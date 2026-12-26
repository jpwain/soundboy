#include "mixer.hpp"
#include "clip.hpp"

#include <fstream>

#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>

using namespace soundboy;

#define REQUIRE(expr) do { if (!(expr)) throw std::runtime_error(#expr); } while (false)

void clips(const char* path) {
    auto builtin = loadWav(path);
    REQUIRE(builtin.rate == 24000 && !builtin.truncated);
    REQUIRE(builtin.samples.size() == 84000 && peak(builtin.samples) > .7f);
    std::ifstream file(path, std::ios::binary);
    std::vector<char> bytes((std::istreambuf_iterator<char>(file)), {});
    auto memory = decodeWav(std::as_bytes(std::span(bytes)));
    REQUIRE(memory.samples == builtin.samples);
    auto resampled = convertRecording(builtin.samples, builtin.rate, 48000);
    REQUIRE(resampled.size() == 168000 && peak(resampled) > .7f);
    Mixer mixer(resampled);
    mixer.trigger();
    std::vector<float> block(resampled.size(), .5f);
    REQUIRE(mixer.process(block, 0, 1) > .7f);
    REQUIRE(block == resampled); // Mute only the microphone.
    auto reject = [&](std::span<const char> input) {
        try { decodeWav(std::as_bytes(input)); }
        catch (const std::runtime_error&) { return true; }
        return false;
    };
    REQUIRE(reject({}) && reject(std::span(bytes).first(12)));
    // A stereo 8 kHz PCM file, left at 0.5 and right silent. Longer than the preview.
    const unsigned frames = 80001;
    std::vector<char> stereo(44 + frames * 4);
    auto write = [&](size_t pos, unsigned value, unsigned n) {
        for (unsigned i = 0; i < n; ++i) stereo[pos + i] = char(value >> (i * 8));
    };
    std::copy_n("RIFF", 4, stereo.begin());
    std::copy_n("WAVEfmt ", 8, stereo.begin() + 8);
    std::copy_n("data", 4, stereo.begin() + 36);
    write(4, 36 + frames * 4, 4);
    write(16, 16, 4);
    write(20, 1, 2);
    write(22, 2, 2);
    write(24, 8000, 4);
    write(28, 32000, 4);
    write(32, 4, 2);
    write(34, 16, 2);
    write(40, frames * 4, 4);
    REQUIRE(reject(stereo));
    for (unsigned i = 0; i < frames; ++i) write(44 + 4 * i, 16384, 2);
    auto clip = decodeWav(std::as_bytes(std::span(stereo)));
    REQUIRE(clip.truncated && clip.samples.size() == 80000);
    REQUIRE(std::abs(clip.samples.front() - .25f) < .0001f && clip.samples.back() == 0);
}

void mixing() {
    REQUIRE(peakDb(0) < -60 && peakDb(.01f) == -40 && peakDb(.5f) == -6);
    REQUIRE(gainFromDb(0) == 1 && gainFromDb(muteDb) == 0);
    REQUIRE(std::abs(gainFromDb(6) - 2) < .01f);
    Mixer mixer({.4f, -.4f, .3f, -.3f});
    std::array<float, 480> block{};
    mixer.process(block, .8f, .5f);
    REQUIRE(peak(block) == 0);
    block.fill(.25f);
    mixer.process(block, .8f, .5f);
    REQUIRE(std::abs(peak(block) - .2f) < .00001f);
    mixer.trigger();
    block.fill(.1f);
    mixer.process(std::span(block).first(2), 2, .5f);
    REQUIRE(block[0] == .4f && block[1] == 0);
    mixer.trigger();
    block.fill(0);
    mixer.process(block, 1, 1);
    REQUIRE(block[0] == .4f && block[3] == -.3f && block[4] == 0);
    mixer.trigger();
    block.fill(.1f);
    REQUIRE(mixer.process(block, 1, 0) == 0 && peak(block) == .1f);
    block.fill(2);
    block[0] = -2;
    block[1] = std::numeric_limits<float>::quiet_NaN();
    mixer.process(block, 1, 1);
    REQUIRE(block[0] == -.98f && block[1] == 0 && block[2] == .98f);
    REQUIRE(mixer.limited == 479);
}

void effectsOnly() {
    constexpr float speech = .125f;
    const std::vector<float> sound{.5f, -.25f, .25f, .5f};
    Mixer cable(sound);
    EffectPlayer phones(sound);
    std::array<float, 4> outgoing{}, local{};
    outgoing.fill(speech);
    local.fill(speech); // Treat the headphone buffer as dirty on every wake.
    cable.process(outgoing, 1, 1);
    phones.render(local, 1);
    REQUIRE(peak(local) == 0 && peak(outgoing) == speech);

    auto hit = [&] { cable.trigger(); phones.trigger(); };
    hit();
    cable.process(outgoing, 1, 0);
    phones.render(local, gainFromDb(-12));
    for (size_t i = 0; i < local.size(); ++i) {
        REQUIRE(outgoing[i] == speech);
        REQUIRE(std::abs(local[i] - sound[i] * .25118864f) < 1e-6f);
    }
    hit();
    cable.process(outgoing, 1, .5f);
    phones.render(local, 0);
    REQUIRE(peak(local) == 0);
    for (size_t i = 0; i < outgoing.size(); ++i)
        REQUIRE(outgoing[i] == speech + .5f * sound[i]);

    // Each device consumes its own frames. Local volume changes do not
    // restart a sound or advance the other endpoint's cursor.
    hit();
    phones.render(std::span(local).first(1), .5f);
    phones.render(std::span(local).subspan(1, 2), 1);
    REQUIRE(local[0] == .25f && local[1] == -.25f && local[2] == .25f);
    outgoing.fill(speech);
    cable.process(std::span(outgoing).first(2), 0, 1);
    REQUIRE(outgoing[0] == .5f && outgoing[1] == -.25f);
    hit();
    phones.render(local, 1);
    REQUIRE(std::equal(local.begin(), local.end(), sound.begin()));
    phones.render(local, 1);
    REQUIRE(peak(local) == 0);
}

void differentClocks(const char* path) {
    const auto clip = loadWav(path);
    const auto at48 = convertRecording(clip.samples, clip.rate, 48000);
    const auto at44 = convertRecording(clip.samples, clip.rate, 44100);
    Mixer cable(at48);
    EffectPlayer phones(at44);
    cable.trigger();
    phones.trigger();
    std::array<float, 480> speech;
    std::array<float, 294> headphones;
    for (size_t i = 0; i < 350; ++i) {
        speech.fill(.1f);
        cable.process(speech, 1, .5f);
        for (size_t j = 0; j < speech.size(); ++j)
            REQUIRE(speech[j] == .1f + .5f * at48[i * speech.size() + j]);
        for (size_t k = i * 3 / 2; k < (i + 1) * 3 / 2; ++k) {
            headphones.fill(.1f);
            phones.render(headphones, .25f);
            for (size_t j = 0; j < headphones.size(); ++j)
                REQUIRE(headphones[j] == .25f * at44[k * headphones.size() + j]);
        }
    }
    phones.render(headphones, 1);
    REQUIRE(peak(headphones) == 0);
}

void recovery() {
    MicBridge bridge(48000, 48000, 960);
    std::vector<float> input(960, .4f), block(480);
    bridge.pull(block);
    REQUIRE(bridge.underruns == 0 && peak(block) == 0);
    bridge.push(input);
    bridge.pull(block);
    REQUIRE(std::abs(peak(block) - .4f) < 1e-4f);
    bridge.pull(block);
    bridge.pull(block);
    REQUIRE(bridge.underruns == 1 && block.back() == 0);
    for (int i = 0; i < 5; ++i) bridge.push(input);
    REQUIRE(bridge.overflows == 1 && bridge.buffered() == 960);
    bridge.pull(block);
    REQUIRE(std::abs(peak(block) - .4f) < 1e-4f);
    bridge.discontinuity();
    bridge.pull(block);
    REQUIRE(block.back() == 0 && bridge.buffered() == 0);
}

// Synthetic independent clocks. Five minutes at 10 ms cadence would
// exhaust a fixed 20 ms margin many times over without rate correction.
void drift(unsigned from, unsigned to, int ppm) {
    const unsigned packet = from / 100;
    MicBridge bridge(from, to, packet * 2);
    std::vector<float> mic(packet + 2, .25f), out(to / 100);
    double phase = 0;
    for (int i = 0; i < 30000; ++i) {
        phase += packet * (1. + ppm * 1e-6);
        const auto frames = size_t(phase);
        phase -= double(frames);
        bridge.push({mic.data(), frames});
        bridge.pull(out);
        REQUIRE(std::isfinite(peak(out)) && peak(out) < .5f);
        if (i > 100) REQUIRE(std::abs(out.back() - .25f) < .01f);
    }
    std::cout << from << " to " << to << " at " << ppm << " ppm, final correction "
              << bridge.correction() << ", buffered " << bridge.buffered() << '\n';
    REQUIRE(bridge.underruns == 0 && bridge.overflows == 0);
    REQUIRE(bridge.buffered() > packet / 2 && bridge.buffered() < packet * 2);
    REQUIRE(std::abs(bridge.correction() - ppm) < 55);
}

int main(int argc, char** argv) try {
    REQUIRE(argc == 2);
    clips(argv[1]);
    mixing();
    effectsOnly();
    differentClocks(argv[1]);
    recovery();
    for (int ppm : {-300, 300}) {
        drift(48000, 48000, ppm);
        drift(44100, 48000, ppm);
        drift(48000, 44100, ppm);
    }
    for (unsigned rate : {44100u, 48000u, 96000u}) {
        std::vector<float> recorded(48000 * 5, .2f);
        auto replay = convertRecording(recorded, 48000, rate);
        REQUIRE(replay.size() == rate * 5 && std::abs(replay.back() - .2f) < .001f);
    }
    std::cout << "All mixer tests passed\n";
} catch (const std::exception& e) {
    std::cerr << "Failed: " << e.what() << '\n';
    return 1;
}
