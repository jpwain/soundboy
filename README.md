# Soundboy

**Windows 11 x64 · PoC 1 · Virtual microphone mixer**

Mix a physical microphone and a built-in sound or a local WAV into VB-CABLE. The result is available as a normal recording device to Steam, TF2 or any other voice app. Soundboy does not read, press or modify push-to-talk keys. The Akai LPD8 and multi-pad sample banks come later.

[Download Soundboy.exe](https://github.com/jpwain/soundboy/releases/download/v0.1.1-poc.1/Soundboy.exe) · [Prerelease and checksum](https://github.com/jpwain/soundboy/releases/tag/v0.1.1-poc.1) · [Windows builds](https://github.com/jpwain/soundboy/actions/workflows/windows.yml)

Sign in to GitHub with access to this private repository. The EXE runs as a standard user without an installer or separate runtime. This test build is unsigned. Windows security policy may block it. Keep Windows protections enabled.

## First test

1. Before installing a driver, note your default recording, playback and communications devices. If needed, install the base [VB-CABLE](https://vb-audio.com/Cable/) package from VB-Audio as administrator and reboot. VB-CABLE is donationware. Please support its author if you find it useful.
2. Check Windows Sound settings after installation. Keep both ordinary and communications playback on your headphones. Soundboy checks for playback defaults pointing to its cable when it starts. Leave **Listen to this device** off. Allow microphone access for desktop apps.
3. Run **Soundboy.exe**. Check the four selectors against the table. Click **Refresh** if you changed devices. Use low headphone volume for the first test.
4. Leave **Cow** selected. Click **Start** and check the input meter while speaking. Click **Record & play back 5 seconds** and keep talking. One second into the recording, you should hear a cow moo and a woman say “I love to play video games.” You should hear both your voice and the sound once during headphone playback. The app stops forwarding before playback and discards the in-memory recording afterward.
5. Click **Start** again for live use. Choose **CABLE Output** as Steam's voice input first. Use the Steam mic test, then a private TF2 session with a consenting listener. Hold your normal talk key and tap **F8**. Keep the talk key held for the full clip. The shortcut triggers the same sound as **Play test sound**. It is registered only during live mixing. A shortcut conflict leaves the button available.
6. Click **Stop**, press **Esc** or close the window to end forwarding. Restore any changed voice inputs to the physical mic for normal speech without Soundboy.

| Selector | Choose | Purpose |
|---|---|---|
| Microphone | Physical mic or headset | Live speech |
| Output | CABLE Input (VB-Audio Virtual Cable) | Soundboy plays the mix into this endpoint |
| Cable return | CABLE Output from the same cable | Five-second verification records here |
| Headphones | Physical playback device | Verification playback only |

**Privacy.** The mixer keeps running when minimized. While running, any app recording CABLE Output can hear the mix independently of TF2's push-to-talk state. Avoid sending other audio to CABLE Input. Verification captures everything on that cable. No audio is written to disk by Soundboy. There are no accounts, network requests, telemetry or automatic changes to your audio settings. Stopping, exiting or a crash ends mic forwarding. The selected cable may then be silent.

## Choosing a sound and trigger

While stopped, select **Cow** (3.5 seconds), **Mic check** (spoken count, 3.2 seconds), or **Load WAV**. Both built-ins were generated with Sound and are embedded in the EXE. Choose a local mono or stereo WAV at 8–192 kHz. PCM is recommended. The app loads up to ten seconds from the beginning into memory and mixes stereo to mono. The five-second check captures roughly the first four seconds of a longer clip. Each new trigger restarts the sound. An unreadable or silent file leaves the previous choice in place.

Choose **F8** (default), **Alt+S**, **F4**, **Num 0**, **Ctrl+Alt+F8** or **Button only** while stopped. Pick a key that is free in your game and works with your normal talk key. A modifier used for push-to-talk can change the shortcut Windows sees. **Key busy** means Windows refused the shortcut. Stop to choose another. Choices reset when you exit.

## Is the game hearing the cable?

1. Select **Cow**, check **Mute mic in Soundboy**, start and verify the local recording. Speak while it records. You should hear just the cow and the line. The mic input meter still moves because it measures the raw capture.
2. Start again with the same mute. In Steam’s mic test, speak a different phrase and trigger the cow. Repeat with a consenting listener in a private TF2 session using ordinary push-to-talk.
3. Hearing your live voice with Soundboy’s mic muted indicates a separate mic path. Recheck the input selection and Windows Listen settings. Hearing the cow alone confirms that the mix reaches the listener. If neither comes through, verify the local cable recording, shortcut status and voice settings separately.
4. Uncheck mute to test both together. **Stop** ends forwarding. The checkbox affects only Soundboy’s mix and leaves the system microphone accessible to other apps.

## Adjusting levels

**Mic input** shows the signal before gain. **Mix output** shows the combined signal going to VB-CABLE. Both meters span −60 to 0 dBFS on a logarithmic scale. The mic starts at 0 dB (the old 100% setting). For quiet speech try +6 dB, then +12 dB if needed. Aim for speech peaks around −12 to −6 dBFS on **Mix output** with no clip playing. Reduce gain if **Peak limited** appears. Boost also brings up background noise. The test sound starts at −6 dB. Move either slider fully left to silence that source.

**Copy diagnostics** reports session peaks for raw mic, test sound after gain and mix output. Copy just after the five-second check to include the return peak. Subsequent sessions replace the previous results. WAV filenames and paths are excluded.

## What to check

- Confirm that holding the talk key carries normal speech and clean test sounds, and that a fresh sound with push-to-talk inactive stays local to the cable. Check that teammates and desktop playback never feed back. Compare against direct mic speech.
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

The deployable file is `build/Release/Soundboy.exe`. CMake verifies the SHA-256 of the vendored [miniaudio 0.11.26](https://github.com/mackron/miniaudio/tree/0.11.26) header at configure time. Builds require no dependency downloads. Its WAV decoder and sample-rate converter are compiled into the program under MIT-0. Windows APIs provide the audio endpoints, UI and scheduling. On Linux the same CMake project builds only the portable mixer and tests.

GitHub Actions builds pushes to main, pull requests, manual runs and version tags. It tests the mixer and Windows sample formats, checks DLL imports, exercises the dialog with simulated device choices via `--smoke-test` in isolation and uploads a single EXE. A matching version tag also publishes a prerelease. The runner cannot certify a real mic, VB-CABLE latency or game behavior.

[Research and roadmap](docs/README.md) · [Audio routing](docs/routing.md) · [Test protocol](docs/validation.md)
