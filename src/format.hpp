#pragma once

#include <windows.h>
#include <mmreg.h>
#include <ks.h>
#include <ksmedia.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <span>
#include <string>

namespace soundboy {
enum class Encoding { fp32, pcm16, pcm24, pcm32 };

struct Format {
    unsigned rate = 0, channels = 0, bytes = 0;
    Encoding encoding{};

    void read(const WAVEFORMATEX& w) {
        rate = w.nSamplesPerSec;
        channels = w.nChannels;
        bytes = w.wBitsPerSample / 8;
        WORD tag = w.wFormatTag;
        if (tag == WAVE_FORMAT_EXTENSIBLE && w.cbSize >= 22) {
            const auto& ext = reinterpret_cast<const WAVEFORMATEXTENSIBLE&>(w);
            if (ext.SubFormat == KSDATAFORMAT_SUBTYPE_IEEE_FLOAT) tag = WAVE_FORMAT_IEEE_FLOAT;
            if (ext.SubFormat == KSDATAFORMAT_SUBTYPE_PCM) tag = WAVE_FORMAT_PCM;
        }
        if (channels < 1 || channels > 2 || rate < 8000 || rate > 192000 ||
            w.nBlockAlign != channels * bytes || w.wBitsPerSample != bytes * 8)
            throw std::wstring(L"Unsupported endpoint format. Try mono or stereo at 48 kHz.");
        if (tag == WAVE_FORMAT_IEEE_FLOAT && bytes == 4) encoding = Encoding::fp32;
        else if (tag == WAVE_FORMAT_PCM && bytes == 2) encoding = Encoding::pcm16;
        else if (tag == WAVE_FORMAT_PCM && bytes == 3) encoding = Encoding::pcm24;
        else if (tag == WAVE_FORMAT_PCM && bytes == 4) encoding = Encoding::pcm32;
        else throw std::wstring(L"Unsupported sample type. Use float32 or 16, 24 or 32 bit PCM.");
    }

    float sample(const BYTE* p) const {
        switch (encoding) {
        case Encoding::fp32: {
            float v;
            std::memcpy(&v, p, sizeof v);
            return std::isfinite(v) ? v : 0.f;
        }
        case Encoding::pcm16: return float(int16_t(p[0] | (p[1] << 8))) / 32768.f;
        case Encoding::pcm24:
            return float(p[0] + 256 * p[1] + 65536 * int8_t(p[2])) / 8388608.f;
        case Encoding::pcm32: {
            int32_t v;
            std::memcpy(&v, p, sizeof v);
            return float(v) / 2147483648.f;
        }
        }
        return 0;
    }

    void decode(const BYTE* p, std::span<float> mono) const {
        for (float& v : mono) {
            v = channels == 1 ? sample(p) : .5f * (sample(p) + sample(p + bytes));
            p += channels * bytes;
        }
    }
    void encode(std::span<const float> mono, BYTE* p) const {
        for (float v : mono) {
            v = std::clamp(v, -1.f, 1.f);
            if (encoding == Encoding::fp32) std::memcpy(p, &v, sizeof v);
            else {
                const auto pcm = uint32_t(int32_t(double(v) * 2147483647.));
                for (unsigned b = 0; b < bytes; ++b)
                    p[b] = BYTE(pcm >> (8 * (4 - bytes + b)));
            }
            if (channels == 2) std::memcpy(p + bytes, p, bytes);
            p += channels * bytes;
        }
    }
};

} // namespace soundboy
