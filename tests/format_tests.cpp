#include "format.hpp"

#include <array>
#include <iostream>
#include <limits>
#include <stdexcept>

using namespace soundboy;

#define REQUIRE(expr) do { if (!(expr)) throw std::runtime_error(#expr); } while (false)

WAVEFORMATEXTENSIBLE wave(WORD bits, WORD channels, bool floating) {
    WAVEFORMATEXTENSIBLE ext{};
    auto& w = ext.Format;
    w.wFormatTag = WAVE_FORMAT_EXTENSIBLE;
    w.nChannels = channels;
    w.nSamplesPerSec = 48000;
    w.wBitsPerSample = bits;
    w.nBlockAlign = WORD(channels * bits / 8);
    w.nAvgBytesPerSec = w.nSamplesPerSec * w.nBlockAlign;
    w.cbSize = sizeof(ext) - sizeof(w);
    ext.Samples.wValidBitsPerSample = bits;
    ext.SubFormat = floating ? KSDATAFORMAT_SUBTYPE_IEEE_FLOAT : KSDATAFORMAT_SUBTYPE_PCM;
    return ext;
}

void roundTrip(WORD bits, WORD channels, bool floating) {
    auto ext = wave(bits, channels, floating);
    Format fmt;
    fmt.read(ext.Format);
    REQUIRE(fmt.channels == channels && fmt.bytes * 8 == bits);
    constexpr std::array<float, 7> input{-1.f, -.75f, -.125f, 0, .125f, .75f, 1.f};
    std::array<BYTE, 8 * input.size()> bytes{};
    fmt.encode(input, bytes.data());
    std::array<float, input.size()> mono{};
    fmt.decode(bytes.data(), mono);
    for (size_t i = 0; i < mono.size(); ++i) {
        REQUIRE(std::abs(input[i] - mono[i]) < .00004f);
        if (channels == 2) {
            auto p = bytes.data() + i * ext.Format.nBlockAlign;
            REQUIRE(std::memcmp(p, p + fmt.bytes, fmt.bytes) == 0);
        }
    }
}

int main() try {
    for (WORD channels : {1, 2}) {
        for (WORD bits : {16, 24, 32}) roundTrip(bits, channels, false);
        roundTrip(32, channels, true);
    }
    auto stereo = wave(32, 2, true).Format;
    stereo.wFormatTag = WAVE_FORMAT_IEEE_FLOAT;
    stereo.cbSize = 0;
    Format fmt;
    fmt.read(stereo);
    const float samples[]{1.f, 0.f, 0.f, -1.f, std::numeric_limits<float>::quiet_NaN(), 0.f};
    std::array<float, 3> mono{};
    fmt.decode(reinterpret_cast<const BYTE*>(samples), mono);
    REQUIRE(mono[0] == .5f && mono[1] == -.5f && mono[2] == 0);
    for (const auto& bad : {wave(32, 6, true), wave(8, 1, false), wave(16, 1, true)}) {
        bool rejected = false;
        try { fmt.read(bad.Format); }
        catch (const std::wstring&) { rejected = true; }
        REQUIRE(rejected);
    }
    std::cout << "Endpoint format tests passed\n";
} catch (const std::exception& e) {
    std::cerr << "Failed: " << e.what() << '\n';
    return 1;
} catch (const std::wstring& reason) {
    std::wcerr << reason << L'\n';
    return 1;
}
