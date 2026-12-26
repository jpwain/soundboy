# 4 · Proof of concept and measurement protocol

[Overview](README.md) · [Route details](routing.md) · [Engine contract](design.md)

**TF2 reception was confirmed on the target PC with PoC 2.1.** Sustained tests and the new gate still need Windows field testing. Start with the [PoC 3 user guide](../README.md). The local gate is a clear, isolated recording of the actual cable return. The integration gate is ordinary speech and a recognizable test sound at a consenting remote listener. Soundboy never manages a game's voice transmission. The no-code test below is an optional baseline for isolating a routing failure.

## PoC 1 · Standalone mixer

The first field test on 0.1.0 launched successfully with working meters and apparently clean cable playback. The tester reported quiet speech and an ambiguous tone in Steam and TF2. Ten triggers reached the mixer in the reported session. One mic underflow and zero limited frames were logged. These counters cannot establish the recording source used by the game. The 0.1.1 retest adds a distinct spoken clip, app-only mic mute and peak readings to separate routing from level issues.

- Follow the [isolation test](../README.md#is-the-game-hearing-the-cable) in Steam and TF2 independently. Test F8 and Alt+S with ordinary push-to-talk. Capture diagnostics immediately after the cable test, then separately after live use.
- Verify embedded clips and a local WAV, including a file with non-ASCII characters in its name. Cancel selection and try a silent WAV. Both should preserve the previous clip. Check gain boost with quiet speech and lower gain if limiting appears.

- Test in a clean folder with just the EXE. Verify that a missing driver or disconnected mic leaves the application idle. The DLL inspection and dialog smoke test in CI do not exercise real devices.
- With Windows Listen off, check speech alone, test sound alone, then both at moderate levels. Verify five seconds of return audio with headphone playback and no ongoing mic forwarding. Restart and use the shortcut with the game focused. Minimize, restore and stop. Check the shortcut is released. Try denied mic permission, a busy shortcut, unplug and sleep/resume. Re-arm deliberately.
- Select the virtual mic in Steam and use normal push-to-talk in TF2. Compare direct speech with mixed speech in the same session. Check attacks, quiet passages, gain pumping and distortion. A fresh trigger while push-to-talk is inactive should not reach the peer. If the listener misses an attack or tail, check normal key timing and the cable recording separately. Do not change binds or automate transmission.
- Run for at least 30 minutes under game load. Look for delay growth, discontinuities and leaks. Record diagnostics, process private memory and process CPU seconds per wall second. Initial targets are below 50 MiB private memory and 5% of one logical core during ordinary mixing. The larger sample-bank targets below apply to later phases.

## PoC 2 · MIDI pad test

On 0.1.1 the tester confirmed speech and the gaming cow in Steam’s mic test using the on-screen button. Keyboard triggering was unreliable. A powered controller alone does not establish that the app receives MIDI. TF2 peer reception was still unconfirmed at this stage.

- Run the [LPD8 test](../README.md#test-your-akai-lpd8) while stopped. Test all eight pads and a knob, watching channel, note number, velocity and releases. Confirm that no sound starts. Switch pad modes and check that CC and Program Change appear without triggering.
- Start live mixing and compare one button click, one shortcut and one pad hit several seconds apart. Compare source counts against mixer starts. Repeat in Steam’s test with Soundboy minimized, then with a TF2 peer using the ordinary talk key. Stop and confirm that only the monitor counts change on the next hit.
- Test a device already in use, disconnect and rescan, two named inputs, selecting Off and closing the app. Confirm mic forwarding and the button remain usable without MIDI. Copy diagnostics before changing the port or clearing history.

## PoC 2.1 · Local monitoring

The PoC 2 field test observed channel 1 Note On and Note Off pairs across all eight LPD8 pads. The bottom row sent notes 36–39 and the top row sent 40–43, left to right. The final screenshot showed 22 live MIDI triggers and 22 mixer starts. This confirms event dispatch through the mixer. The following test covered local monitoring and the game path.

- Disable Windows Listen and Steam mic playback. Speak with Soundboy running. Expect input and mix activity, no local speech and no local meter activity. Trigger each built-in and a WAV using a pad or button. Check the effect once on headphones and on a separate cable recording.
- While playing, adjust local volume and disable monitoring. The cable level must stay constant. Set FX to cable to mute and restore monitoring. On a new hit, expect locally audible effects and only speech on the cable.
- Verify that **Record & play back 5 seconds** produces no live headphone cue, followed by one replay of the mic and effect. Test rapid retriggers, stop, changing the headphone format and unplugging the monitor device while live. Verify that a monitor-only failure leaves the cable running.

### Field result on Windows build 26300

The tester heard the effects locally on 0.2.1. In TF2, listeners initially heard speech despite Soundboy mic mute and heard no effects. Both Windows recording defaults were FrontMic while Steam selected CABLE Output. Nine MIDI hits reached the live mix with no limiting or underruns. A separate five-second check measured −2 dBFS at the mix and −17 dBFS on return. CABLE Input was 100 and CABLE Output was 37. Changing recording defaults and levels together resolved TF2 audio according to the tester. Neither the exact role used by TF2 nor the contribution of each change was isolated.

## PoC 3 · Board and voice gate

1. Check the eight pad lights while stopped. Assign distinct clips to two pads and trigger together while live. Expect overlap, restart on a same-pad hit and stable local volume as cable FX gain moves. Check empty pads, a knob, releases and an out-of-range note for silence.
2. Replace a playing pad while speaking, strike another pad in the file picker, cancel a change and try a broken WAV. Expect continuous speech, an uninterrupted previous tail and the new sound on its next hit. Stop all effects during two tails and confirm speech continues.
3. Close and relaunch. Confirm stopped state, assignments, gains, endpoint IDs and mode. Repeat with a WAV moved away and a physical device disconnected. Expect no substitution for the missing sample or device.
4. Follow the [voice gate test](../README.md#send-effects-without-holding-the-tf2-talk-key). Test Mouse 4 and a spare keyboard key with the game focused, then minimize Soundboy. Confirm that a press held through Start needs release and a fresh press, mute overrides hold and releasing mid-effect cuts only speech. In Always on, verify speech and effects with ordinary TF2 push-to-talk. Test continuous game transmission privately and turn it off afterwards.
5. Repeat under gameplay load and copy diagnostics after any failure. Check for low Windows cable levels and verify that custom WAV names and paths stay out of the clipboard report.

## Gate A · No-code route test

**Kit.** Target Windows 11 machine, real headset or mic, headphones, a vendor cable or isolated interface loopback, a player and recorder with explicit endpoint selection, short nonmusical click tests and a consenting second client in a private TF2 session with voice enabled. Use moderate levels. Do not record other players or publish test audio.

1. Before installation record OS build and edition, audio driver versions, hardware, Memory Integrity, exclusive-mode settings, game executable and server version. Photograph or note current playback, recording and communications defaults, mic Listen state, levels, enhancements, Steam settings and game binds. Establish that ordinary speech works through the physical mic with push-to-talk. Check for voice restrictions or a muted player before blaming routing.
2. If available try dedicated interface loopback. Otherwise install the approved cable per vendor instructions, reboot and recheck defaults. Keep playback on headphones. Send a distinctive click sequence to **CABLE Input** and explicitly record **CABLE Output**. Verify that unrelated playback on headphones is absent. Record formats, cable status and gain. A signal meter alone is insufficient. With an external stereo test player compare left-only, right-only and dual-mono markers to expose any one-channel capture. Soundboy sends dual mono on stereo endpoints.
3. For this experiment only, forward the physical mic through Windows Listen to that same playback endpoint, or use an existing mixer with a dedicated bus. Verify speech only, clicks only, both together and silence. Never route the cable's own recording side back to its input. If Listen is unavailable, an existing mixer can copy mic input to the chosen cable playback device. Label that path in the result.
4. Run the matrix below with speech and clicks clearly distinguishable. Use the game's normal talk bind. Test an already-held key, simultaneous press/hit, and release near the sample tail. Check quiet and loud attacks, long speech, roll-like bursts, clipping, silence gating, voice attenuation and whether the first hit or tail is cut off. Use Steam Chat's test separately. Confirm the signal remotely and repeat after relaunch.
5. Restore Listen and default devices, Steam and game settings, gains and enhancements. Stop all forwarding and verify clean direct speech again. Before testing the app mix, explicitly check that the earlier Listen path is off. A second copy of speech creates echo and invalidates mute and delay tests.

### Isolate device selection

Let P mean physical mic and V mean the virtual recording endpoint. Each row is a new trial compared with the baseline. Hold Windows playback fixed. Record actual settings after each change because the OS may couple them. Use explicit game selection only if the installed build exposes it.

| Trial | Windows default recording | Communications recording | Steam Chat input | TF2 input if available | Question |
|---|---|---|---|---|---|
| Baseline | P | P | P | Default | Can the peer hear normal speech? |
| Steam only | P | P | V | Default | Does Steam Chat choice affect this game build? |
| Game only | P | P | P | V | Can we avoid global changes? Record “no selector” if unavailable. |
| Windows per-app | P | P | P | Default | If offered, set only the TF2 input override to V. Does it persist? |
| Recording role | V | P | Default | Default | Does the default recording role suffice? |
| Communications role | P | V | Default | Default | Does the communications role suffice? |
| Both roles | V | V | Default | Default | Is there a workable default route? |
| Conflict | V | V | P | Default | Can Steam override those defaults? |

Clear per-app overrides before testing system roles. Check another voice app explicitly pinned to P for isolation. Repeat promising rows with TF2 already running, after a TF2 restart, then after a Steam restart if needed. For ambiguous results, turn off Listen and deliberately send only the click to V and speech to P. Then restore the combined path. Record the **least invasive reproducible selection** and whether each change survives restart. A click at a local meter but silence at the peer localizes the next investigation to selection, PTT, gating or the game path.

**Pass** when the peer consistently hears clear speech and distinct attacks without doubling, objectionable clipping, gating or desktop leakage while the key is held. Record whether the required input selection is acceptable. Reject a route with unavoidable leakage or unacceptable setup. If no row works, reproduce in a normal recording app and compare a second existing endpoint. If TF2 still cannot use it, stop before building the engine. Listen delay by itself does not disqualify app-owned mixing.

## Gate B · Later instrumented measurements

After the routing checks, extend measurements on one PC across PoC 2 and 3. No settings app, installer, MIDI learn, pitch, library browser, managed/native shootout or driver work. Use explicit endpoint IDs, one fixed tempo, one predecoded mono PCM click, one note and one absolute CC. Trace locally to a bounded memory buffer. A secure mute and stop control is required even for testing.

1. **Cable floor.** Render timestamped isolated clicks into the chosen output with the mic off. Record the virtual return separately. Measure default shared mode, then one legal shorter period and one conservative cable adjustment, changing one variable at a time. Keep the actual game connected when possible. If an extra recorder changes latency, report the observer effect and repeat game-only.
2. **Speech.** Add one physical capture stream, bounded FIFO and adjustable resampler. Compare uncompensated fill slope briefly with correction enabled on the same hardware. Stop an uncorrected run before exhausting margin. Check at least 30 minutes of corrected operation including game load. Compare an injected mic transient with direct capture.
3. **Trigger.** Add real input and a small voice pool. Use one-shot plus five repeat rates. Drive the same PCM from multiple simulated pads for a worst-case run. If the Akai is unavailable, timestamped replay tests scheduling only. Leave physical input latency open. Verify a remote game session again without Windows Listen. Remove the probe from the audio path and verify that the original defaults work.
4. **Decision.** Save traces, configuration and results. If the cable floor alone exceeds the allowed delay, change routing. If only the mic branch fails, compare external mixing. If onset is late before submission, isolate MIDI dispatch, backlog and render wakeups. Advance to a full eight-slot design only when the failing layer is understood.

## Timing boundaries

Use [QueryPerformanceCounter](https://learn.microsoft.com/en-us/windows/win32/api/profileapi/nf-profileapi-queryperformancecounter) and its frequency as a common local timeline. Log event sequence, raw MIDI time, callback arrival, render wake, padding, first program frame for the event, submit time, capture packet position, return onset and uncertainty. Keep voice content out of routine logs.

| Quantity | Measurement | What it excludes or confounds |
|---|---|---|
| Input handling | Callback arrival → first render submission containing the hit. Count late arrivals and render periods crossed. | Excludes pad scanning, USB and already-queued audio. This is a software lower bound. |
| MIDI → virtual mic | Correlate a known short waveform in the recorded cable stream. Estimate onset as first-frame packet QPC time + matched offset / recording rate. Subtract MIDI arrival. Also log when the packet becomes readable. | Timestamp and packet availability differ. Virtual driver timestamps may be synthetic. Mark invalid timestamps, verify against packet arrival and report uncertainty. |
| Speech delay added | Observe the same input transient on direct mic capture and virtual return. Align both on QPC and correlate multiple markers. Compare a direct monitoring baseline under identical conditions. | Concurrent recorders can change periods. For external timing use a split electrical stimulus and common-clock recording, or account for acoustic delay. |
| Actual pad → listener | Use a contact pickup on the pad and record that impulse and isolated receiving PC line output into two channels on one recorder. Repeat with PTT pre-opened. Compare equivalent direct mic trials. | Includes physical sensing, USB, local route, game capture, codec, server/network, receiver buffering and DAC. Isolate acoustic bleed. Never subtract unrelated PC clocks. |
| Roll stability | Compare emitted onset frame numbers to an independent high-precision phase reference. Verify actual audio with a transient shorter than the minimum interval. | Separates engine scheduling from game compression and recording-block jitter. Count missing, extra and post-release hits. |

WASAPI capture packet QPC positions and audio-clock QPC positions are already expressed in 100 ns units. Convert raw QPC ticks separately. Device position is in device-specific units for `IAudioClock`. Use its frequency and re-anchor after restarts. Estimate a submitted frame's presentation from a contemporaneous clock observation plus queued frames and in-block offset. Cross-check with captured markers. Do not add estimates for buffers already included in an observed end-to-end interval. [Capture timestamps](https://learn.microsoft.com/en-us/windows/win32/api/audioclient/nf-audioclient-iaudiocaptureclient-getbuffer) · [Audio clock](https://learn.microsoft.com/en-us/windows/win32/api/audioclient/nf-audioclient-iaudioclock-getposition)

At 48 kHz, for illustration, 240 queued frames plus 120 frames to the next render service would represent 7.5 ms if those intervals are disjoint. Add actual cable and return delivery time for the local path. The speech branch separately pays for capture, FIFO fill and filter delay. It should never delay a pad while waiting for a mic packet.

## Qualification after the probe

These are **provisional engineering targets**, chosen to make the first comparison falsifiable. They are open to revision after baseline measurements and a listening test. The fastest requested division at 120 BPM is 31.25 ms. A local target below that interval is a useful starting point for responsiveness. Constant delay can still preserve spacing, while jitter can spoil it.

| Metric | Proposed gate on the target machine | If missed |
|---|---|---|
| MIDI arrival → submitted hit | p99 ≤ 10 ms, no lost deliberate hits | Examine event backlog, render period, prefill and scheduling. |
| MIDI arrival → virtual recording packet available | p50 ≤ 15 ms and p99 ≤ 30 ms, with onset estimate reported separately | Isolate driver buffering, recorder period and other clients. Compare the second route. |
| Added mic path | p99 ≤ 40 ms relative to direct capture, no accumulating lag or audible pitch wobble | Trace FIFO and ratio, separate cable floor, then compare Voicemeeter. |
| Roll scheduler | Constant tempo and scripted changes within one frame of the ideal timeline in uninterrupted rendering. No extra starts on release or rate changes | Fix scheduling before tuning buffers. Log late external events separately. |
| Reliability | Zero unintended steady-state underruns, overflows, discontinuities, audible gaps, stuck pads or leaks in a two-hour gaming soak. No monotonic growth of queued speech, committed memory or handles | Correlate incident times with queue and OS traces. Repeat at a safer period. |
| Resource consumption | Initially aim for <1% of one logical core when disarmed, <5% while armed with ordinary speech and hits, <15% at maximum roll stress. Target <100 MiB private bytes with the 14.65 MiB reference bank. Render work p99 <50% of the effective period | Include driver/mixer costs, optimize allocation and voice cap, compare with game-only baseline. |
| Game impact and listener quality | Initially seek <2% degradation in p99 game frame time across paired runs beyond measured baseline variation. Peer hears understandable speech and distinct short attacks. No universal network threshold | Repeat if variation masks the effect. Compare voice-only baseline and app-off game runs. Reject routes that cannot preserve intelligibility. |

### Reproducible runs

- **Baseline.** Record CPU, RAM, GPU/driver, power mode, audio devices and versions, MIDI port/firmware/preset, OS build, audio enhancements, game/server settings, map or repeatable scene, graphics settings, network conditions and exact route. Log requested and negotiated formats, periods, padding distribution, cable internal settings, mic FIFO target, gain and voice cap.
- **Timing.** Separate first hit after startup, idle and resume from warmed steady state. Randomize hit offsets relative to render wakes. Use at least 1,000 isolated matched events per finalist per load, three repeated runs, and report sample counts, p50/p95/p99, worst, omissions and false matches separately. Here p99 is the 99th percentile of individual delays within a run. Report the spread between runs as well. Count missing events as failures. Smaller manual and peer tests report ranges and raw counts. Avoid p99 claims on tiny samples.
- **Load.** Compare game alone, board disarmed, armed idle, ordinary voice plus sparse hits, then all eight simultaneous with rapid CC movement, longest clips and 1/64 rolls. Include CPU-heavy and GPU-heavy play, map loads, alt-tab, UI activity and sample replacement. Alternate A/B order. Compare default and one shorter safe period. Repeat with 44.1→48 and equal nominal rates where supported.
- **Drift.** Log fill percentiles, slope in frames/s, input/output frame totals per elapsed second, applied ppm, time at limits, packet gaps and resampler latency. For an uncorrected FIFO in mic frames, approximate relative ppm with `1,000,000 × fill slope / Fmic`. Inject ±100 and ±300 ppm skew later in a synthetic source. Under correction expect bounded fill around target without periodic hard corrections.
- **Correctness.** Exercise every CC boundary in both directions, 0 and 127, identical repeated CCs, 123 BPM fractional intervals, changing block lengths, simultaneous release and repeat, enabling while held, duplicate Note On, zero-velocity release, panic and queue flooding. Test clean short WAV, VBR MP3, loud overlap, opposite-phase stereo, corrupt/oversized files, missing paths and interrupted saves.
- **Recovery.** Unplug controller mid-roll, remove mic and destination independently, change defaults, force an endpoint busy, revoke mic access, restart audio, suspend/resume and exit unexpectedly. Confirm visible fault, no stale audio, no wrong-device fallback, successful same-device recovery or clear reselect prompt. Time recovery from endpoint availability. Verify direct speech restoration, mute behavior in other apps and post-uninstall routing.
- **Diagnostics.** Compute one-core CPU as process CPU seconds divided by wall seconds × 100. Report private bytes, working set, thread/handle counts, wakeups and frame-time percentiles. Compare system totals including audio engine and external mixer. For failures, take a short local ETW/WPR trace around a reproduction. Correlate audio glitches with CPU ready time, DPC/ISR bursts, hard faults, locks and GC if applicable. Repeat without tracing. [Microsoft audio glitch analysis](https://learn.microsoft.com/en-us/windows-hardware/test/wpt/optimizing-windows-devices-for-multimedia-experiences-exercise-4)

### Record for each decision

| Run ID and route | Conditions and effective buffers | Events matched / sent | Submit / return p50, p95, p99, max | Mic delta and drift | Glitches, steals and losses | CPU, memory and frame time | Peer result, rollback and decision |
|---|---|---|---|---|---|---|---|
| Pending | — | — | — | — | — | — | — | — |

Retain only opt-in local diagnostics, with device names redacted if shared. Select the simplest route meeting the agreed gates on the target machine. If none passes, report which delay or compatibility boundary failed and keep implementation on hold.
