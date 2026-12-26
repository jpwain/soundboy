#include "audio.hpp"
#include "ids.h"

#include <commctrl.h>
#include <objbase.h>
#include <winternl.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <memory>
#include <sstream>
#include <string_view>

using namespace soundboy;

namespace {
constexpr int shortcut = 1;
constexpr wchar_t stoppedHelp[] =
    L"Select your mic and VB-CABLE. Start sends the mix to CABLE Output for any app using it. "
    L"Stopping or closing Soundboy ends mic forwarding.";
constexpr wchar_t shortcutHelp[] = L"Ctrl + Alt + F8 when running";

std::wstring label(const std::vector<Endpoint>& devices, const std::wstring& id) {
    for (const auto& d : devices) if (d.id == id) return d.name;
    return L"None";
}

std::wstring windowsVersion() {
    using GetVersion = LONG (WINAPI*)(PRTL_OSVERSIONINFOW);
    const auto fn = reinterpret_cast<GetVersion>(
        GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion"));
    RTL_OSVERSIONINFOW info{};
    info.dwOSVersionInfoSize = sizeof info;
    if (!fn || fn(&info) != 0) return L"Unknown";
    return std::to_wstring(info.dwMajorVersion) + L"." + std::to_wstring(info.dwMinorVersion)
        + L" build " + std::to_wstring(info.dwBuildNumber);
}

bool copyText(HWND owner, const std::wstring& text) {
    if (!OpenClipboard(owner)) return false;
    bool success = false;
    const auto size = (text.size() + 1) * sizeof(wchar_t);
    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, size);
    if (memory) {
        if (auto p = GlobalLock(memory)) {
            std::memcpy(p, text.c_str(), size);
            GlobalUnlock(memory);
            success = EmptyClipboard() && SetClipboardData(CF_UNICODETEXT, memory);
        }
        if (!success) GlobalFree(memory);
    }
    CloseClipboard();
    return success;
}

class Dialog {
    HWND window_{};
    Devices devices_;
    std::unique_ptr<Session> active_;
    std::wstring previous_, status_, help_;
    Phase shown_ = Phase::done;
    bool registered_ = false;
    unsigned copied_ = 0;
    const bool smoke_;

    void text(int id, const std::wstring& value) {
        SetDlgItemTextW(window_, id, value.c_str());
    }
    void status(const std::wstring& title, const std::wstring& details) {
        text(ID_STATE, status_ = title);
        text(ID_HELP, help_ = details);
    }
    LRESULT send(int id, UINT msg, WPARAM w = 0, LPARAM l = 0) const {
        return SendDlgItemMessageW(window_, id, msg, w, l);
    }
    unsigned gain(int id) const { return unsigned(send(id, TBM_GETPOS)); }

    void gains() {
        const auto m = gain(ID_MIC_GAIN), t = gain(ID_TEST_GAIN);
        text(ID_MIC_PERCENT, std::to_wstring(m) + L"%");
        text(ID_TEST_PERCENT, std::to_wstring(t) + L"%");
        if (active_) {
            active_->micGain = m;
            active_->testGain = t;
        }
    }

    const std::vector<Endpoint>& list(int id) const {
        return (id == ID_MIC || id == ID_RETURN) ? devices_.inputs : devices_.outputs;
    }
    Endpoint selected(int id) const {
        auto item = send(id, CB_GETCURSEL);
        if (item <= 0) return {};
        const auto index = size_t(send(id, CB_GETITEMDATA, item));
        return index < list(id).size() ? list(id)[index] : Endpoint{};
    }
    Route route() const {
        return {selected(ID_MIC), selected(ID_OUTPUT), selected(ID_RETURN), selected(ID_PHONES)};
    }
    void populate(int id, const std::wstring& preferred) {
        const bool cable = id == ID_OUTPUT || id == ID_RETURN;
        send(id, CB_RESETCONTENT);
        send(id, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Select device..."));
        int choice = 0;
        const auto& endpoints = list(id);
        for (size_t i = 0; i < endpoints.size(); ++i) {
            const auto& e = endpoints[i];
            if (cable != e.cable) continue;
            const auto row = send(id, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(e.name.c_str()));
            if (row < 0) continue;
            send(id, CB_SETITEMDATA, row, LPARAM(i));
            if (!preferred.empty() && e.id == preferred) choice = int(row);
            if (preferred.empty() && cable && (!choice || e.name.starts_with(L"CABLE Input (")
                    || e.name.starts_with(L"CABLE Output ("))) choice = int(row);
        }
        send(id, CB_SETCURSEL, choice);
    }
    void buttons() {
        const bool idle = !active_;
        const bool live = !idle && active_->phase == Phase::live && !active_->verify;
        const auto valid = [&](int id) { return send(id, CB_GETCURSEL) > 0; };
        const bool ready = valid(ID_MIC) && valid(ID_OUTPUT);
        for (int id : {ID_MIC, ID_OUTPUT, ID_RETURN, ID_PHONES, ID_REFRESH})
            EnableWindow(GetDlgItem(window_, id), idle);
        EnableWindow(GetDlgItem(window_, ID_START), idle && ready);
        EnableWindow(GetDlgItem(window_, ID_STOP), !idle);
        EnableWindow(GetDlgItem(window_, ID_TEST), live);
        EnableWindow(GetDlgItem(window_, ID_VERIFY),
                     live && valid(ID_PHONES) && valid(ID_RETURN));
    }
    void guidance() {
        if (send(ID_OUTPUT, CB_GETCOUNT) < 2)
            status(L"VB-CABLE not found", L"Install the VB-Audio Virtual Cable driver separately, "
                L"reboot and click Refresh. Check default playback and recording devices after setup.");
        else if (selected(ID_MIC).id.empty() || selected(ID_OUTPUT).id.empty())
            status(L"Stopped", L"Choose a physical microphone and VB-CABLE playback endpoint.");
        else if (selected(ID_OUTPUT).id == devices_.speakers)
            status(L"Check Windows playback", L"Your default playback is the cable. "
                L"Switch Windows playback to headphones before starting to avoid sending desktop audio.");
        else if (selected(ID_RETURN).id.empty() || selected(ID_PHONES).id.empty())
            status(L"Stopped", L"Choose a cable return and headphones to enable verification. "
                L"You can still run the mixer. Stop or exit ends forwarding.");
        else status(L"Stopped", stoppedHelp);
        buttons();
    }
    void refresh() {
        const auto old = route();
        try {
            devices_ = enumerate();
            populate(ID_MIC, old.mic.id.empty() ? devices_.mic : old.mic.id);
            populate(ID_OUTPUT, old.output.id);
            populate(ID_RETURN, old.cableReturn.id);
            populate(ID_PHONES, old.headphones.id.empty() ? devices_.speakers : old.headphones.id);
            text(ID_DEFAULTS, L"Default recording: " + label(devices_.inputs, devices_.mic));
            guidance();
        } catch (const std::wstring& error) {
            devices_ = {};
            for (int id : {ID_MIC, ID_OUTPUT, ID_RETURN, ID_PHONES}) populate(id, {});
            status(L"Device discovery failed", error);
            buttons();
        }
    }
    void releaseKey() {
        if (registered_) UnregisterHotKey(window_, shortcut);
        registered_ = false;
        text(ID_HOTKEY, shortcutHelp);
    }
    void stop() {
        releaseKey();
        if (active_) {
            active_->stop();
            previous_ = active_->diagnostics();
            active_.reset();
        }
        send(ID_MIC_METER, PBM_SETPOS);
        send(ID_MIX_METER, PBM_SETPOS);
        shown_ = Phase::done;
        status(L"Stopped", stoppedHelp);
        buttons();
    }
    void start(bool verify) {
        if (verify) {
            if (!active_ || active_->phase != Phase::live) return;
            stop();
        } else if (active_) return;
        auto selection = route();
        if (selection.output.id == devices_.speakers && !selection.output.id.empty()) {
            status(L"Check Windows playback", L"Change default playback to headphones and click Refresh. "
                L"Otherwise game and desktop audio could be routed to your microphone.");
            return;
        }
        try {
            active_ = std::make_unique<Session>(std::move(selection), verify,
                                               gain(ID_MIC_GAIN), gain(ID_TEST_GAIN));
            shown_ = Phase::opening;
            status(L"Opening audio devices...", L"Press Stop or Esc to cancel.");
        } catch (const std::wstring& reason) {
            status(L"Cannot start", reason);
        } catch (...) {
            status(L"Cannot start", L"Could not create the audio worker.");
        }
        buttons();
    }
    void meter(int id, unsigned current) {
        const int old = int(send(id, PBM_GETPOS));
        const int next = std::max(int(current), old - 6);
        if (old != next) send(id, PBM_SETPOS, next);
    }
    void tick() {
        if (copied_ && --copied_ == 0) text(ID_COPY, L"&Copy diagnostics");
        if (!active_) return;
        const auto phase = active_->phase.load();
        if (phase == Phase::failed || phase == Phase::done) {
            const auto reason = active_->failure;
            stop();
            if (phase == Phase::failed) status(L"Stopped - audio error", reason);
            else status(L"Playback complete - stopped",
                        L"Recording discarded. Click Start to resume mic forwarding.");
            return;
        }
        if (shown_ != phase) {
            shown_ = phase;
            if (phase == Phase::live) {
                registered_ = RegisterHotKey(window_, shortcut, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, VK_F8);
                text(ID_HOTKEY, registered_ ? L"Ctrl + Alt + F8: test sound" : L"Shortcut busy. Use Play test sound.");
                status(L"Running - mic forwarding", L"Any app using this cable can hear the mix. "
                    L"Stop or Esc ends forwarding. Verification records the cable in memory, "
                    L"then stops the mixer before playing it back.");
            } else if (phase == Phase::recording) {
                text(ID_HELP, help_ = L"Speak now. Soundboy adds a test sound automatically. "
                    L"The five-second recording stays in memory.");
            } else if (phase == Phase::playback) {
                text(ID_HELP, help_ = L"Mic forwarding stopped. Listening through the selected headphones.");
            }
            buttons();
        }
        if (phase == Phase::recording || phase == Phase::playback) {
            const auto seconds = std::min(5u, 1 + active_->stats.milliseconds.load() / 1000);
            const auto msg = (phase == Phase::recording ? L"Recording  " : L"Playing back  ")
                + std::to_wstring(seconds) + L" / 5 s";
            if (msg != status_) text(ID_STATE, status_ = msg);
        }
        meter(ID_MIC_METER, active_->stats.micPeak);
        meter(ID_MIX_METER, active_->stats.mixPeak);
    }

    void diagnostics() {
        std::wostringstream out;
        out << L"Soundboy " << SOUNDBOY_VERSION << L" (" << SOUNDBOY_COMMIT
            << L")\r\nWindows: " << windowsVersion() << L"\r\n" << status_ << L"\r\n" << help_
            << L"\r\nDefault recording: " << label(devices_.inputs, devices_.mic)
            << L"\r\nCommunications: " << label(devices_.inputs, devices_.communications)
            << L"\r\nDefault playback: " << label(devices_.outputs, devices_.speakers)
            << L"\r\nHotkey registered: " << (registered_ ? L"yes" : L"no") << L"\r\n";
        if (active_) out << active_->diagnostics();
        else if (!previous_.empty()) out << L"Last session\r\n" << previous_;
        for (const auto& e : devices_.inputs) out << L"Input: " << e.name << L"\r\n";
        for (const auto& e : devices_.outputs) out << L"Output: " << e.name << L"\r\n";
        text(ID_COPY, copyText(window_, out.str()) ? L"Copied" : L"Clipboard busy");
        copied_ = 40;
    }

public:
    explicit Dialog(bool smoke) : smoke_(smoke) {}

    INT_PTR handle(HWND window, UINT msg, WPARAM w, LPARAM) {
        switch (msg) {
        case WM_INITDIALOG:
            window_ = window;
            send(ID_MIC_GAIN, TBM_SETPOS, TRUE, 80);
            send(ID_TEST_GAIN, TBM_SETPOS, TRUE, 50);
            gains();
            if (smoke_) {
                // Exercise native controls and routing without accessing a real device.
                bool ok = gain(ID_MIC_GAIN) == 80 && gain(ID_TEST_GAIN) == 50;
                for (int id = ID_MIC; id <= ID_DEFAULTS; ++id) ok &= GetDlgItem(window, id) != nullptr;
                guidance();
                ok &= !IsWindowEnabled(GetDlgItem(window, ID_START));
                devices_.inputs = {{L"mic", L"Microphone", {}, false}, {L"return", L"CABLE Output", {}, true}};
                devices_.outputs = {{L"out", L"CABLE Input", {}, true}, {L"phones", L"Headphones", {}, false}};
                populate(ID_MIC, L"mic");
                populate(ID_OUTPUT, {});
                populate(ID_RETURN, {});
                populate(ID_PHONES, L"phones");
                guidance();
                const auto r = route();
                ok &= r.mic.id == L"mic" && r.output.id == L"out" &&
                      r.cableReturn.id == L"return" && r.headphones.id == L"phones";
                ok &= IsWindowEnabled(GetDlgItem(window, ID_START)) &&
                      !IsWindowEnabled(GetDlgItem(window, ID_TEST)) &&
                      !IsWindowEnabled(GetDlgItem(window, ID_VERIFY));
                EndDialog(window, ok ? 0 : 2);
                return TRUE;
            }
            refresh();
            SetTimer(window, 1, 50, nullptr);
            return TRUE;
        case WM_COMMAND:
            switch (LOWORD(w)) {
            case ID_MIC: case ID_OUTPUT: case ID_RETURN: case ID_PHONES:
                if (HIWORD(w) == CBN_SELCHANGE) guidance();
                break;
            case ID_REFRESH: refresh(); break;
            case ID_START: start(false); break;
            case ID_STOP: case IDCANCEL: stop(); break;
            case ID_TEST: if (active_) active_->trigger(); break;
            case ID_VERIFY: start(true); break;
            case ID_COPY: diagnostics(); break;
            default: return FALSE;
            }
            return TRUE;
        case WM_TIMER: tick(); return TRUE;
        case WM_HSCROLL: gains(); return TRUE;
        case WM_HOTKEY:
            if (w == shortcut && registered_ && active_) active_->trigger();
            return TRUE;
        case WM_POWERBROADCAST:
            if (w == PBT_APMSUSPEND) stop();
            return TRUE;
        case WM_CLOSE:
            KillTimer(window, 1);
            stop();
            EndDialog(window, 0);
            return TRUE;
        }
        return FALSE;
    }
};

INT_PTR CALLBACK dispatch(HWND window, UINT msg, WPARAM w, LPARAM l) {
    if (msg == WM_INITDIALOG) SetWindowLongPtrW(window, DWLP_USER, l);
    auto* dialog = reinterpret_cast<Dialog*>(GetWindowLongPtrW(window, DWLP_USER));
    return dialog ? dialog->handle(window, msg, w, l) : FALSE;
}
} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, LPWSTR args, int) {
    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) return 1;
    INITCOMMONCONTROLSEX common{sizeof(common), ICC_BAR_CLASSES | ICC_PROGRESS_CLASS};
    if (!InitCommonControlsEx(&common)) {
        CoUninitialize();
        return 1;
    }
    Dialog app(std::wstring_view(args) == L"--smoke-test");
    const auto result = DialogBoxParamW(instance, MAKEINTRESOURCEW(IDD_MAIN), nullptr,
                                        dispatch, reinterpret_cast<LPARAM>(&app));
    CoUninitialize();
    return int(result);
}
