# Scrampler

I made this little guy for those who love sampling but hate getting "stuck" on a sample's original sound. There's a lot of gear out there that can be handy for turning a sample into a certified Original Idea, but not a lot of software tools that are fun, simple, and force you to surrender some control in the name of creativity. No syncing, no editable automation — just try some stuff and see what happens. Feel free to email me/tag me in any ideas you come up with, and feel free to reach out to report bugs or address support topics. Happy scrambling :)

— Jill (whoisjillblutt@gmail.com / @whoisjillblutt)

---

## Download

**[⬇ Download Scrampler v1.0.0 for macOS](https://github.com/whomstve123/scrampler/releases/download/v1.0.0/scrampler-v1.0.0-macos.zip)**

> macOS only for now. Reach out if you'd like a Windows version — I'm happy to build one if there's interest.

---

## Installation

1. **Unzip** the downloaded file and open the folder.
2. **Double-click `install.command`** to run the installer. It will copy the VST3 and AU plugins to the correct system folders and sign them for macOS.
3. **Allow the installer if macOS blocks it.** macOS may show a security warning because the installer isn't from a verified developer. If a pop-up doesn't appear automatically:
   - Open **System Settings → Privacy & Security**
   - Scroll down and click **Allow** next to the blocked item
   - If you see no prompt at all, try right-clicking `install.command` and choosing **Open**, then confirm in the dialog
4. **Restart your DAW** (Ableton, Logic, FL Studio, etc.)
5. **Rescan plugins** if Scrampler doesn't appear automatically in your plugins list.

---

## Plugin Setup

Scrampler generates its own audio from the sample you load into it — it doesn't process input from your mic or other tracks. To **record its output**, you need to route it to a second track.

### Ableton Live

1. Create **two audio tracks**.
2. Place **Scrampler on Track 1**.
3. On **Track 2**, set **"Audio From"** to Track 1 and **"Post FX"** (so you capture Scrampler's processed output, not the raw input).
4. Set Track 2's **Monitor to "Off"**.
5. **Arm Track 2 only** and hit record — Track 1 plays Scrampler live while Track 2 records it.
6. Make sure your **DAW transport is running** (spacebar). Scrampler's own play button won't output sound unless the DAW clock is active.

> **Optional:** Drop your freshly scrambled recording back into Scrampler for extra weirdness.

### Logic Pro

The workflow is essentially the same as Ableton:

1. Create two audio tracks.
2. Place Scrampler on Track 1.
3. On Track 2, set the input source to Track 1 (post-effects).
4. Enable **Input Monitoring** on Track 2 (the **I** button, or use Record Enable).
5. Arm Track 2 and start the transport.

### FL Studio

FL Studio's mixer is always live when the transport is playing, so no arm/monitor step is needed:

1. Place Scrampler on a **Mixer insert**.
2. Route that insert to a second insert via the mixer's routing panel.
3. Record the second insert's output using Edison or a playlist recording track.
4. Hit play — audio is live immediately.

### Standalone App

The download also includes a **standalone version** of Scrampler that works without a DAW. To record its output, use a virtual audio routing tool like **[BlackHole](https://github.com/ExistentialAudio/BlackHole)** to pipe the audio back into your DAW of choice.

---

## How to Use

1. **Drag a sample** (≤ 15 seconds) into the waveform box at the top of the plugin window.
2. **Select a slicing mode:**
   - **Beat** — slices on rhythmic grid divisions. Click Beat more than once to cycle between ¼, ⅛, and ⅓ (triplet) grids.
   - **Transient** — slices at detected transients/hits in the audio.
   - **Random** — slices at random points.
   - **Clear** — removes all slice points.
3. **Hit Scramble** to randomize the playback order of your slices. Hit it again for a new scramble. The glitch animation is just for fun :)
4. **Tweak your slices** using the channel strips that appear below the waveform. Each slice has:
   - **Level** — output volume for that slice
   - **Pitch** — transpose ± 12 semitones
   - **Reverse** — flip the slice backwards
   - **Stretch** — change the playback speed of that slice (0.25× – 4×)
   - **Sends A / B / C / D** — route that slice into the four return effects (see FX tab)
5. **FX tab** — fine-tune the four return effects:
   - **A — Reverb** (room size, damping, mix, shimmer)
   - **B — Delay** (time, feedback, mix, wow/flutter)
   - **C — Chorus** (rate, depth, mix, flanger)
   - **D — Distortion** (drive, tone, mix, bit crush)
6. **SEQ tab** — a drum-machine-style step sequencer. Each step maps to one of your slices (following whatever scramble order is active). You can edit the sequence here, but remember: committing to randomness is the name of the game!

---

## Notes

- Scrampler outputs **stereo audio**. Chorus and delay effects produce stereo spread even from a mono sample.
- The plugin **does not process microphone or track input** — it generates all audio from the loaded sample. There's no feedback risk when using Monitor In / Input Monitoring in your DAW.
- The **DAW transport must be running** for audio to come out. Scrampler's internal play state works alongside the DAW clock, not independently of it.
- Files longer than **15 seconds** will be rejected — trim externally first.

---

## Bugs / Support

Email or tag me: whoisjillblutt@gmail.com / @whoisjillblutt
