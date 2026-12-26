#include "midi.hpp"

#include <iostream>
#include <stdexcept>

using namespace soundboy;

#define REQUIRE(expr) do { if (!(expr)) throw std::runtime_error(#expr); } while (false)

void portSelection() {
    REQUIRE(findLpd8({}) == -1);
    REQUIRE(findLpd8({{0, L"Another Keyboard"}}) == -1);
    REQUIRE(findLpd8({{1, L"In"}, {4, L"AKAI Professional LPD8 MK2"}}) == 1);
    REQUIRE(findLpd8({{8, L"lpd-8 MIDI"}}) == 0);
    REQUIRE(findLpd8({{0, L"LPD8"}, {2, L"LPD8"}}) == -1);
}

void dispatch() {
    MidiHistory history;
    TriggerCounts counts;
    const auto note = decodeMidi(0x652499);
    REQUIRE(note && note->hit() && note->channel == 10 && note->number == 36 && note->value == 101);
    history.add(*note);
    REQUIRE(!counts.receive(Source::midi, false, &*note));
    REQUIRE(history.count == 1 && history.hits == 1 && counts.midi == 0);
    REQUIRE(counts.receive(Source::midi, true, &*note));
    REQUIRE(counts.midi == 1 && counts.last == L"MIDI note 36");
    for (auto msg : {0x002499u, 0x402489u, 0x7f01b0u, 0x0004c4u, 0x1122afu, 0x0042d1u, 0x4000e3u}) {
        const auto event = decodeMidi(msg);
        REQUIRE(event && !event->hit() && !event->text().empty());
        history.add(*event);
        REQUIRE(!counts.receive(Source::midi, true, &*event));
    }
    REQUIRE(history.count == 8 && history.hits == 1 && history.lastHit->value == 101);
    REQUIRE(history.newest(6).text().find(L"Note Off") != std::wstring::npos);
    REQUIRE(history.newest(4).modeHint() && history.newest(3).modeHint());
    REQUIRE(!counts.receive(Source::shortcut, false));
    REQUIRE(!counts.receive(Source::button, false));
    REQUIRE(counts.receive(Source::shortcut, true) && counts.receive(Source::button, true));
    REQUIRE(counts.button == 1 && counts.shortcut == 1 && counts.midi == 1);
    for (unsigned channel = 0; channel < 16; ++channel) {
        auto hit = decodeMidi(0x017f90 + channel);
        REQUIRE(hit && hit->hit() && hit->channel == channel + 1 && hit->number == 127);
        history.add(*hit);
        REQUIRE(counts.receive(Source::midi, true, &*hit));
    }
    REQUIRE(history.count == 24 && history.hits == 17 && counts.midi == 17);
    REQUIRE(history.newest().channel == 16 && history.newest(7).channel == 9);
    REQUIRE(history.log().starts_with(L"#24 ") && history.log().find(L"#16 ") == std::wstring::npos);
    for (auto ignored : {0u, 0xf8u, 0xfeu, 0xffu, 0xf0u, 0x802490u, 0x018090u})
        REQUIRE(!decodeMidi(ignored));
}

int main() try {
    portSelection();
    dispatch();
    std::cout << "MIDI monitor and trigger tests passed\n";
} catch (const std::exception& error) {
    std::cerr << "Failed: " << error.what() << '\n';
    return 1;
}
