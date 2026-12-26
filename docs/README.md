# Windows 11 MIDI soundboard · Phase 0 research

Research snapshot · 25 December 2026 · Windows 11 desktop · No application, driver or test harness built. No hardware or game measurements taken.

> [!NOTE]
> Review comments from 25 December 2026 are inline GitHub notice blocks. They do not replace the original research. Items marked **WARNING** or **CAUTION** should be discussed before Gate A or Gate B. Items marked **NOTE** or **IMPORTANT** are disagreements, missing prior art, or citation problems.

## Decision in brief

**Prove the route into TF2 first.** Use an existing virtual cable and ordinary Windows playback and recording tools. Confirm that another player hears both a live voice and a short transient, and never hears game audio. Repeat with the real headset, push-to-talk and gaming load. If that fails, changing the sampler or its language is unlikely to help.

> [!WARNING]
> The “prove the route first” order is right. The assumed route is not yet proven for TF2. Public TF2 reports and the in-game Voice tab describe capture from the Windows **default recording** device, with no in-game microphone picker. If that is still true on the target PC, “the game records CABLE Output” only works after changing a system-wide default. That is a product decision, not a sampler decision. Gate A must treat “TF2 has no selectable input” as a first-class result. See [routing.md](routing.md) and [validation.md](validation.md).

> [!CAUTION]
> Local delay targets of 15–30 ms sit in front of TF2’s own voice path. Valve’s 2017 notes made Steam Voice/Opus the default codec. Client logs have reported `Using Steam voice optimal sample rate 24000`. The public cvar list still shows `voice_buffer_ms` default **100**. A clean 20 ms cable path can still sound late, muffled, gated, or chopped at the peer. Gate A should judge the remote listener, including codec damage, before anyone optimizes WASAPI periods.

The distinction that drives the design is who owns the recording endpoint. WASAPI lets the app exchange audio with an endpoint. Its loopback mode records a render mix. A cable provides a separate recording endpoint that an unmodified game can open. [Microsoft on WASAPI](https://learn.microsoft.com/en-us/windows/win32/coreaudio/wasapi) · [Loopback recording](https://learn.microsoft.com/en-us/windows/win32/coreaudio/loopback-recording) · [VB-CABLE signal direction](https://vb-audio.com/Cable/)

**First candidate if the route passes** — one per-user, native x64 process with a plain Win32 settings dialog. Use WinMM for MIDI 1.0, a small fixed voice pool, miniaudio for offline decoding and a candidate sample-rate converter, and two shared, event-driven WASAPI streams. The app mixes an explicitly chosen microphone with the samples and renders only to CABLE Input. The game records CABLE Output. Keep the cable separately installed. This gives the app control over wakeups, queue depth and recovery. It also makes the app responsible for keeping the mic and cable clocks in sync. No language or library is locked in.

> [!NOTE]
> Contrarian architecture: if Gate A shows that TF2 only follows the Windows default recording device, an app-owned mix into a new cable endpoint forces every other default-following app onto that same mix. Soundpad’s model — mix into the existing physical mic — matches that constraint better, even though it needs an APO or equivalent driver. The dossier defers APOs because they “don’t inherently supply a new selectable endpoint.” If TF2 cannot select an endpoint, a new selectable endpoint is the wrong abstraction.
>
> A second contrarian path is to let Voicemeeter own the mix from the start. That avoids writing a mic clock controller before the product questions in the table below are answered: speech after crash, local cue, and whether Discord/Steam Chat may keep the physical mic.

**Fallback by failure mode**

| What the test reveals | Next decision |
|---|---|
| A supported interface already exposes a clean, isolated loopback mix | Test that first. It could remove both the extra driver install and the need to compensate for mic clock drift in the app. |
| VB-CABLE delay, format compatibility or endpoint classification fails | Test a second cable under the identical workload. If the game ignores all virtual inputs, stop and resolve that before writing a sampler. |
| The cable works, but live mic forwarding drifts or users need speech when the board exits | Route the mic and a dedicated sample bus into Voicemeeter. The board becomes a render-only sampler. Verify isolation, persistence and the cost of another running app. |
| Native endpoint code dominates effort | Test miniaudio's WASAPI backend with independent streams and the same measurement gates. A .NET/NAudio build is competitive if measured tail latency and memory pass. |
| No additional driver is acceptable and the hardware exposes no usable mix | No verified general solution for a new game-selectable mic under that constraint. Revisit hardware or scope. Do not start a driver project by default. |

> [!IMPORTANT]
> The last fallback row is incomplete. “No additional driver” already excludes VB-CABLE, VAC, Voicemeeter’s driver, and a custom cable. If TF2 cannot select a non-default input, the remaining choices are: change the Windows default, inject into the existing mic, use hardware loopback, or drop live in-game playback. Write that choice down before Gate B.

## Read the dossier

1. [Routing, Windows audio and TF2](routing.md) — alternatives, setup and rollback, clock drift, buffer negotiation, recovery and driver distribution.
2. [Engine and interaction design](design.md) — independent interfaces, MIDI learn, precise repeats, polyphony, configuration and deferred pitch.
3. [Stack, reuse and licensing](components.md) — source-level comparisons, deployment trade-offs and what would change the recommendation.
4. [Proof of concept and measurement protocol](validation.md) — smallest decisive experiment, timing boundaries, workloads, provisional budgets and stop conditions.

**How to read claims.** Cited documentation describes an API or vendor's stated behavior. Tagged source observations apply to the named snapshot only. Design choices, calculations and proposed targets are engineering judgments. Anything involving the actual Akai, games, driver signature on disk, effective periods, voice processing, CPU or latency remains a Windows test. No benchmark results are implied.

## Decisions the evidence cannot make yet

| Priority | Unknown | Why it matters and how to resolve it |
|---|---|---|
| 1 | Exact Windows build, sound interface, TF2 build/server, acceptable driver install and default-device changes | Inventory before testing. Try explicit selection first, then isolate Windows roles. System-wide capture changes can affect other apps. |
| 2 | Must normal speech survive app exit or a crash? Is an audible local cue essential? | An in-app mix stops on exit. A local cue adds another sink and possibly another clock. Default to no monitoring, evaluate an external mixer for continuity. |
| 3 | Akai model, firmware, preset, pad release and knob encoding | Record a small MIDI trace before promising hold or absolute knob behavior. A controller that sends only brief pulses needs reconfiguration. |
| 4 | Tempo source, repeat phase, overlap, acceptable perceived delay and clip sizes | Start with the explicit defaults in the design. Compare with the player's expectations using blind A/B tests and representative files. |
| 5 | Personal use, public binaries, commercial distribution or open source | Determine before licensing a framework or bundling anything. A free download and redistribution rights are separate questions. |

> [!IMPORTANT]
> Rows 1 and 2 should be decided before Gate B, not after a clock-sync prototype. If speech must survive a crash, the first candidate’s in-app mix is already the wrong owner. If the player cannot hear their own hits, TF2 users currently work around that with `voice_loopback 1`. Defaulting to no monitoring is an engineering convenience. It may be the wrong product default.
>
> Also decide whether Discord, Steam Chat, and the browser may keep the physical mic while TF2 uses the cable. The current candidate cannot do that if TF2 follows the Windows default recording device.

V1 keeps eight local WAV/MP3 slots, assignable MIDI inputs, overlapping playback, held rolls and live speech. The board neither presses the talk key nor hooks the game. V2 pitch controls, sample editing, plug-ins, remote services, installers for other people's drivers and general-purpose audio routing are outside the first experiment.

> [!CAUTION]
> “Neither presses the talk key nor hooks the game” means every sample is audible to teammates only while `+voicerecord` is held. A two-second clip needs two seconds of PTT, and releasing early cuts the tail. Existing TF2 cable setups treat this as the main usability problem and often add a toggle bind. That bind is a game config, not a board feature, but Gate A should record whether hold-to-talk is acceptable. Auto-PTT would be a scope change and should be an explicit yes/no, not an omitted requirement.
