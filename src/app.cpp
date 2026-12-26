#include "audio.hpp"
#include "ids.h"
#include "clip.hpp"
#include "mixer.hpp"
#include "midi_input.hpp"

#include <commdlg.h>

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
struct Shortcut {
    const wchar_t* name;
    UINT modifiers, key;
};
constexpr Shortcut keys[] = {
    {L"F8", 0, VK_F8}, {L"Alt + S", MOD_ALT, 'S'}, {L"F4", 0, VK_F4},
    {L"Num 0", 0, VK_NUMPAD0}, {L"Ctrl + Alt + F8", MOD_CONTROL | MOD_ALT, VK_F8},
    {L"Key off", 0, 0}
};

Clip builtIn(int id) {
    auto resource = FindResourceW(nullptr, MAKEINTRESOURCEW(id), RT_RCDATA);
    auto handle = resource ? LoadResource(nullptr, resource) : nullptr;
    auto bytes = handle ? static_cast<const std::byte*>(LockResource(handle)) : nullptr;
    if (!bytes) throw std::runtime_error("Missing built-in sound.");
    return decodeWav({bytes, SizeofResource(nullptr, resource)});
}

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
    std::shared_ptr<const Clip> sound_;
    int soundId_ = ID_COW;
    uint64_t lastLimited_ = 0;
    unsigned warningTicks_ = 0;
    std::unique_ptr<Session> active_;
    std::wstring previous_, status_, help_;
    Phase shown_ = Phase::done;
    MonitorState shownMonitor_ = MonitorState::off;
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
    const Shortcut& key() const {
        const auto index = size_t(send(ID_SHORTCUT, CB_GETCURSEL));
        return keys[index < std::size(keys) ? index : 0];
    }
    std::vector<MidiPort> ports_;
    MidiInput midi_;
    MidiHistory history_;
    TriggerCounts counts_;
    std::wstring shortcutState_ = L"Not armed";
    bool midiDirty_ = true, triggerDirty_ = true;
    bool autoSelect_ = true;
    unsigned flashTicks_ = 0, healthTicks_ = 0;
    uint64_t rendered_ = 0;

    void showMidi() {
        midiDirty_ = false;
        std::wstring state = midi_.status();
        if (ports_.empty()) state = L"No MIDI inputs. Connect USB and rescan.";
        text(ID_MIDI_STATUS, state);
        text(ID_MIDI_COUNT, L"Events  " + std::to_wstring(history_.count)
            + L"       Pad hits  " + std::to_wstring(history_.hits));
        text(ID_MIDI_LAST, history_.lastHit ? L"Last hit    " + history_.lastHit->text()
                                          : L"Last hit    --");
        send(ID_VELOCITY, PBM_SETPOS, history_.lastHit ? history_.lastHit->value : 0);
        send(ID_MIDI_ACTIVITY, PBM_SETPOS, flashTicks_ ? 100 : 0);
        text(ID_MIDI_HISTORY, history_.log());
        if (!midi_.connected())
            text(ID_MIDI_HINT, L"Select your MIDI input. Choose Off to release the port for other apps.");
        else if (history_.count && history_.newest().modeHint())
            text(ID_MIDI_HINT, L"CC or program received. For note triggers, put the LPD8 in PAD mode.");
        else if (!active_ || active_->phase != Phase::live)
            text(ID_MIDI_HINT, L"Monitor only. Strike any pad to test MIDI. Click Start for sound.");
        else
            text(ID_MIDI_HINT, L"Live. Any Note On plays the selected sound. Releases and knobs are ignored.");
    }
    void clearMidi() {
        history_ = {};
        flashTicks_ = 0;
        showMidi();
    }
    void selectPort() {
        midi_.close();
        const auto row = send(ID_MIDI_PORT, CB_GETCURSEL);
        if (row > 0 && size_t(row) <= ports_.size()) midi_.open(window_, ports_[size_t(row) - 1]);
        clearMidi();
    }
    void scanMidi() {
        const auto row = send(ID_MIDI_PORT, CB_GETCURSEL);
        const std::wstring prior = row > 0 && size_t(row) <= ports_.size()
            ? ports_[size_t(row) - 1].name : L"";
        midi_.close();
        ports_ = MidiInput::enumerate();
        send(ID_MIDI_PORT, CB_RESETCONTENT);
        send(ID_MIDI_PORT, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Off"));
        int choice = autoSelect_ ? findLpd8(ports_) + 1 : 0;
        int matches = 0;
        for (size_t i = 0; i < ports_.size(); ++i) {
            const auto& p = ports_[i];
            const auto name = std::to_wstring(p.index) + L"   " + p.name;
            send(ID_MIDI_PORT, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(name.c_str()));
            if (p.name == prior) {
                ++matches;
                choice = int(i + 1);
            }
        }
        if (matches > 1) choice = 0;
        send(ID_MIDI_PORT, CB_SETCURSEL, choice);
        selectPort();
    }
    void showTriggers() {
        triggerDirty_ = false;
        text(ID_TRIGGER_STATS, counts_.summary());
        text(ID_TRIGGER_LAST, counts_.last.empty() ? L"Last trigger    --" : L"Last trigger    " + counts_.last);
        const bool running = active_ && active_->phase == Phase::live;
        text(ID_RENDERED, L"Mixer starts    " + std::to_wstring(rendered_) + L"\r\n"
            + (running || shortcutState_ == L"Not armed" ? L"" : L"Last session: ") + shortcutState_);
    }
    void onTrigger(Source source, const MidiMessage* message = nullptr) {
        const bool live = active_ && !active_->verify && active_->phase == Phase::live;
        if (counts_.receive(source, live, message)) {
            active_->trigger();
            triggerDirty_ = true;
        }
    }
    void onMidi(const MidiMessage& message) {
        history_.add(message);
        flashTicks_ = 6;
        midiDirty_ = true;
        onTrigger(Source::midi, &message);
    }
    void monitorTick() {
        if (++healthTicks_ >= 20) {
            healthTicks_ = 0;
            if (!midi_.checkConnected()) midiDirty_ = true;
        }
        if (flashTicks_ && !--flashTicks_) send(ID_MIDI_ACTIVITY, PBM_SETPOS, 0);
        if (midiDirty_) showMidi();
        if (active_ && !active_->verify && rendered_ != active_->stats.triggers.load()) {
            rendered_ = active_->stats.triggers.load();
            triggerDirty_ = true;
        }
        if (triggerDirty_) showTriggers();
    }
    std::wstring triggerDiagnostics() const {
        return L"Live trigger inputs: " + counts_.summary() + L"\r\nLast source: "
             + (counts_.last.empty() ? L"--" : counts_.last)
             + L"\r\nShortcut result: " + shortcutState_ + L"\r\n";
    }

    void chooseSound(int id) {
        const bool custom = id == ID_LOAD;
        if (active_) return;
        try {
            std::wstring label = id == ID_COW ? L"Gaming cow (3.5 s)" : L"Mic check (3.2 s)";
            std::filesystem::path path;
            if (custom) {
                std::array<wchar_t, 32768> name{};
                OPENFILENAMEW file{};
                file.lStructSize = sizeof(file);
                file.hwndOwner = window_;
                file.lpstrFilter = L"WAV audio (*.wav)\0*.wav\0\0";
                file.lpstrFile = name.data();
                file.nMaxFile = DWORD(name.size());
                file.lpstrTitle = L"Choose a test sound (first 10 seconds)";
                file.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR |
                             OFN_EXPLORER | OFN_DONTADDTORECENT;
                if (!GetOpenFileNameW(&file)) {
                    if (CommDlgExtendedError()) throw std::runtime_error("Cannot open the file picker.");
                    return;
                }
                path = name.data();
                label = path.filename().wstring();
            }
            auto next = std::make_shared<Clip>(custom ? loadWav(path) : builtIn(id == ID_COW ? IDR_COW : IDR_CHECK));
            if (next->truncated) label = L"First 10 s  |  " + label;
            sound_ = std::move(next);
            soundId_ = id;
            text(ID_SOUND, label);
            guidance();
        } catch (const std::exception& e) {
            std::string message = e.what();
            status(L"Could not load sound", std::wstring(message.begin(), message.end())
                   + (sound_ ? L" Previous sound kept." : L" Choose another WAV."));
        }
    }

    int gain(int id) const {
        if (id == ID_MIC_GAIN && IsDlgButtonChecked(window_, ID_MUTE) == BST_CHECKED)
            return muteDb;
        return int(send(id, TBM_GETPOS)) + muteDb;
    }
    static std::wstring gainLabel(int db) {
        if (db == muteDb) return L"Muted";
        return (db > 0 ? L"+" : L"") + std::to_wstring(db) + L" dB";
    }
    bool monitorChecked() const {
        return IsDlgButtonChecked(window_, ID_MONITOR) == BST_CHECKED;
    }
    void monitorControls() {
        const bool verify = active_ && active_->verify;
        const bool available = !verify && (active_ ? active_->route.hasMonitor() : route().hasMonitor());
        EnableWindow(GetDlgItem(window_, ID_MONITOR), available);
        EnableWindow(GetDlgItem(window_, ID_MONITOR_GAIN), available && monitorChecked());
        shownMonitor_ = active_ ? active_->monitorState.load() : MonitorState::off;
        const wchar_t* state = L"Off";
        if (verify) state = L"Paused for cable verification";
        else if (!available) state = L"Choose headphones to monitor effects";
        else if (monitorChecked()) {
            switch (shownMonitor_) {
            case MonitorState::off: state = L"Ready on Start"; break;
            case MonitorState::opening: state = L"Opening headphones..."; break;
            case MonitorState::ready: state = L"Live effects only"; break;
            case MonitorState::failed: state = L"Unavailable. Toggle off and on to retry."; break;
            }
        }
        text(ID_MONITOR_STATUS, state);
        if (shownMonitor_ != MonitorState::ready) {
            send(ID_MONITOR_METER, PBM_SETPOS);
            text(ID_MONITOR_PEAK, L"-- dBFS");
            if (active_) active_->stats.monitor.recent = 0;
        }
    }
    void liveStatus() {
        if (gain(ID_MIC_GAIN) == muteDb)
            status(L"Running - mic muted", L"Only the test sound goes to the cable. "
                   L"The input meter still shows your mic. Other apps using the physical mic can hear you.");
        else
            status(L"Running - mic forwarding", L"Any app using this cable can hear the mix. "
                   L"Stop or Esc ends forwarding. Test with headphones at low volume.");
    }
    void gains() {
        const auto m = gain(ID_MIC_GAIN), t = gain(ID_TEST_GAIN);
        text(ID_MIC_DB, gainLabel(m));
        text(ID_TEST_DB, gainLabel(t));
        text(ID_MONITOR_DB, gainLabel(gain(ID_MONITOR_GAIN)));
        EnableWindow(GetDlgItem(window_, ID_MIC_GAIN), !IsDlgButtonChecked(window_, ID_MUTE));
        if (active_) {
            active_->micGain = m;
            active_->testGain = t;
            active_->monitorGain = gain(ID_MONITOR_GAIN);
            if (shown_ == Phase::live) liveStatus();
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
        monitorControls();
        const bool idle = !active_;
        const bool live = !idle && active_->phase == Phase::live && !active_->verify;
        const auto valid = [&](int id) { return send(id, CB_GETCURSEL) > 0; };
        const bool ready = valid(ID_MIC) && valid(ID_OUTPUT) && sound_;
        for (int id : {ID_MIC, ID_OUTPUT, ID_RETURN, ID_PHONES, ID_REFRESH, ID_LOAD, ID_SHORTCUT})
            EnableWindow(GetDlgItem(window_, id), idle);
        EnableWindow(GetDlgItem(window_, ID_COW), idle && soundId_ != ID_COW);
        EnableWindow(GetDlgItem(window_, ID_CHECK), idle && soundId_ != ID_CHECK);
        EnableWindow(GetDlgItem(window_, ID_START), idle && ready);
        EnableWindow(GetDlgItem(window_, ID_STOP), !idle);
        EnableWindow(GetDlgItem(window_, ID_TEST), live);
        EnableWindow(GetDlgItem(window_, ID_VERIFY),
                     live && valid(ID_PHONES) && valid(ID_RETURN));
    }
    void guidance() {
        if (!sound_)
            status(L"Test sound unavailable", L"Load a WAV to begin.");
        else if (send(ID_OUTPUT, CB_GETCOUNT) < 2)
            status(L"VB-CABLE not found", L"Install the VB-Audio Virtual Cable driver separately, "
                L"reboot and click Refresh. Check default playback and recording devices after setup.");
        else if (selected(ID_MIC).id.empty() || selected(ID_OUTPUT).id.empty())
            status(L"Stopped", L"Choose a physical microphone and VB-CABLE playback endpoint.");
        else if (selected(ID_OUTPUT).id == devices_.speakers)
            status(L"Check Windows playback", L"Your default playback is the cable. "
                L"Switch Windows playback to headphones before starting to avoid sending desktop audio.");
        else if (selected(ID_RETURN).id.empty() || selected(ID_PHONES).id.empty())
            status(L"Stopped", L"Choose a cable return and headphones to enable verification. "
                L"Live monitoring only needs headphones. Stop or exit ends forwarding.");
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
        text(ID_HOTKEY, L"Shortcut");
    }
    void stop() {
        releaseKey();
        if (active_) {
            active_->stop();
            if (!active_->verify) {
                rendered_ = active_->stats.triggers.load();
                showTriggers();
            }
            previous_ = active_->diagnostics();
            active_.reset();
        }
        send(ID_MIC_METER, PBM_SETPOS);
        send(ID_MIX_METER, PBM_SETPOS);
        text(ID_MIC_PEAK, L"-- dBFS");
        text(ID_MIX_PEAK, L"-- dBFS");
        text(ID_WARN, L"");
        lastLimited_ = warningTicks_ = 0;
        shown_ = Phase::done;
        midiDirty_ = true;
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
                                               gain(ID_MIC_GAIN), gain(ID_TEST_GAIN), sound_);
            if (!verify) {
                active_->monitorGain = gain(ID_MONITOR_GAIN);
                active_->setMonitoring(monitorChecked());
                counts_ = {};
                rendered_ = 0;
                shortcutState_ = L"Not armed";
                showTriggers();
            }
            shown_ = Phase::opening;
            status(L"Opening audio devices...", L"Press Stop or Esc to cancel.");
        } catch (const std::wstring& reason) {
            status(L"Cannot start", reason);
        } catch (...) {
            status(L"Cannot start", L"Could not create the audio worker.");
        }
        buttons();
    }
    void meter(int id, int labelId, PeakMeter& level) {
        const int old = int(send(id, PBM_GETPOS));
        const int db = peakDb(level.recent.exchange(0));
        const int next = std::max(std::clamp(60 + db, 0, 60), old - 2);
        if (old == next) return;
        send(id, PBM_SETPOS, next);
        text(labelId, next ? std::to_wstring(next - 60) + L" dBFS" : L"-- dBFS");
    }
    void tick() {
        if (copied_ && --copied_ == 0) text(ID_COPY, L"&Copy diagnostics");
        monitorTick();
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
            midiDirty_ = true;
            if (phase == Phase::live) {
                const auto& k = key();
                registered_ = k.key && RegisterHotKey(window_, shortcut, k.modifiers | MOD_NOREPEAT, k.key);
                const auto code = registered_ || !k.key ? 0 : GetLastError();
                shortcutState_ = !k.key ? L"Keyboard shortcut disabled" : registered_ ?
                    std::wstring(k.name) + L" registered" :
                    std::wstring(k.name) + L" failed (Windows " + std::to_wstring(code) + L")";
                triggerDirty_ = true;
                text(ID_HOTKEY, !k.key ? L"Shortcut off" : registered_ ? L"Shortcut on" : L"Key busy");
                liveStatus();
            } else if (phase == Phase::recording) {
                text(ID_HELP, help_ = L"Soundboy adds the selected sound automatically after one second. "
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
        auto& stats = active_->stats;
        meter(ID_MIC_METER, ID_MIC_PEAK, stats.mic);
        meter(ID_MIX_METER, ID_MIX_PEAK, stats.mix);
        if (shownMonitor_ != active_->monitorState) monitorControls();
        if (shownMonitor_ == MonitorState::ready)
            meter(ID_MONITOR_METER, ID_MONITOR_PEAK, stats.monitor);
        if (const auto limited = stats.limited.load(); limited > lastLimited_) {
            lastLimited_ = limited;
            warningTicks_ = 40;
            text(ID_WARN, L"Peak limited - lower gain");
        } else if (warningTicks_ && !--warningTicks_) text(ID_WARN, L"");
    }

    void diagnostics() {
        std::wostringstream out;
        out << L"Soundboy " << SOUNDBOY_VERSION << L" (" << SOUNDBOY_COMMIT
            << L")\r\nWindows: " << windowsVersion() << L"\r\n" << status_ << L"\r\n" << help_
            << L"\r\nDefault recording: " << label(devices_.inputs, devices_.mic)
            << L"\r\nCommunications: " << label(devices_.inputs, devices_.communications)
            << L"\r\nDefault playback: " << label(devices_.outputs, devices_.speakers)
            << L"\r\nMonitor effects checked: " << (monitorChecked() ? L"yes" : L"no")
            << L"\r\nSelected sound: " << (soundId_ == ID_COW ? L"Gaming cow" :
                                                 soundId_ == ID_CHECK ? L"Mic check" : L"Custom WAV")
            << L"\r\nShortcut: " << key().name
            << L"\r\nHotkey registered: " << (registered_ ? L"yes" : L"no") << L"\r\n";
        out << triggerDiagnostics() << midi_.diagnostics()
            << L"MIDI events / note hits: " << history_.count << L" / " << history_.hits << L"\r\n";
        for (const auto& p : ports_) out << L"MIDI input " << p.index << L": " << p.name << L"\r\n";
        if (history_.count) out << L"Recent MIDI events (newest first)\r\n" << history_.log();
        if (active_) out << active_->diagnostics();
        else if (!previous_.empty()) out << L"Last session\r\n" << previous_;
        for (const auto& e : devices_.inputs) out << L"Input: " << e.name << L"\r\n";
        for (const auto& e : devices_.outputs) out << L"Output: " << e.name << L"\r\n";
        text(ID_COPY, copyText(window_, out.str()) ? L"Copied" : L"Clipboard busy");
        copied_ = 40;
    }

public:
    explicit Dialog(bool smoke) : smoke_(smoke) {}

    INT_PTR handle(HWND window, UINT msg, WPARAM w, LPARAM l) {
        switch (msg) {
        case WM_INITDIALOG:
            window_ = window;
            send(ID_VELOCITY, PBM_SETRANGE32, 0, 127);
            showTriggers();
            send(ID_MIC_GAIN, TBM_SETRANGEMAX, TRUE, 24 - muteDb);
            send(ID_TEST_GAIN, TBM_SETRANGEMAX, TRUE, 12 - muteDb);
            send(ID_MONITOR_GAIN, TBM_SETRANGEMAX, TRUE, -muteDb);
            send(ID_MIC_GAIN, TBM_SETPOS, TRUE, -muteDb);
            send(ID_TEST_GAIN, TBM_SETPOS, TRUE, -6 - muteDb);
            send(ID_MONITOR_GAIN, TBM_SETPOS, TRUE, -12 - muteDb);
            CheckDlgButton(window, ID_MONITOR, BST_CHECKED);
            send(ID_MIC_METER, PBM_SETRANGE32, 0, 60);
            send(ID_MIX_METER, PBM_SETRANGE32, 0, 60);
            send(ID_MONITOR_METER, PBM_SETRANGE32, 0, 60);
            for (const auto& k : keys)
                send(ID_SHORTCUT, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(k.name));
            send(ID_SHORTCUT, CB_SETCURSEL, 0);
            chooseSound(ID_COW);
            gains();
            if (smoke_) {
                // Exercise native controls and routing without accessing a real device.
                bool ok = gain(ID_MIC_GAIN) == 0 && gain(ID_TEST_GAIN) == -6;
                ok &= sound_ && sound_->samples.size() == 84000 && key().key == VK_F8;
                chooseSound(ID_CHECK);
                ok &= sound_ && sound_->samples.size() == 76800 && soundId_ == ID_CHECK;
                send(ID_SHORTCUT, CB_SETCURSEL, 1);
                ok &= key().key == 'S' && key().modifiers == MOD_ALT;
                CheckDlgButton(window, ID_MUTE, BST_CHECKED);
                ok &= gain(ID_MIC_GAIN) == muteDb && gain(ID_TEST_GAIN) == -6;
                CheckDlgButton(window, ID_MUTE, BST_UNCHECKED);
                send(ID_MIC_GAIN, TBM_SETPOS, TRUE, 24 - muteDb);
                ok &= gain(ID_MIC_GAIN) == 24;
                for (int id = ID_MIC; id <= ID_MONITOR_STATUS; ++id) ok &= GetDlgItem(window, id) != nullptr;
                guidance();
                ok &= !IsWindowEnabled(GetDlgItem(window, ID_START));
                ok &= monitorChecked() && gain(ID_MONITOR_GAIN) == -12;
                ok &= !IsWindowEnabled(GetDlgItem(window, ID_MONITOR_GAIN));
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
                ok &= r.hasMonitor() && IsWindowEnabled(GetDlgItem(window, ID_MONITOR_GAIN));
                auto unsafe = r;
                unsafe.headphones = r.output;
                ok &= !unsafe.hasMonitor();
                unsafe.headphones = {L"other", L"CABLE B", {}, true};
                ok &= !unsafe.hasMonitor();
                send(ID_MONITOR_GAIN, TBM_SETPOS, TRUE, 0);
                ok &= gain(ID_MONITOR_GAIN) == muteDb && gain(ID_TEST_GAIN) == -6;
                send(ID_MONITOR, BM_CLICK);
                ok &= !monitorChecked() && !IsWindowEnabled(GetDlgItem(window, ID_MONITOR_GAIN));
                ok &= IsWindowEnabled(GetDlgItem(window, ID_START)) &&
                      !IsWindowEnabled(GetDlgItem(window, ID_TEST)) &&
                      !IsWindowEnabled(GetDlgItem(window, ID_VERIFY));
                // Exercise the visible MIDI monitor while stopped, before any mic is opened.
                onMidi(*decodeMidi(0x642499));
                onMidi(*decodeMidi(0x002499));
                monitorTick();
                ok &= history_.count == 2 && history_.hits == 1 && counts_.midi == 0;
                ok &= send(ID_VELOCITY, PBM_GETPOS) == 100 && send(ID_MIDI_ACTIVITY, PBM_GETPOS) == 100;
                wchar_t lines[512]{};
                GetDlgItemTextW(window, ID_MIDI_HISTORY, lines, int(std::size(lines)));
                const std::wstring_view log(lines);
                ok &= log.find(L"Note Off") < log.find(L"Note On") && log.find(L"Vel 100") != log.npos;
                clearMidi();
                ok &= !history_.count && send(ID_VELOCITY, PBM_GETPOS) == 0;
                EndDialog(window, ok ? 0 : 2);
                return TRUE;
            }
            scanMidi();
            refresh();
            SetTimer(window, 1, 50, nullptr);
            return TRUE;
        case WM_COMMAND:
            switch (LOWORD(w)) {
            case ID_MIC: case ID_OUTPUT: case ID_RETURN: case ID_PHONES:
                if (HIWORD(w) == CBN_SELCHANGE) guidance();
                break;
            case ID_MIDI_PORT:
                if (HIWORD(w) == CBN_SELCHANGE) {
                    autoSelect_ = false;
                    selectPort();
                }
                break;
            case ID_SCAN: scanMidi(); break;
            case ID_MIDI_CLEAR: clearMidi(); break;
            case ID_MONITOR:
                if (active_ && !active_->verify) active_->setMonitoring(monitorChecked());
                monitorControls();
                break;
            case ID_MUTE: gains(); break;
            case ID_LOAD: case ID_COW: case ID_CHECK: chooseSound(LOWORD(w)); break;
            case ID_REFRESH: refresh(); break;
            case ID_START: start(false); break;
            case ID_STOP: case IDCANCEL: stop(); break;
            case ID_TEST: onTrigger(Source::button); break;
            case ID_VERIFY: start(true); break;
            case ID_COPY: diagnostics(); break;
            default: return FALSE;
            }
            return TRUE;
        case WM_TIMER: tick(); return TRUE;
        case WM_HSCROLL: gains(); return TRUE;
        case WM_HOTKEY:
            if (w == shortcut && registered_) onTrigger(Source::shortcut);
            return TRUE;
        case MM_MIM_DATA: case MM_MIM_MOREDATA: case MM_MIM_CLOSE:
        case MM_MIM_ERROR: case MM_MIM_LONGERROR:
            if (auto message = midi_.receive(msg, w, l)) onMidi(*message);
            else if (msg != MM_MIM_DATA && msg != MM_MIM_MOREDATA) midiDirty_ = true;
            return TRUE;
        case WM_POWERBROADCAST:
            if (w == PBT_APMSUSPEND) {
                midi_.close();
                stop();
            } else if (w == PBT_APMRESUMEAUTOMATIC) scanMidi();
            return TRUE;
        case WM_CLOSE:
            KillTimer(window, 1);
            midi_.close();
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
