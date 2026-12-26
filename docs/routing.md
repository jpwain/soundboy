# 1 · Getting the mix into the game

[Overview](README.md) · [Test protocol](validation.md)

## Start at the receiving end

A game needs to **record** the final mix. In Windows Core Audio, MMDevice enumerates endpoints and WASAPI transfers packets through them. Loopback lets a client read audio already going to a render endpoint. Even process-specific loopback is a capture source for the caller. I found no documented way in these client APIs to publish an arbitrary PCM stream as a new recording device for another program. This conclusion is limited to these client APIs. [WASAPI](https://learn.microsoft.com/en-us/windows/win32/coreaudio/wasapi) · [Loopback](https://learn.microsoft.com/en-us/windows/win32/coreaudio/loopback-recording) · [Application loopback sample](https://learn.microsoft.com/en-us/samples/microsoft/windows-classic-samples/applicationloopbackaudio-sample/)

Proposed signal path, with independent clocks marked A and B.

```text
physical mic (capture A) → mono FIFO → adaptive rate conversion → mic gain ─┐
                                                                           ├→ peak guard
Akai → events → frame scheduler → cached voices (render clock B) → pad bus ─┘      │
                                                                                 ↓
                                                 CABLE Input (Windows playback B)
                                                         ↓ vendor driver
                                                CABLE Output (Windows recording)
                                                         ↓ game capture, PTT, codec
                                                    server → remote listener

game audio + remote players → normal headphones       [separate playback endpoint]
```

The driver names are from the **cable's** perspective. Its Input accepts playback and its Output supplies recording. Pin the board to the physical mic by ID even if the system default mic becomes the virtual endpoint. Capturing the virtual return can feed the mix back into itself. Keep Windows playback and communications playback on headphones. [VB-Audio routing](https://vb-audio.com/Cable/) · [Windows endpoint IDs](https://learn.microsoft.com/en-us/windows/win32/coreaudio/endpoint-id-strings)

> [!WARNING]
> VB-Audio’s own manual warns that on Windows 10 and later the last installed audio driver can become the default. If CABLE Input becomes default **playback**, “you will not hear any sound anymore.” If CABLE Output becomes default **recording**, every default-following capture app hears the cable. Gate A inventory must photograph defaults **before** install, not only after reboot.

## Routing comparison

| Route and owner of the mix | Strength | Costs, evidence and disposition |
|---|---|---|
| App → VB-CABLE | One external driver, no separate mixer UI in normal operation. App owns gain, mute, diagnostics and repeat timing. | Vendor specifies admin install and reboot. Latency depends on both clients and internal buffering. If the board stops, the cable may go silent. First general candidate. [Install and formats](https://vb-audio.com/Cable/) · [Manual pp. 6–15](https://vb-audio.com/Cable/VBCABLE_ReferenceManual.pdf#page=6) |
| App → Eugene Muzychenko's Virtual Audio Cable (VAC) | Same app boundary. Test the full version's microphone line option if an application filters ordinary line inputs. | A separate product. Lite is private home, non-income use, one cable, up to 48 kHz/16-bit/stereo with client and endpoint limits. Trial restrictions can contaminate listening tests. Neither a nominal rate nor a driver clock setting establishes synchronization to the physical mic. [Edition limits](https://vac.muzychenko.net/en/download.htm) · [Clock FAQ](https://vac.muzychenko.net/en/manual/faq.htm) |
| Voicemeeter Standard owns the mix | Send samples only to its dedicated virtual input. Route that strip and the hardware mic to B, record Out B1. A1 supplies the engine clock. The mic path can stay up when the board exits. | Another running application, buffers, persistent routing and an A1 dependency. Keep game playback off the B bus. Disable mic monitoring unless requested. Verify actual names on the installed version. [A1 configuration](https://vb-audio.com/Voicemeeter/) · [B1 device mapping](https://voicemeeter.com/voicemeeter-updates-february-2024/) |
| Interface's built-in loopback mix | If the interface can combine a spare playback pair and its mic into a Windows recording pair, the app can be render-only. Potentially one hardware clock. | Model-specific. Check Windows visibility outside ASIO and independent channel selection. A USB headset mic may be outside that mixer. A mirror of all desktop audio fails isolation. [Focusrite routing](https://support.focusrite.com/hc/en-gb/articles/13229216604562-How-to-use-Loopback-in-Focusrite-Control-2) |
| Windows “Listen to this device” → cable plus sample player → same cable | Quick routing experiment with existing tools and no app. Windows forwards the mic and mixes the shared streams. | System setting can persist, forward speech outside the board's mute control, introduce delay or double the mic. Use only during setup testing and restore. [Soundux 0.2.7 setup](https://github.com/Soundux/Soundux/blob/0.2.7/src/helper/audio/windows/winsound.cpp#L350-L398) |
| Stereo Mix or desktop loopback | Useful for diagnosis on machines exposing a recording endpoint for the hardware mix. | Stereo Mix availability is device-dependent. Capturing the desktop risks rebroadcasting teammates and notifications. Reject unless the signal is independently isolated. [Microsoft hardware loopback notes](https://learn.microsoft.com/en-us/windows/win32/coreaudio/loopback-recording) |
| AudioGraph, XAudio2, ASIO or exclusive WASAPI alone | Alternative mixing, device access or lower latency in some configurations. | AudioGraph connects nodes to existing devices. ASIO needs a compatible driver. Exclusive streams can deny other clients access to the same endpoint. None of these choices by itself supplies the required recording pair. [Audio graphs](https://learn.microsoft.com/en-us/windows/apps/develop/media-authoring-processing/audio-graphs) · [Low latency audio](https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/low-latency-audio) · [Exclusive streams](https://learn.microsoft.com/en-us/windows/win32/coreaudio/exclusive-mode-streams) |
| A recording-device effect or a new driver | Can integrate more deeply with Windows. | An APO processes an endpoint's signal and requires deployment/registration with that path. It doesn't inherently supply a new selectable endpoint. An open driver project exposing a speaker and mic still needs verified signal transfer, signing and maintenance. Defer both. [APO architecture](https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/audio-processing-object-architecture) · [VirtualDrivers project](https://github.com/VirtualDrivers/Virtual-Audio-Driver) |

> [!NOTE]
> Contrarian: Soundpad’s published model is exactly an APO on the existing recording device, so voice apps keep using the physical mic. The dossier is right that an APO is a driver project with signing and registration cost. It is wrong to treat “no new selectable endpoint” as a reason to defer APOs **if** TF2 cannot select endpoints. In that world, injecting into the current default mic is the feature, and a new cable endpoint is the workaround.
>
> Also missing from prior art: years of TF2 “micspam” setups already use VB-CABLE plus **Default Device**, not Default Communication Device. That is anecdotal, not Valve documentation, but it is the hypothesis Gate A should try first.

> [!CAUTION]
> VAC Lite’s published table lists **maximum clients = 1** and “no multi-client support,” while the feature notes say one stream **at each cable side**. Those two statements are not the same. If Lite allows only one client total, the board cannot render while TF2 captures. Confirm on the installed Lite build before using it as the “second cable.” Trial remains unusable for listening tests after 30 minutes because of the voice reminder.
>
> Current VB-CABLE Windows pack on the vendor page is Pack 46 (November 2026), not the 2015 Pack 43 still linked as “old package.” Older packs have been blocked by Memory Integrity. Gate A should pin Pack 46, record the catalog signature, and refuse any install that needs Memory Integrity turned off.

### Driver distribution is part of operability

Microsoft's [SysVAD sample](https://learn.microsoft.com/en-us/samples/microsoft/windows-driver-samples/sysvad-virtual-audio-device-driver-sample/) is a driver-development example. Shipping a maintained cable would also entail real data transport, clock and format contracts, power/PnP behavior, INF packaging, testing across updates and uninstall recovery. New kernel drivers face Microsoft signing policy. Microsoft describes attestation as a testing path with an EV certificate requirement and excludes it from retail Windows Update. Plan for Partner Center, HLK testing and the Windows Hardware Compatibility Program for that distribution channel. [Driver policy](https://learn.microsoft.com/en-us/windows-hardware/drivers/install/kernel-mode-code-signing-policy--windows-vista-and-later-) · [Signing options](https://learn.microsoft.com/en-us/windows-hardware/drivers/dashboard/driver-signing-offerings)

For the experiment, have the owner install a vendor package separately. Record version, architecture, publisher, catalog signature and device status on the target PC. Verify with Secure Boot and Memory Integrity in their normal enabled configuration. Reject a package requiring test mode or weaker security. Check upgrade, rollback and post-reboot defaults. Run the board unelevated. Never uninstall a shared driver when removing the board. [Distribution terms](components.md#distribution-checklist)

## WASAPI stream contract

**Documented constraints.** Shared mode permits coexistence. On each endpoint query the mix format, then ask `IAudioClient3::GetSharedModeEnginePeriod` for default, fundamental, minimum and maximum for that format and client properties. A legal period is a multiple of the fundamental within the returned range. Format and periodicity can be locked. Microsoft explicitly ties small buffers to driver support. [Period query](https://learn.microsoft.com/en-us/windows/win32/api/audioclient/nf-audioclient-iaudioclient3-getsharedmodeengineperiod) · [Shared initialization and errors](https://learn.microsoft.com/en-us/windows/win32/api/audioclient/nf-audioclient-iaudioclient3-initializesharedaudiostream) · [Low latency guidance](https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/low-latency-audio)

**Proposed startup and steady state**

1. Enumerate active capture and render endpoints by direction. Store opaque IDs plus friendly labels. Require explicit physical mic and cable playback choices. Show the paired recording endpoint to verify in the game. Do not infer pairing from a substring. Check [desktop microphone access](https://support.microsoft.com/en-us/windows/privacy/turn-on-app-permissions-for-your-microphone-in-windows).
2. Use COM-initialized owner threads. Start with each endpoint's shared mix format. Prefer a consistent 48 kHz cable path when supported. Convert mic channel layout and sample type explicitly and resample as needed. Use the negotiated render rate for scheduling. For stereo, duplicate the mono program at controlled gain. Reject an unknown multichannel layout pending channel selection. Test channel summation at the receiver.

> [!IMPORTANT]
> Several independent TF2 reports claim the game captures **left channel only** and drops the right, rather than downmixing. That is unverified on the target build, but it is cheap to test in Gate A: send a left-only click, a right-only click, and a dual-mono click. If TF2 is left-only, “duplicate the mono program” is required, and a cable left in a stereo Windows format with energy only on the right would look like a routing failure.

3. Baseline default shared event mode, then try legal shorter periods independently. If locked, inspect the current shared format and period, recreate the client and match them or fall back to ordinary shared `IAudioClient::Initialize` with event callbacks. Log HRESULT, requested and effective period, actual buffer size and observed wake intervals. A 240-frame **period** at 48 kHz means a 5 ms wake cadence. It says little about total delay.
4. Register events before starting. Pre-fill render with silence. On each render wake, get writable frames from buffer capacity minus current padding. Write only valid space, with explicit silence when idle. Measure queued frames and test reduced prefill only if it buys delay without starvation. Keep the stream running while armed. [Shared event example](https://learn.microsoft.com/en-us/windows/win32/coreaudio/rendersharedeventdriven) · [Padding semantics](https://learn.microsoft.com/en-us/windows/win32/api/audioclient/nf-audioclient-iaudioclient-getcurrentpadding)
5. Capture drains available packets, copies the valid frames into a bounded single-producer/single-consumer FIFO and releases each packet promptly on the same thread. Treat SILENT as zeros, count DATA_DISCONTINUITY and ignore invalid timestamps on TIMESTAMP_ERROR. Separate startup flags from steady state. Render never waits for capture. [Capture packet contract](https://learn.microsoft.com/en-us/windows/win32/api/audioclient/nf-audioclient-iaudiocaptureclient-getbuffer) · [Flags](https://learn.microsoft.com/en-us/windows/win32/api/audioclient/ne-audioclient-_audclnt_bufferflags)

### Two buffers worth measuring separately

**Inside the cable.** The vendor distinguishes allocated Max Latency from a live latency setting. Revision 3 illustrates 7,168 samples and suggests sizing Max Latency at three times the largest observed client buffer for equal rates. At 48 kHz, 7,168 frames represent about 149 ms of capacity, and a 512-frame maximum suggests 1,536 frames or 32 ms. Neither number measures the actual trip through the driver. Check the installed revision and internal rate. For differing rates convert each client buffer duration to internal frames before applying the rule. Run the actual game while reading statistics. Sweep the live setting conservatively and restore it on glitches. [VB-CABLE manual pp. 10–15](https://vb-audio.com/Cable/VBCABLE_ReferenceManual.pdf#page=10)

**Between mic and render.** Independent nominal 48 kHz clocks can advance at different rates. A hypothetical 100 ppm difference moves 4.8 frames/s. A FIFO with 480 frames of margin hits a boundary in about 100 seconds under constant uncorrected skew. A larger FIFO buys time and increases speech delay. One fixed 44.1→48 kHz conversion handles nominal mismatch only. [VAC's discussion of independent clocks](https://vac.muzychenko.net/en/manual/faq.htm)

> [!NOTE]
> The 100 ppm / 4.8 frames/s / ~100 s arithmetic is consistent. VAC’s FAQ also says dynamic cable clock adjustment is currently supported only by VAC’s Audio Repeater, so a VAC cable does not by itself lock to the physical mic. That supports the dossier’s “cable clock setting is not mic sync” claim.

Proposed control loop, to validate on hardware:

- Render is master. Size in **mic frames**. Begin with a target of roughly two observed capture packets plus resampler history, enough for one render request. Reserve several packets of headroom. Reduce the target only after measuring wake jitter. Start samples immediately even during mic priming.
- At a consistent point in render, smooth FIFO fill over many packets. Let error be smoothed fill minus target. Every roughly 100 ms adjust input frames consumed per output frame from `Fmic / Frender` by a small proportional term plus bounded integral of error. Positive error means consume faster. Start with a ±500 ppm correction limit, slew slowly and limit integral windup. These are experimental settings. Check the resampler's ratio convention.
- Compare fill slope with valid device-position versus performance-counter slopes over seconds. Normalize clock units by the reported frequency. Exclude gaps, resets and bad timestamps. A steady offset calls for rate correction. A single late callback calls for buffer margin. [IAudioClock position](https://learn.microsoft.com/en-us/windows/win32/api/audioclient/nf-audioclient-iaudioclock-getposition)
- On starvation fade mic to zero and reprime. On overflow discard stale mic audio via the reader, reset controller and resampler history and fade back in. Count each incident. Persistent saturation means diagnose format, clock or overload, then try an external mixer. Never let speech backlog grow, replay old speech or stretch the samples to chase the mic.
- Windows also offers `IAudioClockAdjustment` on a rate-adjustable shared render stream. Changing the entire program's rate would couple pad timing to mic drift. Prefer independent mic conversion. [Stream flag restrictions](https://learn.microsoft.com/en-us/windows/win32/coreaudio/audclnt-streamflags-xxx-constants)

## Failure and privacy behavior

Use endpoint notifications only to signal the control thread. For invalidation, sleep/resume, format change or service restart, stop affected workers, release on their owners, invalidate old generations and retry the same IDs with bounded backoff. Re-query formats and rebuild caches if required. On ambiguous IDs require reselection. A lost mic visibly mutes speech and stops sample output until acknowledged. A lost destination disarms transmission, clears queued playback and never falls through to speakers. Avoid automatic unmute after an unexpected route change. [IMMNotificationClient](https://learn.microsoft.com/en-us/windows/win32/api/mmdeviceapi/nn-mmdeviceapi-immnotificationclient) · [Invalid-device recovery](https://learn.microsoft.com/en-us/windows/win32/coreaudio/recovering-from-an-invalid-device-error)

A cable is shared. Another program can record it or send audio to it. Game push-to-talk limits the game, while other programs can still read the live mix. Display armed/muted state, provide an immediate all-output mute, release mic access when disarmed and test for leakage. Never silently change system defaults. When using an external mixer its mic mute is independent. Explain this in setup.

## What is known about Steam and TF2

Steam Support documents input choice for Steam Chat. Steamworks lets games control voice capture and push-to-talk timing. Valve documented server-dependent codec selection and later announced a switch to Steam Voice with Opus as the default. The public Source SDK exposes voice status and tweak interfaces. These sources do **not** settle current TF2 endpoint precedence, hot switching, processing or effective speech bandwidth. [Steam Support](https://help.steampowered.com/en/faqs/view/1E45-57ED-9153-7EF4) · [Steam Voice API](https://partner.steamgames.com/doc/features/voice) · [TF2 server options](https://www.teamfortress.com/post.php?id=27507) · [TF2 default change](https://www.teamfortress.com/post.php?id=33661) · [Valve SDK interface](https://github.com/ValveSoftware/source-sdk-2013/blob/master/src/public/cdll_int.h#L358-L361)

> [!WARNING]
> The dossier is right that Valve has not published a TF2 device-precedence spec. It understates the public evidence that does exist:
>
> - TF2 Options → Voice has Enable voice, volumes, and Test Microphone. Recent player guides report **no input device selector**.
> - Troubleshooting threads tell players to change the **Windows default input**.
> - After the 2024 64-bit client, [Source-1-Games#5924](https://github.com/ValveSoftware/source-1-games/issues/5924) reports that changing the Windows default does **not** retarget TF2 until `snd_restart` or an in-game audio restart. Capture-init failures are still being reported on the x64 client.
> - An open 2026 request, [Source-1-Games#8189](https://github.com/ValveSoftware/source-1-games/issues/8189), asks for a communications-device option, which implies TF2 is not already using that role for voice.
>
> Working hypothesis for Gate A: TF2 captures the Windows **default recording** device as it existed when capture started. Steam Chat selection is a separate path. Record `tf_win64.exe` versus `tf.exe`, and whether a running client follows a default change.

> [!CAUTION]
> Bandwidth is less unknown than this section implies. The 20 October 2017 TF2 notes say the default codec became Steam Voice with Opus. Later client logs have printed a 24 kHz Steam voice rate, which is a 12 kHz ceiling. Community servers can still set `sv_voicecodec` to CELT variants. Gate A should record the server codec and listen to a click, a spoken clip, and a bright sample after encode. A 48 kHz local mix does not survive that path intact.
>
> Also record `voice_buffer_ms` (published default 100), `voice_maxgain`, `voice_scale`, and whether quiet tails disappear. Player reports describe gating of quiet passages and compression of loud ones. Those reports are not measurements, but they belong in the Gate A script.

Test game, Steam Chat, Windows default recording and default communications choices separately. Windows distinguishes roles. A successful Steam mic test alone cannot certify TF2. Use the [controlled game matrix](validation.md#gate-a--no-code-route-test), record selection after restart and restore the user's settings. [Windows device roles](https://learn.microsoft.com/en-us/windows/win32/api/mmdeviceapi/ne-mmdeviceapi-erole)

> [!IMPORTANT]
> Add three trials the matrix currently lacks: Windows 11 per-app input override for TF2, exclusive-mode checkbox on the physical mic and on CABLE Output, and a running-client default change without restart. If per-app routing works, the “least invasive” result may not be a global default change. If it does not, say so explicitly.
