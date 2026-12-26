#pragma once

#include <windows.h>

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace soundboy {
struct Endpoint {
    std::wstring id, name, interfaceName;
    bool cable = false;
};

struct Devices {
    std::vector<Endpoint> inputs, outputs;
    std::wstring mic, communications, speakers;
};

Devices enumerate();
std::wstring errorText(HRESULT result);

struct Route {
    Endpoint mic, output, cableReturn, headphones;
    bool hasMonitor() const {
        return !headphones.id.empty() && !headphones.cable && headphones.id != output.id;
    }
};

enum class Phase { opening, live, recording, playback, done, failed };
enum class MonitorState { off, opening, ready, failed };

struct Clip;

struct PeakMeter {
    std::atomic<float> recent{}, maximum{};
    void observe(float level);
};

struct Stats {
    PeakMeter mic, mix, test, cable, monitor;
    std::atomic<unsigned> queued{}, target{}, milliseconds{};
    std::atomic<int> ppm{};
    std::atomic<uint64_t> underruns{}, overflows{}, gaps{}, limited{}, emptyRenders{};
    std::atomic<uint64_t> calls{}, totalUs{}, worstUs{}, triggerUs{}, triggers{};
    std::atomic<uint64_t> monitorTriggers{};
};

class Session {
public:
    Session(Route route, bool verify, int micDb, int soundDb, std::shared_ptr<const Clip> clip);
    ~Session();
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;
    void stop();
    void trigger();
    void setMonitoring(bool enabled);
    std::wstring diagnostics();

    const Route route;
    const bool verify;
    Stats stats;
    std::atomic<int> micGain, testGain;
    std::atomic<int> monitorGain{-12};
    std::atomic<MonitorState> monitorState{MonitorState::off};
    std::atomic<Phase> phase{Phase::opening};
    std::wstring failure; // only read after failed is published

private:
    void worker();
    void run();
    void monitorWorker();
    void describe(std::wstring line);
    std::shared_ptr<const Clip> clip_;
    HANDLE cancel_;
    std::thread thread_;
    HANDLE monitorCancel_ = nullptr;
    std::thread monitorThread_;
    std::atomic<bool> monitorHit_{false};
    std::atomic<int64_t> triggerTick_{};
    std::mutex infoLock_;
    std::wstring formats_;
};
} // namespace soundboy
