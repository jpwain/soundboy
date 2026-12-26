# Soundboy

**Windows 11 x64 · PoC 3 · Eight live WAV pads and a configurable mic gate**

Send your mic and effects to VB-CABLE. Choose continuous speech or hold a key to add your voice. Pads work either way. Local monitoring plays just the effects.

[Download Soundboy.exe](https://github.com/jpwain/soundboy/releases/download/v0.3.0-poc.3/Soundboy.exe) · [Prerelease and checksum](https://github.com/jpwain/soundboy/releases/tag/v0.3.0-poc.3) · [Windows builds](https://github.com/jpwain/soundboy/actions/workflows/windows.yml)

Sign in to GitHub with access to this private repository. The EXE runs as a standard user without an installer or separate runtime. This test build is unsigned. Windows security policy may block it. Keep Windows protections enabled.

## Coming from PoC 2.1

Keep your working Windows defaults, cable levels and Steam input. Close the old EXE, launch this one and select your physical mic, cable endpoints and headphones once. The first launch uses **Always on** like 2.1. Soundboy always starts stopped. Check **Voice to cable** before clicking **Start**.

| Voice to cable | What the cable receives while running |
|---|---|
| **Always on** | Voice and pads. Use this for ordinary TF2 push-to-talk. |
| **Hold to talk**, key up | Pads only. |
| **Hold to talk**, key down | Voice and pads. Release to cut the mic while the effect finishes. |
| **Mute mic** or mic gain fully left | Pads only, regardless of mode and key. |

**Hold to talk** defaults to Mouse 4. Choose Mouse 5, middle mouse or a keyboard key in the adjacent list. Changes apply live. The **OPEN**, **CLOSED** and **MUTED** indicators describe the voice path. The raw **Mic input** meter still moves with the gate closed. Release and press again after arming, changing the hold key or unmuting. Press just before speaking and release after the last syllable.

**The hold key works in any focused application**, including while Soundboy is minimized. Soundboy reads the current state of that one control. Windows still delivers the key to TF2, browsers and other apps. Pick a spare control that won't fire another action or be pressed during normal typing. Avoid TF2's existing voice key when using continuous transmission. Choosing the same primary key as the FX shortcut disables that shortcut while in hold mode. Soundboy never hooks a game, sends synthetic input or changes bindings.

## Send effects without holding the TF2 talk key

Soundboy mixes audio into a microphone. TF2 still decides when to transmit it. Steam Chat's **Open Microphone** setting alone doesn't establish continuous in-game transmission. The tested TF2 Voice tab has no always-talk option.

1. **Check the gate outside TF2 first.** Choose **Hold to talk**, leave the key up, select **Edit 1** with **Cow** assigned and click **Start**, then **Record & play back 5 seconds**. Say “closed”, hold your button, say “open”, release and say “closed” again. Only “open” and the automatic cow should play back. Use a low headphone volume. The check stops forwarding, so click **Start** again.
2. In a private game with a willing listener, confirm the [cable isolation test](#is-the-game-hearing-the-cable) using normal TF2 push-to-talk first. Leave Soundboy in **Hold to talk** with the gate closed. If TF2 is picking up your voice with the gate closed, stop here and fix the input path.
3. For a temporary experiment, enable TF2’s developer console in **Options → Keyboard → Advanced** if needed. In the console enter `+voicerecord` once and close it. This asks the game to keep recording. Check with your listener that a pad alone gets through, speech only passes while holding your Soundboy key, and releasing it lets the pad finish. A talk indicator can stay on even in silence. The game may stop transmitting after its normal talk key is released, a map change or a reconnect. This mode needs testing on your game build and server.
4. **Enter `-voicerecord` in the TF2 console to stop** and verify that the talk indicator goes away. Do this before changing devices, switching to **Always on** or leaving the session. Soundboy never issues either command. With continuous game transmission and **Always on** together, your voice is live the entire time. If the command is unavailable or fails, use normal TF2 push-to-talk with Soundboy on **Always on**.

## Play and edit the board

| LPD8 row | Left | | | Right |
|---|---|---|---|---|
| Top | Pad 5 · 40 | Pad 6 · 41 | Pad 7 · 42 | Pad 8 · 43 |
| Bottom | Pad 1 · 36 | Pad 2 · 37 | Pad 3 · 38 | Pad 4 · 39 |

- The first two slots start with **Gaming cow** and **Mic check**. Tap a hardware pad or click a loaded tile while running to play. A click selects that tile too. Each tile lights on a hit. Playing pads stay lit. MIDI leaves the editor selection alone.
- Click **Edit** under any pad to select it silently. Choose **Load WAV**, **Cow**, **Mic check** or **Empty**. Clicking an empty tile also opens the file picker. You can do this during live mixing. Assignment alone never triggers sound. A replacement takes effect on the next hit. The old sound finishes unless you retrigger, empty the slot or use **Stop all effects**. Failed loads and cancellations keep the previous assignment.
- Different pads overlap. Hitting the same pad restarts it. **Pad level** adjusts that one pad on both destinations. **Stop all effects** cuts all tails and keeps the voice route running. **Stop** ends the session.
- **Play pad**, the shortcut and the five-second check target the selected pad. While stopped, choose **F8**, **Alt+S**, **F4**, **Num 0**, **Ctrl+Alt+F8** or **Key off**. The FX shortcut registers only during live playback. A conflict leaves the pads available.
- Load a local mono or stereo WAV at 8–192 kHz. PCM is recommended. Soundboy folds stereo to mono and uses up to the first ten seconds. The two embedded clips were generated with Sound. The five-second check includes about four seconds of the selected clip.
- Soundboy saves paths, per-pad levels, device IDs, MIDI preference, selected pad, gains, mute, voice mode, hold key and shortcut in `%LOCALAPPDATA%\Soundboy\board.dat`. Keep WAVs in place. A missing file leaves that pad silent and marked **Missing WAV**. Use **Load WAV** to repair it. To reset, close Soundboy and rename the settings file. If settings cannot be opened, Soundboy starts with the mic muted and leaves the original file untouched.

## Hear your effects locally

If you already use Soundboy, replace the EXE and keep your existing VB-CABLE and Steam setup. Pick the same physical playback device you use for game audio under **Headphones**. Use headphones at low volume to avoid acoustic feedback. Leave Windows **Listen to this device** off and close Steam’s mic test before checking the local sound.

1. Leave **Monitor effects** checked. Click **Start** and wait for **Live effects only**. Speak without triggering anything. In **Always on**, the mic and mix meters should move while **Effects only** stays silent.
2. Tap a loaded LPD8 pad, press the configured shortcut or click **Play pad**. You should hear the clip locally without holding a talk key. TF2 controls what it transmits as usual.
3. Adjust **Local volume** for headphones and **FX to cable** for the virtual mic. You can change both while running. Turning down **FX to cable** leaves your local sound unchanged. Unchecking **Monitor effects** cuts local playback and leaves the outgoing mix intact. Check it again and trigger a new hit to resume.
4. If you hear an echo only in Steam’s mic test, uncheck **Monitor effects** during that test. Steam plays back the whole microphone mix. The separate **Record & play back 5 seconds** check automatically pauses local monitoring and intentionally replays the full cable recording once.

| Control | Default | Audio affected |
|---|---|---|
| Mic gain | 0 dB | Speech to VB-CABLE |
| FX to cable | −6 dB | Clip to VB-CABLE |
| Monitor effects | On | Live clip to headphones |
| Local volume | −12 dB | Live headphone clip only, up to 0 dB |

If headphones are missing or fail, the cable mixer can still run. Toggle monitoring off and on to retry the same device. For a different device, stop, refresh and reselect. The **Effects only** meter shows software output before the Windows playback volume. It does not indicate whether a peer heard the clip.

## Test your Akai LPD8

1. Connect the controller by USB. Launch the EXE and leave the mixer **stopped**. The **MIDI monitor** opens the LPD8 if Windows lists one uniquely named LPD8 input. Otherwise select it in the MIDI list or click **Rescan** after connecting it.
2. Look for **Listening**. Use **PAD** (note) mode on the LPD8 and tap any pad. The activity light flashes, **Pad hits** increases and **Last hit** shows the channel, note and velocity. The velocity bar holds the last strike after release. No microphone or cable is needed for this check.
3. Use **Edit 1** and assign **Cow**. Choose **Key off** if you want to use just MIDI and the button. Check the audio selectors below, then click **Start**. Tap pad 1. Under **MIDI monitor**, both **MIDI** and **Mixer starts** should increase. The sound goes to the cable and, with monitoring on, your headphones. For an independent cable check, disable local monitoring and use Steam’s mic test with **CABLE Output**.
4. For ordinary TF2 PTT, use **Always on**, hold the game talk key and tap a loaded pad. Keep the key held through the clip. Both effect gains are independent of pad velocity. Positive-velocity notes 36–43 on any channel play the matching slots. Releasing a pad lets the clip finish. The monitor remains available during verification, but manual triggers only play in live mode.

| Observation | What to check |
|---|---|
| No MIDI inputs or no LPD8 | Power alone does not confirm a USB data connection. Use a data cable and a direct USB port, check Windows Device Manager, then click **Rescan**. |
| Port busy | Close the Akai editor, DAW or other MIDI app that might own the device. Rescan and select the input again. |
| Events increase, no pad hits | Look for **CC** or **Program Change** in the log. Select PAD mode and tap a pad. Knobs usually send CC. |
| Pad hits increase, live MIDI stays at zero | Check note 36–43, its assigned WAV and live mixer state. Verification pauses manual hits. |
| Mixer starts increase, no sound in Steam | Check **FX to cable**, the mix meter, both cable endpoints and Steam’s input. Use the isolation check below. |
| Shortcut alone fails | Watch the **Key** counter and shortcut registration result. Test with other keys released first. Additional modifiers can prevent a match. |

**Clear** resets monitor history. **Start** resets live counts. The mixer can combine strikes on one pad arriving within the same render block into one restart. **Stop** ends audio and keeps MIDI monitoring available. Choose **Off** for MIDI input or close the app to release that port. After a disconnect click **Rescan**. No editor or separate MIDI runtime is required.

## First audio test

1. Before installing a driver, note your default recording, playback and communications devices. If needed, install the base [VB-CABLE](https://vb-audio.com/Cable/) package from VB-Audio as administrator and reboot. VB-CABLE is donationware. Please support its author if you find it useful.
2. Check Windows Sound settings after installation. Keep both ordinary and communications playback on your headphones. Soundboy checks for playback defaults pointing to its cable when it starts. Leave **Listen to this device** off. Allow microphone access for desktop apps.
3. Run **Soundboy.exe**. Check the four selectors against the table. Click **Refresh** if you changed devices. Use low headphone volume for the first test.
4. Select **Edit 1**, assign **Cow** and use **Always on** for this test. Click **Start** and check the input meter while speaking. Click **Record & play back 5 seconds** and keep talking. One second into the recording, Soundboy adds a cow moo and a woman saying “I love to play video games.” You should hear both your voice and the sound once during headphone playback. The app stops forwarding before playback and discards the in-memory recording afterward.
5. Click **Start** again for live use. Choose **CABLE Output** as Steam's voice input first. Use the Steam mic test, then a private TF2 session with a consenting listener. Hold your normal talk key and tap pad 1 or **F8**. Keep the talk key held for the full clip. The shortcut triggers the same sound as **Play pad**. It is registered only during live mixing. A shortcut conflict leaves the button available.
6. Click **Stop**, press **Esc** or close the window to end forwarding. Restore any changed voice inputs to the physical mic for normal speech without Soundboy.

| Selector | Choose | Purpose |
|---|---|---|
| Microphone | Physical mic or headset | Live speech |
| Output | CABLE Input (VB-Audio Virtual Cable) | Soundboy plays the mix into this endpoint |
| Cable return | CABLE Output from the same cable | Five-second verification records here |
| Headphones | Physical playback device | Live effects and verification playback |

**Privacy.** The mixer keeps running when minimized. While running, any app recording CABLE Output can hear the mix independently of TF2's push-to-talk state. Avoid sending other audio to CABLE Input. Verification captures everything on that cable. No audio is written to disk by Soundboy. There are no accounts, network requests, telemetry or automatic changes to your audio settings. Stopping, exiting or a crash ends mic forwarding. The selected cable may then be silent.

## Is the game hearing the cable?

1. Select **Cow**, check **Mute mic**, start and verify the local recording. Speak while it records. You should hear just the cow and the line. The mic input meter still moves because it measures the raw capture.
2. Uncheck **Monitor effects** and start again with the same mic mute. In Steam’s mic test, speak a different phrase and trigger the cow. Repeat with a consenting listener in a private TF2 session using ordinary push-to-talk.
3. Hearing your live voice with Soundboy’s mic muted indicates a separate mic path. Recheck the input selection and Windows Listen settings. Hearing the cow alone confirms that the mix reaches the listener. If neither comes through, verify the local cable recording, shortcut status and voice settings separately.
4. Uncheck mute to test both together. In **Hold to talk** mode, also hold your Soundboy key for speech. **Stop** ends forwarding. The checkbox affects only Soundboy’s mix and leaves the system microphone accessible to other apps.

On the original test PC, Steam heard the mix while TF2 still picked up speech with the Soundboy mic muted. Changing Windows recording defaults and adjusting levels together fixed it. In `mmsys.cpl`, check **Recording → CABLE Output** for both **Default Device** and **Default Communication Device**. Inspect **Levels** on both cable endpoints. The tested return had been at 37 with a 15 dB gap between the mix and return peaks. Try 100 on both cable endpoints with headphones turned down and repeat the check. Keep Windows playback on physical headphones. Restart TF2 after a routing change. These defaults also affect other apps.

**Refresh**, **Start** and **Copy diagnostics** check both recording roles and cable levels. Values below 80 prompt a reminder. A lower level may be deliberate. Soundboy only reads these settings.

## Adjusting levels

**Mic input** shows the signal before gain. **Mix output** shows the combined signal going to VB-CABLE. Both meters span −60 to 0 dBFS on a logarithmic scale. The initial mic gain is 0 dB. For quiet speech try +6 dB, then +12 dB if needed. Aim for speech peaks around −12 to −6 dBFS on **Mix output** with no clip playing. Reduce gain if **Peak limited** appears. Boost also brings up background noise. Move any gain slider fully left to silence that source on its own output.

**Copy diagnostics** reports session peaks for raw mic, outgoing effects, local effects and the mix. It also reports the monitor device, stream format, trigger count and any errors. Copy just after the five-second check to include the return peak. Subsequent sessions replace the previous results. MIDI port names, the last eight channel messages, registration results and trigger counts are included. WAV filenames and paths are excluded.

## What to check

- Confirm that holding the talk key carries normal speech and clean test sounds, and that a fresh sound with push-to-talk inactive stays out of the game voice channel. Check that teammates and desktop playback never feed back. Compare against direct mic speech.
- If Steam works but TF2 does not, try the normal input controls available in your build, then the Windows per-app setting if offered. Try the Windows default recording role only if needed. Reopen TF2 after a change. [Detailed device tests](docs/validation.md#isolate-device-selection) cover the fallback order.
- Leave it running for 30 minutes during gameplay. **Copy diagnostics** captures the current or last session as text including device names. Review it before sharing. Note any delay growth, dropouts, distortion, or actions preceding an error. The trigger time ends at audio submission and excludes the cable and remote player.
- If an endpoint disappears, press **Refresh**, reselect and start again. If format initialization fails, try stereo 48 kHz for both cable sides and mono or stereo for the mic. For this probe use the standard VB-CABLE names. The selectors recognize VB-CABLE through endpoint and interface names. No MIDI controller is required.

## Build

With a Visual Studio C++ toolchain, the Windows SDK and a compatible CMake (3.24+ for VS 2022, 4.2+ for VS 2026), run these commands in the project root.

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

The deployable file is `build/Release/Soundboy.exe`. CMake verifies the SHA-256 of the vendored [miniaudio 0.11.26](https://github.com/mackron/miniaudio/tree/0.11.26) header at configure time. Builds require no dependency downloads. Its WAV decoder and sample-rate converter are compiled into the program under MIT-0. Windows APIs provide the audio endpoints, UI and scheduling. On Linux the same CMake project builds the portable mixer, MIDI message decoder and their tests.

GitHub Actions builds pushes to main, pull requests, manual runs and version tags. It tests the mixer, MIDI routing and Windows sample formats, checks DLL imports, exercises the dialog with simulated device choices via `--smoke-test` in isolation and uploads a single EXE. A matching version tag also publishes a prerelease. Windows tests also exercise saving, Unicode paths, locking and invalid settings. The runner cannot certify a real mic, VB-CABLE latency or game behavior.

[Research and roadmap](docs/README.md) · [Audio routing](docs/routing.md) · [Test protocol](docs/validation.md)
