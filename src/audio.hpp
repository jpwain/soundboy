#pragma once

#include <windows.h>

#include <atomic>
#include <cstdint>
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
};

enum class Phase { opening, live, recording, playback, done, failed };

struct Stats {
    std::atomic<unsigned> micPeak{}, mixPeak{}, queued{}, target{}, milliseconds{};
    std::atomic<int> ppm{};
    std::atomic<uint64_t> underruns{}, overflows{}, gaps{}, limited{}, emptyRenders{};
    std::atomic<uint64_t> calls{}, totalUs{}, worstUs{}, triggerUs{}, triggers{};
};

class Session {
public:
    Session(Route route, bool verify, unsigned micVol, unsigned soundVol);
    ~Session();
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;
    void stop();
    void trigger();
    std::wstring diagnostics();

    const Route route;
    const bool verify;
    Stats stats;
    std::atomic<unsigned> micGain, testGain;
    std::atomic<Phase> phase{Phase::opening};
    std::wstring failure; // only read after failed is published

private:
    void worker();
    void run();
    void describe(std::wstring line);
    HANDLE cancel_;
    std::thread thread_;
    std::atomic<int64_t> triggerTick_{};
    std::mutex infoLock_;
    std::wstring formats_;
};
} // namespace soundboy
