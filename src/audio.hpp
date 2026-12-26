#pragma once

#include <windows.h>
#include "pads.hpp"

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
struct RouteCheck {
    std::wstring recording, communications;
    int playbackLevel = -1, returnLevel = -1; // percent, zero if muted, -1 if unknown
};
RouteCheck inspectRoute(const std::wstring& playback, const std::wstring& capture);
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
using Sample = std::shared_ptr<const Clip>;
using Bank = std::array<Sample, padCount>;

struct Board {
    Bank clips{};
    Levels levels{};
    unsigned selected = 0;
};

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
    Session(Route route, bool verify, int micDb, int soundDb, const Board& board, int gateKey);
    ~Session();
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;
    void stop();
    void trigger(unsigned pad);
    void silence();
    void replace(unsigned pad, Sample clip);
    std::array<std::atomic<int>, padCount> padGain{};
    std::atomic<int> holdKey;
    std::atomic<bool> micOpen{};
    std::atomic<unsigned> playing{};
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
    Levels levels() const;
    struct Destination {
        unsigned rate = 0;
        PadBus bus;
    };
    void prepare(Destination& dest, unsigned rate);
    std::mutex preparation_;
    Destination cable_, phones_;
    Bank clips_;
    const unsigned verifyPad_;
    HANDLE cancel_;
    std::thread thread_;
    HANDLE monitorCancel_ = nullptr;
    std::thread monitorThread_;
    std::mutex infoLock_;
    std::wstring formats_;
};
} // namespace soundboy
