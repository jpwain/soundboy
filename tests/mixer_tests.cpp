#include "mixer.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>

using namespace soundboy;

#define REQUIRE(expr) do { if (!(expr)) throw std::runtime_error(#expr); } while (false)

void mixing() {
    Mixer mixer(48000);
    std::array<float, 480> block{};
    mixer.process(block, .8f, .5f);
    REQUIRE(peak(block) == 0);
    block.fill(.25f);
    mixer.process(block, .8f, .5f);
    REQUIRE(std::abs(peak(block) - .2f) < .00001f);
    mixer.trigger();
    block.fill(0);
    mixer.process(block, 1, 1);
    const auto attack = block;
    REQUIRE(peak(block) > .25f);
    mixer.trigger();
    block.fill(0);
    mixer.process(block, 1, 1);
    REQUIRE(block == attack);
    for (int i = 1; i < 200; ++i) {
        block.fill(.1f);
        mixer.process(block, 1, 1);
        REQUIRE(peak(block) > .15f);
    }
    block.fill(0);
    mixer.process(block, 1, 1);
    REQUIRE(peak(block) == 0);
    block.fill(2);
    block[0] = -2;
    block[1] = std::numeric_limits<float>::quiet_NaN();
    mixer.process(block, 1, 1);
    REQUIRE(block[0] == -.98f && block[1] == 0 && block[2] == .98f);
    REQUIRE(mixer.limited == 479);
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

int main() try {
    mixing();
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
