#include "midi_input.hpp"

#include <sstream>

namespace soundboy {
namespace {
std::wstring portName(UINT index) {
    MIDIINCAPSW caps{};
    if (midiInGetDevCapsW(index, &caps, sizeof(caps)) != MMSYSERR_NOERROR) return {};
    return caps.szPname;
}
}

std::vector<MidiPort> MidiInput::enumerate() {
    std::vector<MidiPort> result;
    const auto count = midiInGetNumDevs();
    for (UINT i = 0; i < count; ++i) {
        auto name = portName(i);
        if (!name.empty()) result.push_back({i, name});
    }
    return result;
}

void MidiInput::close() {
    status_ = L"Off";
    if (!handle_) return;
    auto old = handle_;
    handle_ = nullptr;
    midiInStop(old);
    midiInReset(old);
    midiInClose(old);
    // A new port may be given the same handle. Retire messages from the previous open.
    MSG msg{};
    while (PeekMessageW(&msg, owner_, MM_MIM_OPEN, MM_MIM_LONGERROR, PM_REMOVE)) {}
    while (PeekMessageW(&msg, owner_, MM_MIM_MOREDATA, MM_MIM_MOREDATA, PM_REMOVE)) {}
    owner_ = nullptr;
}

void MidiInput::fail(const wchar_t* operation, MMRESULT error) {
    close();
    ++errors_;
    wchar_t description[MAXERRORLENGTH]{};
    midiInGetErrorTextW(error, description, MAXERRORLENGTH);
    status_ = error == MMSYSERR_ALLOCATED ? L"Port busy. Close other MIDI apps and rescan."
        : std::wstring(operation) + L" (" + std::to_wstring(error) + L") " + description;
}

void MidiInput::open(HWND window, const MidiPort& port) {
    close();
    selected_ = port;
    errors_ = backlog_ = 0;
    if (portName(port.index) != port.name) {
        status_ = L"Device list changed. Rescan MIDI.";
        return;
    }
    HMIDIIN next{};
    auto result = midiInOpen(&next, port.index, reinterpret_cast<DWORD_PTR>(window),
                             0, CALLBACK_WINDOW | MIDI_IO_STATUS);
    if (result != MMSYSERR_NOERROR) return fail(L"Open failed", result);
    handle_ = next;
    owner_ = window;
    result = midiInStart(handle_);
    if (result != MMSYSERR_NOERROR) return fail(L"Start failed", result);
    status_ = L"Listening";
}

bool MidiInput::checkConnected() {
    if (!handle_ || portName(selected_->index) == selected_->name) return true;
    close();
    status_ = L"Port changed or disconnected. Rescan MIDI.";
    return false;
}

std::optional<MidiMessage> MidiInput::receive(UINT msg, WPARAM source, LPARAM data) {
    if (!handle_ || reinterpret_cast<HMIDIIN>(source) != handle_) return {};
    if (msg == MM_MIM_CLOSE) {
        handle_ = nullptr;
        status_ = L"Disconnected. Rescan MIDI.";
        return {};
    }
    if (msg == MM_MIM_ERROR || msg == MM_MIM_LONGERROR) {
        ++errors_;
        status_ = L"MIDI input error. Check USB or rescan MIDI.";
        return {};
    }
    if (msg != MM_MIM_DATA && msg != MM_MIM_MOREDATA) return {};
    if (msg == MM_MIM_MOREDATA) ++backlog_;
    auto message = decodeMidi(uint32_t(data));
    if (message) status_ = L"Listening";
    return message;
}

std::wstring MidiInput::diagnostics() const {
    std::wostringstream out;
    out << L"MIDI status: " << status_ << L"\r\n";
    if (selected_) out << L"Last MIDI port: " << selected_->index << L" " << selected_->name << L"\r\n";
    out << L"MIDI errors / backlog messages: " << errors_ << L" / " << backlog_ << L"\r\n";
    return out.str();
}
} // namespace soundboy
