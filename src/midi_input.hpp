#pragma once

#include "midi.hpp"
#include <windows.h>
#include <mmsystem.h>

namespace soundboy {

// WinMM posts short packets directly to the owner's message queue. All handle
// operations and message dispatch happen on that thread, outside audio servicing.
class MidiInput {
    HMIDIIN handle_{};
    HWND owner_{};
    std::optional<MidiPort> selected_;
    std::wstring status_ = L"Off";
    uint64_t errors_ = 0, backlog_ = 0;
    void fail(const wchar_t* operation, MMRESULT error);
public:
    MidiInput() = default;
    MidiInput(const MidiInput&) = delete;
    MidiInput& operator=(const MidiInput&) = delete;
    ~MidiInput() { close(); }
    static std::vector<MidiPort> enumerate();
    void open(HWND window, const MidiPort& port);
    void close();
    bool checkConnected();
    bool connected() const { return handle_ != nullptr; }
    const std::wstring& status() const { return status_; }
    std::optional<MidiMessage> receive(UINT msg, WPARAM source, LPARAM data);
    std::wstring diagnostics() const;
};
} // namespace soundboy
