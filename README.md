# Soundboy

**Windows 11 x64 · PoC 2.1 · MIDI soundboard with local effects monitoring**

Mix a physical microphone and a built-in sound or a local WAV into VB-CABLE. The result is available as a normal recording device to Steam, TF2 or any other voice app. Soundboy does not read, press or modify push-to-talk keys. Any Akai LPD8 pad can trigger the selected sound. Separate sounds per pad come later.

[Download Soundboy.exe](https://github.com/jpwain/soundboy/releases/download/v0.2.1-poc.2.1/Soundboy.exe) · [Prerelease and checksum](https://github.com/jpwain/soundboy/releases/tag/v0.2.1-poc.2.1) · [Windows builds](https://github.com/jpwain/soundboy/actions/workflows/windows.yml)

Sign in to GitHub with access to this private repository. The EXE runs as a standard user without an installer or separate runtime. This test build is unsigned. Windows security policy may block it. Keep Windows protections enabled.

## Hear your effects locally

If you already use Soundboy, replace the EXE and keep your existing VB-CABLE and Steam setup. Pick the same physical playback device you use for game audio under **Headphones**. Use headphones at low volume to avoid acoustic feedback. Leave Windows **Listen to this device** off and close Steam’s mic test before checking the local sound.

1. Leave **Monitor effects** checked. Click **Start** and wait for **Live effects only**. Speak without triggering anything. The mic and mix meters should move while **Effects only** stays silent.
2. Tap an LPD8 pad, press the configured shortcut or click **Play test sound**. You should hear the selected clip locally without holding a talk key. TF2 controls what it transmits as usual.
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

1. Connect the controller by USB. Launch the EXE and leave the mixer **stopped**. The **MIDI monitor** opens the LPD8 if Windows lists one uniquely named LPD8 input. Otherwise select it in **Input** or click **Rescan** after connecting it.
2. Look for **Listening**. Use **PAD** (note) mode on the LPD8 and tap any pad. The activity light flashes, **Pad hits** increases and **Last hit** shows the channel, note and velocity. The velocity bar holds the last strike after release. No microphone or cable is needed for this check.
3. Select **Cow**, **Mic check** or **Load WAV**. Choose **Key off** if you want to use just MIDI and the button. Check the audio selectors below, then click **Start**. Tap a pad. Under **Live triggers**, both **MIDI** and **Mixer starts** should increase. The sound goes to the cable and, with monitoring on, your headphones. For an independent cable check, disable local monitoring and use Steam’s mic test with **CABLE Output**.
4. With the game focused, hold your usual talk key and tap a pad. Keep the key held through the clip. Both effect gains are independent of pad velocity. Any positive-velocity Note On on any channel restarts that same sound. Releasing a pad lets the clip finish. The monitor remains available during verification, but manual triggers only play in live mode.

| Observation | What to check |
|---|---|
| No MIDI inputs or no LPD8 | Power alone does not confirm a USB data connection. Use a data cable and a direct USB port, check Windows Device Manager, then click **Rescan**. |
| Port busy | Close the Akai editor, DAW or other MIDI app that might own the device. Rescan and select the input again. |
| Events increase, no pad hits | Look for **CC** or **Program Change** in the log. Select PAD mode and tap a pad. Knobs usually send CC. |
| Pad hits increase, live MIDI stays at zero | Check that the mixer is running and outside the five-second verification cycle. |
| Mixer starts increase, no sound in Steam | Check **FX to cable**, the mix meter, both cable endpoints and Steam’s input. Use the isolation check below. |
| Shortcut alone fails | Watch the **Key** counter and shortcut registration result. Test with other keys released first. Additional modifiers can prevent a match. |

**Clear** resets monitor history. **Start** resets live counts. The mixer can combine strikes arriving within the same render block into one restart. **Stop** ends audio and keeps MIDI monitoring available. Choose **Off** for MIDI input or close the app to release that port. After a disconnect click **Rescan**. No editor or separate MIDI runtime is required.

## First audio test

1. Before installing a driver, note your default recording, playback and communications devices. If needed, install the base [VB-CABLE](https://vb-audio.com/Cable/) package from VB-Audio as administrator and reboot. VB-CABLE is donationware. Please support its author if you find it useful.
2. Check Windows Sound settings after installation. Keep both ordinary and communications playback on your headphones. Soundboy checks for playback defaults pointing to its cable when it starts. Leave **Listen to this device** off. Allow microphone access for desktop apps.
3. Run **Soundboy.exe**. Check the four selectors against the table. Click **Refresh** if you changed devices. Use low headphone volume for the first test.
4. Leave **Cow** selected. Click **Start** and check the input meter while speaking. Click **Record & play back 5 seconds** and keep talking. One second into the recording, Soundboy adds a cow moo and a woman saying “I love to play video games.” You should hear both your voice and the sound once during headphone playback. The app stops forwarding before playback and discards the in-memory recording afterward.
5. Click **Start** again for live use. Choose **CABLE Output** as Steam's voice input first. Use the Steam mic test, then a private TF2 session with a consenting listener. Hold your normal talk key and tap a pad or **F8**. Keep the talk key held for the full clip. The shortcut triggers the same sound as **Play test sound**. It is registered only during live mixing. A shortcut conflict leaves the button available.
6. Click **Stop**, press **Esc** or close the window to end forwarding. Restore any changed voice inputs to the physical mic for normal speech without Soundboy.

| Selector | Choose | Purpose |
|---|---|---|
| Microphone | Physical mic or headset | Live speech |
| Output | CABLE Input (VB-Audio Virtual Cable) | Soundboy plays the mix into this endpoint |
| Cable return | CABLE Output from the same cable | Five-second verification records here |
| Headphones | Physical playback device | Live effects and verification playback |

**Privacy.** The mixer keeps running when minimized. While running, any app recording CABLE Output can hear the mix independently of TF2's push-to-talk state. Avoid sending other audio to CABLE Input. Verification captures everything on that cable. No audio is written to disk by Soundboy. There are no accounts, network requests, telemetry or automatic changes to your audio settings. Stopping, exiting or a crash ends mic forwarding. The selected cable may then be silent.

## Choosing a sound and trigger

While stopped, select **Cow** (3.5 seconds), **Mic check** (spoken count, 3.2 seconds), or **Load WAV**. Both built-ins were generated with Sound and are embedded in the EXE. Choose a local mono or stereo WAV at 8–192 kHz. PCM is recommended. The app loads up to ten seconds from the beginning into memory and mixes stereo to mono. The five-second check captures roughly the first four seconds of a longer clip. Each new trigger restarts the sound. An unreadable or silent file leaves the previous choice in place.

Choose **F8** (default), **Alt+S**, **F4**, **Num 0**, **Ctrl+Alt+F8** or **Key off** while stopped. Pick a key that is free in your game and works with your normal talk key. A modifier used for push-to-talk can change the shortcut Windows sees. **Key busy** means Windows refused the shortcut. Stop to choose another. Choices reset when you exit.

## Is the game hearing the cable?

1. Select **Cow**, check **Mute mic in Soundboy**, start and verify the local recording. Speak while it records. You should hear just the cow and the line. The mic input meter still moves because it measures the raw capture.
2. Uncheck **Monitor effects** and start again with the same mic mute. In Steam’s mic test, speak a different phrase and trigger the cow. Repeat with a consenting listener in a private TF2 session using ordinary push-to-talk.
3. Hearing your live voice with Soundboy’s mic muted indicates a separate mic path. Recheck the input selection and Windows Listen settings. Hearing the cow alone confirms that the mix reaches the listener. If neither comes through, verify the local cable recording, shortcut status and voice settings separately.
4. Uncheck mute to test both together. **Stop** ends forwarding. The checkbox affects only Soundboy’s mix and leaves the system microphone accessible to other apps.

## Adjusting levels

**Mic input** shows the signal before gain. **Mix output** shows the combined signal going to VB-CABLE. Both meters span −60 to 0 dBFS on a logarithmic scale. The mic starts at 0 dB (the old 100% setting). For quiet speech try +6 dB, then +12 dB if needed. Aim for speech peaks around −12 to −6 dBFS on **Mix output** with no clip playing. Reduce gain if **Peak limited** appears. Boost also brings up background noise. Move any gain slider fully left to silence that source on its own output.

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

GitHub Actions builds pushes to main, pull requests, manual runs and version tags. It tests the mixer, MIDI routing and Windows sample formats, checks DLL imports, exercises the dialog with simulated device choices via `--smoke-test` in isolation and uploads a single EXE. A matching version tag also publishes a prerelease. The runner cannot certify a real mic, VB-CABLE latency or game behavior.

[Research and roadmap](docs/README.md) · [Audio routing](docs/routing.md) · [Test protocol](docs/validation.md)
