#include "audio.hpp"
#include "mixer.hpp"
#include "clip.hpp"

#include <audioclient.h>
#include <endpointvolume.h>
#include "format.hpp"
#include <avrt.h>
#include <initguid.h>
#include <mmdeviceapi.h>
#include <propsys.h>
#include <propkeydef.h>
#include <functiondiscoverykeys_devpkey.h>
#include <wrl/client.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <sstream>
#include <utility>

namespace soundboy {
using Microsoft::WRL::ComPtr;

std::wstring errorText(HRESULT result) {
    wchar_t msg[512]{};
    FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr,
                   result, 0, msg, 512, nullptr);
    std::wostringstream out;
    out << L"0x" << std::hex << static_cast<unsigned>(result) << L" ";
    switch (result) {
    case E_ACCESSDENIED: out << L"Check Windows microphone privacy and desktop app access."; break;
    case AUDCLNT_E_DEVICE_IN_USE: out << L"Device busy. Close exclusive audio apps and retry."; break;
    case AUDCLNT_E_DEVICE_INVALIDATED:
    case AUDCLNT_E_RESOURCES_INVALIDATED: out << L"Device lost. Refresh and select devices again."; break;
    case AUDCLNT_E_SERVICE_NOT_RUNNING: out << L"The Windows Audio service is unavailable."; break;
    case AUDCLNT_E_UNSUPPORTED_FORMAT: out << L"Try mono or stereo, 48 kHz in Windows Sound settings."; break;
    default: out << msg;
    }
    return out.str();
}

namespace {
void check(HRESULT hr, const wchar_t* operation) {
    if (FAILED(hr)) throw std::wstring(operation) + L": " + errorText(hr);
}

ComPtr<IMMDeviceEnumerator> enumerator() {
    ComPtr<IMMDeviceEnumerator> devices;
    check(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                           IID_PPV_ARGS(&devices)), L"Device enumeration");
    return devices;
}

std::wstring idOf(IMMDevice* device) {
    LPWSTR id = nullptr;
    check(device->GetId(&id), L"Device ID");
    std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> owned(id, CoTaskMemFree);
    return id;
}

std::wstring defaultId(IMMDeviceEnumerator* devices, EDataFlow flow, ERole role) {
    ComPtr<IMMDevice> device;
    if (FAILED(devices->GetDefaultAudioEndpoint(flow, role, &device))) return {};
    return idOf(device.Get());
}

std::wstring property(IPropertyStore* props, REFPROPERTYKEY key) {
    PROPVARIANT value{};
    std::wstring text;
    if (SUCCEEDED(props->GetValue(key, &value)) && value.vt == VT_LPWSTR && value.pwszVal)
        text = value.pwszVal;
    PropVariantClear(&value);
    return text;
}

std::vector<Endpoint> endpoints(IMMDeviceEnumerator* devices, EDataFlow flow) {
    ComPtr<IMMDeviceCollection> list;
    check(devices->EnumAudioEndpoints(flow, DEVICE_STATE_ACTIVE, &list), L"List devices");
    UINT count = 0;
    check(list->GetCount(&count), L"Device count");
    std::vector<Endpoint> result;
    for (UINT i = 0; i < count; ++i) {
        ComPtr<IMMDevice> device;
        ComPtr<IPropertyStore> props;
        if (FAILED(list->Item(i, &device)) ||
            FAILED(device->OpenPropertyStore(STGM_READ, &props))) continue;
        Endpoint e{idOf(device.Get()), property(props.Get(), PKEY_Device_FriendlyName),
                   property(props.Get(), PKEY_DeviceInterface_FriendlyName)};
        if (e.name.empty()) e.name = e.id;
        std::wstring label = e.interfaceName + L" " + e.name;
        CharUpperBuffW(label.data(), static_cast<DWORD>(label.size()));
        e.cable = label.find(L"CABLE") != std::wstring::npos &&
                  (label.find(L"VB-AUDIO") != std::wstring::npos ||
                   label.find(L"VB-CABLE") != std::wstring::npos);
        result.push_back(std::move(e));
    }
    return result;
}

int64_t ticks() {
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return now.QuadPart;
}

struct ComThread {
    ComThread() { check(CoInitializeEx(nullptr, COINIT_MULTITHREADED), L"Initialize COM"); }
    ~ComThread() { CoUninitialize(); }
};

struct Priority {
    DWORD index{};
    HANDLE task = AvSetMmThreadCharacteristicsW(L"Audio", &index);
    ~Priority() { if (task) AvRevertMmThreadCharacteristics(task); }
};

struct HandleCloser { void operator()(HANDLE h) const { CloseHandle(h); } };
using Handle = std::unique_ptr<void, HandleCloser>;

// Each stream stays on its owning MTA worker, including GetBuffer/ReleaseBuffer.
// Each endpoint has its own event. No disk I/O or UI calls during servicing.
class Stream {
    ComPtr<IAudioClient> client_;
    ComPtr<IAudioCaptureClient> input_;
    ComPtr<IAudioRenderClient> output_;
    Handle event_{CreateEventW(nullptr, FALSE, FALSE, nullptr)};
    std::vector<float> mono_;
    bool started_ = false;
public:
    Format format;
    UINT32 frames = 0, period = 0;
    HANDLE event() const { return event_.get(); }

    Stream(IMMDeviceEnumerator* devices, const Endpoint& selected, bool capture) {
        if (!event_) check(HRESULT_FROM_WIN32(GetLastError()), L"Audio event");
        ComPtr<IMMDevice> device;
        check(devices->GetDevice(selected.id.c_str(), &device), L"Open selected endpoint");
        check(device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr,
                               reinterpret_cast<void**>(client_.GetAddressOf())), L"Activate audio client");
        WAVEFORMATEX* mix = nullptr;
        check(client_->GetMixFormat(&mix), L"Read audio format");
        std::unique_ptr<WAVEFORMATEX, decltype(&CoTaskMemFree)> owned(mix, CoTaskMemFree);
        format.read(*mix);
        REFERENCE_TIME duration;
        check(client_->GetDevicePeriod(&duration, nullptr), L"Device period");
        period = UINT32((duration * format.rate + 9999999) / 10000000);
        check(client_->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_EVENTCALLBACK,
                                  0, 0, mix, nullptr), L"Initialize shared audio");
        check(client_->SetEventHandle(event()), L"Set audio event");
        check(client_->GetBufferSize(&frames), L"Device buffer size");
        mono_.resize(frames);
        if (capture) check(client_->GetService(IID_PPV_ARGS(&input_)), L"Open audio capture");
        else {
            check(client_->GetService(IID_PPV_ARGS(&output_)), L"Open audio playback");
            BYTE* p = nullptr;
            check(output_->GetBuffer(frames, &p), L"Prime playback");
            check(output_->ReleaseBuffer(frames, AUDCLNT_BUFFERFLAGS_SILENT), L"Prime silence");
        }
    }

    std::wstring info(const wchar_t* label) const {
        std::wostringstream s;
        s << label << L": " << format.rate << L" Hz, " << format.channels << L" ch, "
          << (format.encoding == Encoding::fp32 ? L"float" : L"PCM") << format.bytes * 8
          << L", default period " << period << L", capacity " << frames << L" frames\r\n";
        return s.str();
    }
    ~Stream() { if (started_) client_->Stop(); }
    void start() {
        check(client_->Start(), L"Start audio");
        started_ = true;
    }

    template<typename Consumer>
    bool capture(Consumer&& consume) {
        UINT32 drained = 0;
        while (drained < frames) {
            UINT32 n = 0;
            check(input_->GetNextPacketSize(&n), L"Check capture");
            if (!n) break;
            BYTE* p = nullptr;
            DWORD flags = 0;
            check(input_->GetBuffer(&p, &n, &flags, nullptr, nullptr), L"Read capture");
            if (!n) break;
            if (n > frames) {
                input_->ReleaseBuffer(n);
                throw std::wstring(L"Capture packet larger than endpoint buffer.");
            }
            auto packet = std::span(mono_).first(n);
            if (flags & AUDCLNT_BUFFERFLAGS_SILENT) std::fill(packet.begin(), packet.end(), 0.f);
            else format.decode(p, packet);
            check(input_->ReleaseBuffer(n), L"Release capture");
            consume(packet, (flags & AUDCLNT_BUFFERFLAGS_DATA_DISCONTINUITY) != 0);
            drained += n;
        }
        return drained != 0;
    }

    template<typename Producer>
    UINT32 render(Producer&& fill) {
        UINT32 queued = 0;
        check(client_->GetCurrentPadding(&queued), L"Check playback");
        if (queued >= frames) return 0;
        const UINT32 available = frames - queued;
        auto block = std::span(mono_).first(available);
        fill(block, queued);
        BYTE* p = nullptr;
        check(output_->GetBuffer(available, &p), L"Write playback");
        format.encode(block, p);
        check(output_->ReleaseBuffer(available, 0), L"Submit playback");
        return available;
    }
};

std::wstring levelText(float peak) {
    return peak > 0 ? std::to_wstring(peakDb(peak)) + L" dBFS" : L"silent";
}

std::wstring gainText(int db) {
    return db <= muteDb ? L"mute" : std::to_wstring(db) + L" dB";
}

void replay(IMMDeviceEnumerator* devices, const Endpoint& headphones, std::vector<float>& clip,
            unsigned rate, HANDLE cancel, Stats& stats) {
    Stream phones(devices, headphones, false);
    auto converted = convertRecording(clip, rate, phones.format.rate);
    std::fill(clip.begin(), clip.end(), 0.f);
    Priority priority;
    HANDLE waits[] = {cancel, phones.event()};
    size_t pos = 0;
    phones.start();
    // Submit one additional buffer of silence so Stop cannot truncate the tail.
    while (pos < converted.size() + phones.frames) {
        const auto event = WaitForMultipleObjects(2, waits, FALSE, 2000);
        if (event == WAIT_OBJECT_0) return;
        if (event != WAIT_OBJECT_0 + 1) throw std::wstring(L"Headphones stopped responding.");
        phones.render([&](std::span<float> block, UINT32) {
            for (float& v : block) {
                v = pos < converted.size() ? .65f * converted[pos] : 0.f;
                ++pos;
            }
            stats.milliseconds = unsigned(1000 * pos / phones.format.rate);
        });
    }
}
} // namespace

Devices enumerate() {
    auto devices = enumerator();
    return {endpoints(devices.Get(), eCapture), endpoints(devices.Get(), eRender),
            defaultId(devices.Get(), eCapture, eConsole),
            defaultId(devices.Get(), eCapture, eCommunications),
            defaultId(devices.Get(), eRender, eConsole)};
}

RouteCheck inspectRoute(const std::wstring& playback, const std::wstring& capture) {
    auto devices = enumerator();
    auto percent = [&](const std::wstring& id) -> int {
        ComPtr<IMMDevice> endpoint;
        ComPtr<IAudioEndpointVolume> volume;
        BOOL muted = FALSE;
        float level = 0;
        if (id.empty() || FAILED(devices->GetDevice(id.c_str(), &endpoint)) ||
            FAILED(endpoint->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, nullptr,
                                      reinterpret_cast<void**>(volume.GetAddressOf()))) ||
            FAILED(volume->GetMute(&muted)) || FAILED(volume->GetMasterVolumeLevelScalar(&level))) return -1;
        return muted ? 0 : int(std::lround(level * 100));
    };
    return {defaultId(devices.Get(), eCapture, eConsole),
            defaultId(devices.Get(), eCapture, eCommunications), percent(playback), percent(capture)};
}

void PeakMeter::observe(float level) {
    // The UI exchanges recent for zero on every tick, independently of the session maximum.
    float previous = recent.load(std::memory_order_relaxed);
    while (previous < level && !recent.compare_exchange_weak(previous, level, std::memory_order_relaxed)) {}
    if (level > maximum.load(std::memory_order_relaxed)) maximum.store(level, std::memory_order_relaxed);
}

Session::Session(Route selection, bool record, int micDb, int soundDb, const Board& board, int gateKey)
    : holdKey(gateKey), route(std::move(selection)), verify(record), micGain(micDb), testGain(soundDb),
      clips_(board.clips), verifyPad_(board.selected),
      cancel_(CreateEventW(nullptr, TRUE, FALSE, nullptr)) {
    if (!cancel_) check(HRESULT_FROM_WIN32(GetLastError()), L"Stop event");
    for (unsigned i = 0; i < padCount; ++i) padGain[i] = board.levels[i];
    try { thread_ = std::thread(&Session::worker, this); }
    catch (...) { CloseHandle(cancel_); throw; }
}

Session::~Session() {
    stop();
    CloseHandle(cancel_);
}

void Session::stop() {
    SetEvent(cancel_);
    setMonitoring(false);
    if (thread_.joinable()) thread_.join();
}

Levels Session::levels() const {
    Levels result;
    for (unsigned i = 0; i < padCount; ++i) result[i] = padGain[i].load(std::memory_order_relaxed);
    return result;
}

namespace {
std::vector<float> prepareSample(const Sample& clip, unsigned rate) {
    if (!clip || !rate) return {};
    auto samples = convertRecording(clip->samples, clip->rate, rate);
    if (samples.empty()) throw std::runtime_error("The WAV is too short for this output.");
    return samples;
}
}

// This mutex is used only during endpoint setup and edits, never in a render loop.
void Session::prepare(Destination& dest, unsigned rate) {
    std::lock_guard lock(preparation_);
    for (unsigned i = 0; i < padCount; ++i)
        dest.bus.pads[i].replace(prepareSample(clips_[i], rate));
    dest.rate = rate;
}

void Session::replace(unsigned pad, Sample clip) {
    std::lock_guard lock(preparation_);
    auto cable = prepareSample(clip, cable_.rate);
    auto monitor = prepareSample(clip, phones_.rate);
    clips_[pad] = std::move(clip);
    cable_.bus.pads[pad].replace(std::move(cable));
    phones_.bus.pads[pad].replace(std::move(monitor));
    if (!clips_[pad]) {
        cable_.bus.pads[pad].silence();
        phones_.bus.pads[pad].silence();
    }
}

void Session::silence() {
    cable_.bus.silence();
    phones_.bus.silence();
}

void Session::trigger(unsigned pad) {
    if (phase != Phase::live || pad >= padCount || !clips_[pad]) return;
    auto tick = ticks();
    cable_.bus.pads[pad].trigger(tick);
    const auto state = monitorState.load();
    if (state == MonitorState::ready || state == MonitorState::opening)
        phones_.bus.pads[pad].trigger(tick);
}

// Called by the dialog thread only. Opening, servicing and losing the
// headphones must never hold up the mic or the cable's render loop.
void Session::setMonitoring(bool enabled) {
    if (!enabled) {
        if (monitorCancel_) SetEvent(monitorCancel_);
        if (monitorThread_.joinable()) monitorThread_.join();
        if (monitorCancel_) CloseHandle(monitorCancel_);
        monitorCancel_ = nullptr;
        phones_.bus.silence();
        phones_.rate = 0;
        monitorState = MonitorState::off;
        return;
    }
    if (verify || !route.hasMonitor() || monitorState != MonitorState::off) return;
    monitorState = MonitorState::opening;
    monitorCancel_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (monitorCancel_) {
        try {
            monitorThread_ = std::thread(&Session::monitorWorker, this);
            return;
        } catch (...) {
            CloseHandle(monitorCancel_);
            monitorCancel_ = nullptr;
        }
    }
    describe(L"Could not create the monitor worker.\r\n");
    monitorState = MonitorState::failed;
}

void Session::monitorWorker() {
    try {
        ComThread com;
        auto devices = enumerator();
        Stream phones(devices.Get(), route.headphones, false);
        describe(phones.info(L"Local effects"));
        prepare(phones_, phones.format.rate);
        Mixer monitor(phones_.bus, phones.frames);
        HANDLE waits[] = {cancel_, monitorCancel_, phones.event()};
        if (WaitForMultipleObjects(2, waits, FALSE, 0) != WAIT_TIMEOUT) return;
        Priority priority;
        phones.start();
        monitorState = MonitorState::ready;
        const auto previous = stats.monitorTriggers.load();
        auto lastWrite = GetTickCount64();
        for (;;) {
            const auto event = WaitForMultipleObjects(3, waits, FALSE, 2000);
            if (event == WAIT_OBJECT_0 || event == WAIT_OBJECT_0 + 1) return;
            if (event != WAIT_OBJECT_0 + 2 || GetTickCount64() - lastWrite >= 2000)
                throw std::wstring(L"Headphones stopped responding.");
            const auto written = phones.render([&](std::span<float> block, UINT32) {
                monitor.monitor(block, gainFromDb(monitorGain), levels());
                stats.monitor.observe(peak(block));
            });
            if (written) {
                lastWrite = GetTickCount64();
                stats.monitorTriggers = previous + monitor.starts;
            }
        }
    } catch (const std::wstring& error) {
        describe(L"Monitor error: " + error + L"\r\n");
    } catch (...) {
        describe(L"Monitor error preparing local playback.\r\n");
    }
    monitorState = MonitorState::failed;
}

void Session::describe(std::wstring line) {
    std::lock_guard lock(infoLock_);
    formats_ += line;
}

void Session::worker() {
    try {
        ComThread com;
        run();
        phase = Phase::done;
    } catch (const std::wstring& reason) {
        failure = reason;
        phase = Phase::failed;
    } catch (const std::exception& e) {
        failure = L"Audio error: ";
        for (const char* p = e.what(); *p; ++p) failure += wchar_t(*p);
        phase = Phase::failed;
    } catch (...) {
        failure = L"Unexpected audio error. Refresh devices and retry.";
        phase = Phase::failed;
    }
    SetEvent(cancel_);
}

void Session::run() {
    if (route.mic.id.empty() || route.output.id.empty() || route.mic.cable || !route.output.cable ||
        (verify && (!route.hasMonitor() || route.cableReturn.id.empty() ||
         !route.cableReturn.cable || route.mic.id == route.cableReturn.id)))
        throw std::wstring(L"Select a physical mic, VB-CABLE and separate headphones.");

    LARGE_INTEGER freq;
    QueryPerformanceFrequency(&freq);
    auto devices = enumerator();
    // Recheck on each start. Defaults can change while the dialog is open.
    for (auto role : {eConsole, eMultimedia, eCommunications}) {
        if (defaultId(devices.Get(), eRender, role) == route.output.id)
            throw std::wstring(L"VB-CABLE is a playback default. Select headphones for Windows "
                               L"playback and communications playback, then click Refresh.");
    }
    std::vector<float> clip;
    unsigned clipRate = 0;
    auto cancelled = [&] { return WaitForSingleObject(cancel_, 0) == WAIT_OBJECT_0; };
    {
        Stream mic(devices.Get(), route.mic, true);
        describe(mic.info(L"Mic"));
        Stream output(devices.Get(), route.output, false);
        describe(output.info(L"Mix"));
        std::unique_ptr<Stream> cable;
        if (verify) {
            cable = std::make_unique<Stream>(devices.Get(), route.cableReturn, true);
            describe(cable->info(L"Return"));
            clipRate = cable->format.rate;
            clip.resize(clipRate * 5);
        }
        const unsigned rate = output.format.rate;
        const unsigned target = std::max(mic.period * 2,
            unsigned(std::ceil(double(output.period) * mic.format.rate / rate)) + mic.period);
        stats.target = target;
        MicBridge bridge(mic.format.rate, rate, target);
        prepare(cable_, rate);
        Mixer mixer(cable_.bus, output.frames);
        MicGate gate;
        bool discardCapture = false;
        size_t saved = 0;
        bool haveMic = false, automaticHit = verify;
        HANDLE waits[] = {cancel_, output.event(), mic.event(), cable ? cable->event() : nullptr};
        Priority priority;
        describe(priority.task ? L"MMCSS Audio enabled\r\n" : L"MMCSS unavailable\r\n");
        if (cancelled()) return;
        mic.start();
        if (cable) cable->start();
        output.start();
        phase = verify ? Phase::recording : Phase::live;
        auto lastMic = ticks(), lastOutput = lastMic, lastReturn = lastMic;

        while (!verify || saved < clip.size()) {
            const auto event = WaitForMultipleObjects(verify ? 4 : 3, waits, FALSE, 500);
            if (event == WAIT_OBJECT_0) return;
            if (event == WAIT_FAILED) check(HRESULT_FROM_WIN32(GetLastError()), L"Audio wait");
            const auto begin = ticks();
            // Poll only the configured hold key. No hook, input suppression,
            // dialog timer or dependency on which app has keyboard focus.
            const int key = holdKey.load();
            const int micDb = micGain.load();
            const bool down = key && (GetAsyncKeyState(key) & 0x8000);
            if (gate.update(key, down, micDb <= muteDb)) {
                // Never forward a previous interval from the speech FIFO.
                bridge.closeGate();
                discardCapture = gate.open && key;
                micOpen = gate.open;
            }
            // Service any mic packet already available when a render wake wins.
            if (event == WAIT_OBJECT_0 + 1 || event == WAIT_OBJECT_0 + 2) {
                if (mic.capture([&](std::span<const float> data, bool gap) {
                    if (gap && haveMic) {
                        ++stats.gaps;
                        bridge.discontinuity();
                    }
                    haveMic = true;
                    stats.mic.observe(peak(data));
                    if (gate.open && !discardCapture) bridge.push(data);
                })) {
                    lastMic = begin;
                    discardCapture = false;
                }
            }

            if (event == WAIT_OBJECT_0 + 1) {
                int64_t hit = 0;
                const auto written = output.render([&](std::span<float> block, UINT32 padding) {
                    if (!padding && stats.calls > 0) ++stats.emptyRenders;
                    if (gate.open) bridge.pull(block);
                    else std::fill(block.begin(), block.end(), 0.f);
                    if (automaticHit && saved >= clipRate) {
                        cable_.bus.pads[verifyPad_].trigger(begin);
                        automaticHit = false;
                    }
                    stats.test.observe(mixer.process(block, gate.open ? gainFromDb(micDb) : 0.f,
                                                     gainFromDb(testGain), levels()));
                    stats.triggers = mixer.starts;
                    playing = mixer.playing;
                    if (!verify) hit = mixer.lastTick;
                    stats.mix.observe(peak(block));
                });
                if (written) {
                    const auto end = ticks();
                    lastOutput = begin;
                    if (hit) stats.triggerUs = (end - hit) * 1000000 / freq.QuadPart;
                    const auto us = uint64_t((end - begin) * 1000000 / freq.QuadPart);
                    ++stats.calls;
                    stats.totalUs += us;
                    stats.worstUs = std::max(stats.worstUs.load(), us);
                    stats.queued = unsigned(bridge.buffered());
                    stats.ppm = int(std::lround(bridge.correction()));
                    stats.underruns = bridge.underruns;
                    stats.overflows = bridge.overflows;
                    stats.limited = mixer.limited;
                }
            }
            if (cable && (event == WAIT_OBJECT_0 + 3 || event == WAIT_OBJECT_0 + 1)) {
                if (cable->capture([&](std::span<const float> data, bool gap) {
                    if (gap && saved) ++stats.gaps;
                    const size_t n = std::min(data.size(), clip.size() - saved);
                    std::copy_n(data.begin(), n, clip.data() + saved);
                    stats.cable.observe(peak(data.first(n)));
                    saved += n;
                    stats.milliseconds = unsigned(1000 * saved / clipRate);
                })) lastReturn = begin;
            }
            // A disconnected driver may simply stop signaling its event.
            const auto limit = begin - 2 * freq.QuadPart;
            if (lastMic < limit || lastOutput < limit || (verify && lastReturn < limit))
                throw std::wstring(L"Audio device stopped responding. Refresh devices and retry.");
        }
    } // Release mic, cable reader and cable writer before opening headphones.

    if (verify && !cancelled()) {
        stats.mic.recent = stats.mix.recent = 0;
        stats.milliseconds = 0;
        phase = Phase::playback;
        replay(devices.Get(), route.headphones, clip, clipRate, cancel_, stats);
    }
}

std::wstring Session::diagnostics() {
    std::wostringstream out;
    out << L"Mic: " << route.mic.name << L"\r\nOutput: " << route.output.name << L"\r\n";
    out << L"Voice hold key (Windows VK, 0 always on): " << holdKey
        << L", mic passing at last capture: " << (micOpen ? L"yes" : L"no") << L"\r\n";
    if (verify) out << L"Return: " << route.cableReturn.name
                    << L"\r\nHeadphones: " << route.headphones.name << L"\r\n";
    else out << L"Local effects device: " << (route.hasMonitor() ? route.headphones.name : L"None")
             << L"\r\nMonitor gain: " << gainText(monitorGain)
             << L", starts: " << stats.monitorTriggers
             << L", peak: " << levelText(stats.monitor.maximum) << L"\r\n";
    {
        std::lock_guard lock(infoLock_);
        out << formats_;
    }
    const auto calls = stats.calls.load();
    out << L"Current gain mic/FX: " << gainText(micGain) << L" / " << gainText(testGain)
        << L"\r\nSession peaks (mic before gain / FX after gain / output): "
        << levelText(stats.mic.maximum) << L" / " << levelText(stats.test.maximum)
        << L" / " << levelText(stats.mix.maximum);
    if (verify) out << L"\r\nCable return peak: " << levelText(stats.cable.maximum);
    out
        << L"\r\nMic queued after read / target before read (frames): " << stats.queued << L"/" << stats.target
        << L"\r\nRequested correction (ppm): " << stats.ppm
        << L"\r\nMic underflows/overflows: " << stats.underruns << L"/" << stats.overflows
        << L"\r\nCapture discontinuities: " << stats.gaps
        << L"\r\nZero render padding observations: " << stats.emptyRenders
        << L"\r\nPeak limited frames: " << stats.limited
        << L"\r\nRender blocks: " << calls << L", processing mean/max (us): "
        << (calls ? stats.totalUs.load() / calls : 0) << L"/" << stats.worstUs
        << L"\r\nTriggers: " << stats.triggers;
    if (stats.triggerUs) out << L", last manual trigger to submission (us): " << stats.triggerUs;
    out << L"\r\n";
    if (phase == Phase::failed) out << L"Error: " << failure << L"\r\n";
    return out.str();
}

} // namespace soundboy
