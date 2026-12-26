# Windows 11 MIDI soundboard · Phase 0 research

Research snapshot · 25 December 2026 · Windows 11 desktop · Updated for [PoC 3](../README.md). First field observations are in the [test log](validation.md#poc-1--standalone-mixer).

## Current executable

Soundboy supplies a microphone signal. It mixes a physical mic and up to eight simultaneous pads into VB-CABLE. Steam, TF2 and other consumers control transmission, including push-to-talk. In the optional Hold to talk mode Soundboy checks one configured button to gate only the physical mic. It never automates bindings, hooks a game or changes system defaults. The local verification test captures the actual cable return for five seconds in memory, stops forwarding and plays it back once. Live local monitoring plays effects only on the selected headphones with independent gain. Stopping or crashing ends forwarding.

Deploy one Windows 11 x64 EXE built with C++20, CMake, MSVC and GitHub Actions. Install VB-CABLE separately. Test Steam's input selector first and confirm the result independently in TF2. The PoC 2.1 tester confirmed TF2 reception after changing Windows recording defaults and levels. PoC 3 maps the observed LPD8 notes 36–43 to eight editable slots. It saves the board and voice controls locally. Hold-to-repeat remains future work. The sections below retain the wider V1 research.

## Decision in brief

**Initial milestone, achieved on the target PC.** Use the first executable or ordinary Windows playback and recording tools. Confirm that another player hears both a live voice and a short transient, and never hears game audio. Repeat with the real headset, push-to-talk and gaming load. If that fails, changing the sampler or its language is unlikely to help.

The distinction that drives the design is who owns the recording endpoint. WASAPI lets the app exchange audio with an endpoint. Its loopback mode records a render mix. A cable provides a separate recording endpoint that an unmodified game can open. [Microsoft on WASAPI](https://learn.microsoft.com/en-us/windows/win32/coreaudio/wasapi) · [Loopback recording](https://learn.microsoft.com/en-us/windows/win32/coreaudio/loopback-recording) · [VB-CABLE signal direction](https://vb-audio.com/Cable/)

**V1 candidate if the route passes** — one per-user, native x64 process with a plain Win32 settings dialog. Use WinMM for MIDI 1.0, a small fixed voice pool, miniaudio for offline decoding and a candidate sample-rate converter, and two shared, event-driven WASAPI streams. The app mixes an explicitly chosen microphone with the samples and renders only to CABLE Input. The game records CABLE Output. Keep the cable separately installed. This gives the app control over wakeups, queue depth and recovery. It also makes the app responsible for keeping the mic and cable clocks in sync. The proof of concept leaves the future sampler library open.

**Fallback by failure mode**

| What the test reveals | Next decision |
|---|---|
| A supported interface already exposes a clean, isolated loopback mix | Test that first. It could remove both the extra driver install and the need to compensate for mic clock drift in the app. |
| VB-CABLE delay, format compatibility or endpoint classification fails | Test a second cable under the identical workload. If the game ignores all virtual inputs, stop and resolve that before writing a sampler. |
| The cable works, but live mic forwarding drifts or users need speech when the board exits | Route the mic and a dedicated sample bus into Voicemeeter. The board becomes a render-only sampler. Verify isolation, persistence and the cost of another running app. |
| Native endpoint code dominates effort | Test miniaudio's WASAPI backend with independent streams and the same measurement gates. A .NET/NAudio build is competitive if measured tail latency and memory pass. |
| No additional driver is acceptable and the hardware exposes no usable mix | No verified general solution for a new game-selectable mic under that constraint. Revisit hardware or scope. Do not start a driver project by default. |

## Read the dossier

1. [Routing, Windows audio and TF2](routing.md) — alternatives, setup and rollback, clock drift, buffer negotiation, recovery and driver distribution.
2. [Engine and interaction design](design.md) — independent interfaces, MIDI learn, precise repeats, polyphony, configuration and deferred pitch.
3. [Stack, reuse and licensing](components.md) — source-level comparisons, deployment trade-offs and what would change the recommendation.
4. [Proof of concept and measurement protocol](validation.md) — smallest decisive experiment, timing boundaries, workloads, provisional budgets and stop conditions.

**How to read claims.** Cited documentation describes an API or vendor's stated behavior. Tagged source observations apply to the named snapshot only. Design choices, calculations and proposed targets are engineering judgments. Anything involving the actual Akai, games, driver signature on disk, effective periods, voice processing, CPU or latency remains a Windows test. No benchmark results are implied.

## Decisions the evidence cannot make yet

| Priority | Unknown | Why it matters and how to resolve it |
|---|---|---|
| 1 | Exact Windows build, sound interface, TF2 build/server, acceptable default-device changes | Inventory before testing. Try Steam input selection first, then isolate Windows roles. System-wide capture changes can affect other apps. |
| 2 | Are the local cue delay and exit behavior acceptable? | Test cue timing with the target headphones. Mic forwarding ends on exit. Evaluate an external mixer if continuity is required. |
| 3 | Akai LPD8 firmware, preset, pad release and knob encoding | Record a small MIDI trace before promising hold or absolute knob behavior. A controller that sends only brief pulses needs reconfiguration. |
| 4 | Tempo source, repeat phase, overlap, acceptable perceived delay and clip sizes | Start with the explicit defaults in the design. Compare with the player's expectations using blind A/B tests and representative files. |
| 5 | Personal use, public binaries, commercial distribution or open source | Determine before licensing a framework or bundling anything. A free download and redistribution rights are separate questions. |

V1 keeps eight local WAV/MP3 slots, assignable MIDI inputs, overlapping playback, held rolls and live speech. The board neither presses the talk key nor hooks the game. V2 pitch controls, sample editing, plug-ins, remote services, installers for other people's drivers and general-purpose audio routing are outside the first experiment.
