# 2 · Proposed engine and controls

[Overview](README.md) · [Routing](routing.md) · [Library evidence](components.md)

## PoC 3 implementation

- The dialog owns eight saved WAV assignments and the selection for edits, verification and the optional FX shortcut. A worker decodes live WAV replacements. The dialog prepares independent buffers for the cable and headphones at their endpoint rates before publishing either. A failed edit leaves the previous sample in use. Emptying a pad stops its voice. Missing files are silent on reload.
- Each endpoint has a fixed bank of eight cursors. Within a slot, the producer and consumer exchange ownership of a prepared buffer using a third buffer and an atomic index. The renderer keeps playing its current buffer until the next trigger. Only the producer replaces storage. No file I/O, memory allocation or locks are needed to start a sound during rendering. The two devices start independently at their next available frame. MIDI and dialog hits on the same pad within a block can coalesce. Different pads overlap. The clamp and gain controls apply independently on the two outputs.
- One MMCSS worker owns WASAPI mic capture, its drift bridge and VB-CABLE output. In **Always on** it passes speech unless muted. In **Hold to talk** it reads only the selected virtual key's high bit using [GetAsyncKeyState](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getasynckeystate) at audio service wakes. Only a fresh press opens a newly armed gate. Closing the gate clears buffered speech, and reopening in hold mode discards the first capture batch. Mic mute wins. This adds some opening delay and can cut the end of speech on an early release. The raw input meter remains active. This is a global control, so avoid typing keys or controls already bound in a game. The app never simulates input or changes game state.
- An independent worker plays only the sample bus through headphones. Toggling monitoring releases or reopens that stream without affecting the cable. The in-memory five-second check starts a separate session with the same gate and a single automatic hit on the selected pad. The return is replayed once after closing the mix. Minimizing keeps live audio active. Closing stops it.
- A versioned, bounded settings file lives under `%LOCALAPPDATA%\Soundboy`. It stores Unicode paths and endpoint IDs, levels, mute, voice mode, hold key, FX shortcut and MIDI preference. A single writer flushes a temporary file before replacing the previous file. Unknown, truncated or inaccessible settings leave the original untouched and mute the mic on startup. The application never restores a running session.

The behaviors below are longer-term proposals unless identified as documented. Keep four interfaces separable so the game route can be tested without an Akai and the sampler can be tested without a game.

| Subsystem | Accepts → produces | Responsibility and substitute for tests |
|---|---|---|
| MIDI input | Selected port → ordered note, release, control and reset events | Normalize once. Preserve device generation, channel, value, sequence and time. Replay a captured event trace. |
| Sampler | Events, immutable bank and render-frame range → float sample bus | Own held pads, roll phase and voice cursors. Render into memory with variable block lengths. |
| Audio route | Mic packets and sample bus → bounded program mix at an explicit render endpoint | Own clocks, speech FIFO, conversion, gains and mute. Substitute silence or a known waveform. External-mixer mode omits mic capture. |
| Settings | Dialog actions and local file → validated snapshots and commands | Own edits and persistence. Read counters at low rate. Closing the dialog cannot interrupt audio. |

## MIDI input

**Documented.** WinMM's short-message callback carries status and data with a driver timestamp in milliseconds from `midiInStart`. With `MIDI_IO_STATUS`, handle `MIM_MOREDATA` as data as well as an overload indication. Microsoft warns against calling multimedia functions from the callback due to deadlock risk. [midiInOpen](https://learn.microsoft.com/en-us/windows/win32/api/mmeapi/nf-mmeapi-midiinopen) · [MIM_DATA](https://learn.microsoft.com/en-us/windows/win32/multimedia/mim-data) · [MidiInProc](https://learn.microsoft.com/en-us/previous-versions/dd798460%28v%3Dvs.85%29)

**Current MIDI implementation.** WinMM posts short messages to the dialog via CALLBACK_WINDOW. It opens one port and consumes MM_MIM_DATA and MM_MIM_MOREDATA, ignores system traffic and displays the last eight channel events. While audio is live positive-velocity Note On messages for notes 36–43 request the corresponding pad on any channel. The mixer consumes at most one request per pad per render block. The displayed trigger duration starts at dispatch and omits the USB and Windows message queue delay. Stop keeps the monitor open. Off, rescan, suspend and exit release the port.

**Proposed adapter for later timing and repeat tests.** Test the actual preset with the controller editor open and closed. Open only the selected port. At entry sample QueryPerformanceCounter (QPC). Copy fixed-size short events into a bounded queue without file access, allocation, UI calls or reentrant port operations. Retain raw timestamps for diagnosis, including wrap and restarts. Use arrival QPC for local latency measurement. Ignore unrelated real-time, aftertouch and SysEx traffic. Never assume that a callback's arrival time is the physical strike time.

- Learn by port, channel, message kind and note or controller number. Show raw values, identify conflicting assignments and offer replace/cancel. Validate by pressing, holding and releasing each pad, then slowly turning each knob end to end. Keep the Learn dialog from transmitting test hits.
- Normalize Note On with velocity zero to release. Accept explicit Note Off. A fresh nonzero Note On retriggers even on the same pitch and resets that pad's phase. Release prevents future repeats while an existing one-shot finishes. Handle All Notes Off, All Sound Off, device removal and panic. [MIDI Association message summary](https://midi.org/summary-of-midi-1-0-messages)
- Bind one absolute CC to global roll and offer slot gains or sample master for other knobs. Leave extras unassigned until learned. If knobs send relative deltas, identify the actual encoding before integrating to a clamped 0–127 value. Prefer a controller preset with absolute CC. Do not interpret a stream of delta values as abrupt changes in rate.
- Verify momentary pads, bank/channel changes and whether onboard repeat is enabled. Disable hardware repeat for this design. Some Akai devices have their own synced repeat. A pulse or toggle without a dependable release cannot represent a physical hold reliably. Reprogram or explicitly limit the mapping. [Akai MPK example](https://support.akaipro.com/en/support/solutions/articles/69000869904-akai-pro-mpk-sync-external-clock-to-arp-and-note-repeat)
- Re-enumerate on device change or slow retry outside audio. Store identity hints and mapping separately from ephemeral WinMM indices. Duplicate names require reselection. On removal clear held states, quiesce the callback before freeing its context and discard stale-generation messages.

## Roll semantics and checks

A note division needs a tempo. Start with an editable local BPM, 120 by default, quarter-note beat, independent phase per pad and no quantization of the first strike. No external MIDI clock requirement is assumed. A common grid would change how off-beat strikes feel. Confirm by playing both before adding sync.

| Absolute CC | Division | Repeats per quarter | Interval at 120 BPM | Frames at 48 kHz |
|---|---|---:|---:|---:|
| 0 | Off | 0 | — | — |
| 1–25 | 1/4 | 1 | 500 ms | 24,000 |
| 26–50 | 1/8 | 2 | 250 ms | 12,000 |
| 51–76 | 1/16 | 4 | 125 ms | 6,000 |
| 77–101 | 1/32 | 8 | 62.5 ms | 3,000 |
| 102–127 | 1/64 | 16 | 31.25 ms | 1,500 |

**Timing model.** Render owns a monotonically increasing 64-bit frame index within a stream generation. For denominator D, the ideal interval is `Fs × 60 × 4 / (BPM × D)` frames. Accumulate fractional phase at high precision. Emit when phase crosses one, retain the excess and split the current block at that frame. Repeatedly rounding a fractional interval creates cumulative error. With 128-frame blocks, a repeat at frame 1,500 belongs at offset 92 of the block starting at 1,408. A timer or block-start-only retrigger would move it.

1. Admit live hits at the earliest writable frame. For timed input convert a calibrated timestamp to a frame in the current generation. Clamp late events to the first writable frame and count lateness. Never move already submitted audio. Use half-open ranges so a boundary event runs once.
2. At a rate or BPM change, preserve the fraction of the current cycle already elapsed. Halfway through a quarter at 120 BPM, changing to sixteenths leaves 62.5 ms to the next hit. A change to zero cancels repeats immediately at the next writable point. Re-enabling while held starts a full new interval without another initial hit.
3. Apply external events in sequence before testing a due repeat at that frame. A release suppresses the repeat. A fresh press replaces it with one immediate hit. After a discontinuity rebase on the new timeline, skip missed repeats and never generate a catch-up burst.
4. Keep rate changes and notes ordered. If the knob jitters, add small hysteresis only at nonzero boundaries after measuring actual jitter. Zero must always disable. A released pad stays released through any knob movement.

## Samples, voices and effects

**Cache policy.** Decode the eight selected local files on a loader thread. Validate format, length, frame-count arithmetic and allocation limits before and during decoding. Start with PCM/float WAV and MP3, including variable bit rate. Report unsupported WAV codecs. Convert once to finite float PCM at the negotiated render rate, with an explicit mono fold-down. Check opposite-phase stereo cancellation, MP3 encoder padding and leading silence. A late onset in a file is distinct from trigger delay. Keep trimming opt-in.

At 48 kHz, eight 10-second mono float clips need `8 × 10 × 48,000 × 4 = 15,360,000` bytes (14.65 MiB). Stereo doubles it. Start testing a 64 MiB decoded budget including retired banks and staged replacements. Account separately for decoder scratch and process memory. Show the required space and retain the previous slot on failure. Reject over-budget loads explicitly while the need for long-file streaming is unknown. Warm buffers before publication. On a rate change rebuild from the originals.

**Bounded polyphony.** Start with 32 active voices plus a small fixed reserve for short fades. Each trigger takes a free cursor over immutable PCM. Otherwise steal a quiet releasing voice, then the oldest tail from the most crowded slot. Protect fresh attacks when possible. Fade stolen tails over roughly 2–5 ms from the reserve. If exhausted, use a bounded de-click ramp and count it. Count steals separately from dropped triggers. Compare same-pad choke for speech with overlap for percussion before committing to a default. Treat 1/64 as a required local rate and stress case. Remote clarity through a voice codec is a separate listening question.

At 120 BPM, eight held pads at 1/64 generate 256 starts/s. One-second tails would need roughly 256 concurrent voices for full overlap. A 32-voice pool could preserve only about 125 ms per voice under uniform stealing. Confirm the musical result and choose the cap using CPU traces. Eight slots do not bound polyphony.

Mix with configurable gains and headroom. Begin with conservative sample levels, a separately metered mic and a bounded zero-lookahead peak guard. Count guard engagement and clips. Reduce gain if sustained attenuation or distortion masks speech. A hard clamp is a final safety measure. Avoid automatic normalization, noise suppression and lookahead latency in the first test.

**V2 only.** Preserve a fractional source cursor per voice. A future bipolar mapping can use a dead zone at 63–64 and scale each half to a chosen semitone range. Draw a bounded random semitone offset independently per start, including repeats. For rate-based pitch the playback increment is `2^((base + random)/12)` for rate-matched PCM. This changes duration and requires anti-alias filtering, particularly upward. Confirm whether tails must track live changes and whether duration must be preserved before adding time stretching. Keep this separate from mic clock correction.

## Thread and lifetime rules

- Use event waits and MMCSS registration for active audio workers. Compare Audio and Pro Audio under load and revert registration on shutdown. Leave game scheduling, system timer resolution and registry settings alone. Windows scheduling is best effort. [Microsoft MMCSS](https://learn.microsoft.com/en-us/windows/win32/procthread/multimedia-class-scheduler-service)
- One consumer owns all voice state. Use separate bounded queues for serialized MIDI and control producers. Use a single-producer queue only where serialization is guaranteed, otherwise a bounded multi-producer ingress. Publish with release/acquire ordering and verify required atomics are lock-free. Limit events processed per render pass. Reserve space for releases. On overflow signal an independent panic epoch, discard the stale generation and clear held states. Keep mute independent of queue capacity.
- Publish a fully prepared immutable bank at a block boundary. Active voices retain their generation until completion. Acknowledge retirement to the loader only after the last cursor is gone. Free old buffers there. Bound outstanding generations and defer further loads on the UI side. Avoid final reference destruction on audio threads.
- Preallocate frames, resampler state and trace rings. No disk reads, decoder creation, locks on shared UI state, heap growth, logging, synchronous window messages or per-hit threads on the deadline path. Count failures in memory and drain asynchronously. [PortAudio callback guidance](https://www.portaudio.com/docs/v19-doxydocs/writing_a_callback.html)

## Plain Windows configuration

Use a modeless native dialog. Each of eight rows has file picker, mapped note, Learn, level and readiness status. A second group holds MIDI port, CC assignments, BPM, physical mic, cable playback, mic level and arm/mute. Show the expected game recording device in read-only text and expose a panic button. Accessible labels, keyboard navigation and plain error text matter more than animated meters. A notification-area menu offers show, mute, stop samples and exit. Distinguish hiding from quitting and show when the board is routing speech. No service, network calls, telemetry, account, ads or automatic startup required. [Windows controls](https://learn.microsoft.com/en-us/windows/win32/controls/individual-control-info) · [Notification area](https://learn.microsoft.com/en-us/windows/win32/shell/notification-area)

Store a versioned user file under `%LOCALAPPDATA%\MidiSoundboard`. A small UTF-8 JSON document via an existing checked parser is sufficient. Include device identity hints, stable endpoint IDs, paths, gains, channel/note and CC assignments, tempo and approved timing preferences. Start unarmed with roll off. Never persist live pad state. Validate and migrate known schemas, preserve unknown newer files and allow read-only recovery. Write a same-directory temporary file, flush, close and replace with backup. Handle first creation separately, prevent conflicting writers and test interrupted saves. Missing samples disable only their rows. Moving a device must never retarget a live mic silently. [Known folders](https://learn.microsoft.com/en-us/windows/win32/shell/knownfolderid) · [ReplaceFileW and its failure modes](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-replacefilew)
