#include "clip.hpp"
#include "mixer.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace soundboy {
namespace {
auto wavConfig() {
    auto config = ma_decoder_config_init(ma_format_f32, 1, 0);
    config.encodingFormat = ma_encoding_format_wav;
    return config;
}

Clip readClip(ma_decoder& decoder, ma_result result) {
    if (result != MA_SUCCESS) throw std::runtime_error("Cannot open WAV. Try a PCM WAV file.");
    struct Close {
        ma_decoder* decoder;
        ~Close() { ma_decoder_uninit(decoder); }
    } close{&decoder};

    ma_uint32 channels = 0;
    const auto rate = decoder.outputSampleRate;
    if (ma_data_source_get_data_format(decoder.pBackend, nullptr, &channels, nullptr, nullptr, 0)
            != MA_SUCCESS || channels < 1 || channels > 2 || rate < 8000 || rate > 192000)
        throw std::runtime_error("Choose a mono or stereo WAV at 8 to 192 kHz.");

    // Never allocate for a whole song. Read one extra frame to detect truncation.
    const size_t limit = 10 * rate;
    Clip clip{std::vector<float>(limit + 1), rate, false};
    ma_uint64 count = 0;
    result = ma_decoder_read_pcm_frames(&decoder, clip.samples.data(), clip.samples.size(), &count);
    if ((result != MA_SUCCESS && result != MA_AT_END) || count == 0)
        throw std::runtime_error("WAV is empty or unreadable.");
    clip.truncated = count > limit;
    clip.samples.resize(std::min(size_t(count), limit));
    for (float& v : clip.samples) {
        if (!std::isfinite(v)) throw std::runtime_error("Invalid audio data in WAV.");
        v = std::clamp(v, -1.f, 1.f);
    }
    if (clip.truncated) {
        const auto fade = rate / 50;
        for (unsigned i = 0; i < fade; ++i)
            clip.samples[limit - 1 - i] *= float(i) / float(fade);
    }
    if (peak(clip.samples) < .00001f)
        throw std::runtime_error("No audible signal in the first ten seconds. Try a different WAV.");
    return clip;
}
} // namespace

Clip loadWav(const std::filesystem::path& path) {
    const auto config = wavConfig();
    ma_decoder decoder{};
#ifdef _WIN32
    const auto result = ma_decoder_init_file_w(path.c_str(), &config, &decoder);
#else
    const auto result = ma_decoder_init_file(path.c_str(), &config, &decoder);
#endif
    return readClip(decoder, result);
}

Clip decodeWav(std::span<const std::byte> bytes) {
    if (bytes.empty()) throw std::runtime_error("Missing WAV data.");
    const auto config = wavConfig();
    ma_decoder decoder{};
    return readClip(decoder, ma_decoder_init_memory(bytes.data(), bytes.size(), &config, &decoder));
}

} // namespace soundboy
