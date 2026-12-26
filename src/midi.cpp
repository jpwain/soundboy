#include "midi.hpp"

#include <algorithm>
#include <cwctype>

namespace soundboy {

std::optional<MidiMessage> decodeMidi(uint32_t packed) {
    unsigned type = packed & 0xf0;
    unsigned first = (packed >> 8) & 0xff;
    unsigned second = (packed >> 16) & 0xff;
    if (type < 0x80 || type >= 0xf0 || first > 127) return {};
    if (type == 0xc0 || type == 0xd0) second = 0;
    if (second > 127) return {};
    if (type == 0x90 && !second) type = 0x80;
    return MidiMessage{type, (packed & 15) + 1, first, second};
}

std::wstring MidiMessage::text() const {
    const auto prefix = L"Ch " + std::to_wstring(channel) + L"    ";
    const auto n = std::to_wstring(number), v = std::to_wstring(value);
    switch (type) {
    case 0x80: return prefix + L"Note Off  " + n + L"    Vel " + v;
    case 0x90: return prefix + L"Note On  " + n + L"    Vel " + v;
    case 0xa0: return prefix + L"Key pressure  " + n + L"    Value " + v;
    case 0xb0: return prefix + L"CC  " + n + L"    Value " + v;
    case 0xc0: return prefix + L"Program Change  " + n;
    case 0xd0: return prefix + L"Channel pressure  " + n;
    case 0xe0: return prefix + L"Pitch bend  " + std::to_wstring(number + value * 128);
    default: return {};
    }
}

int findLpd8(const std::vector<MidiPort>& ports) {
    int found = -1;
    for (size_t i = 0; i < ports.size(); ++i) {
        std::wstring id;
        for (auto c : ports[i].name)
            if (std::iswalnum(c)) id += wchar_t(std::towupper(c));
        if (id.find(L"LPD8") == std::wstring::npos) continue;
        if (found >= 0) return -1;
        found = int(i);
    }
    return found;
}

void MidiHistory::add(const MidiMessage& message) {
    events[count++ % capacity] = message;
    if (message.hit()) {
        lastHit = message;
        ++hits;
    }
}

const MidiMessage& MidiHistory::newest(size_t offset) const {
    return events[(count - 1 - offset) % capacity];
}

std::wstring MidiHistory::log() const {
    std::wstring lines;
    for (size_t i = 0; i < std::min<uint64_t>(count, capacity); ++i)
        lines += L"#" + std::to_wstring(count - i) + L"    " + newest(i).text() + L"\r\n";
    return lines;
}

bool TriggerCounts::receive(Source source, bool live, const MidiMessage* message) {
    if (!live) return false;
    switch (source) {
    case Source::midi:
        if (!message || !message->hit()) return false;
        ++midi;
        last = L"MIDI note " + std::to_wstring(message->number);
        break;
    case Source::button: ++button; last = L"Button"; break;
    case Source::shortcut: ++shortcut; last = L"Shortcut"; break;
    }
    return true;
}

std::wstring TriggerCounts::summary() const {
    return L"MIDI " + std::to_wstring(midi) + L"     Key " + std::to_wstring(shortcut)
         + L"     Button " + std::to_wstring(button);
}
} // namespace soundboy
