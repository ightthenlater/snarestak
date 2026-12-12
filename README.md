# shellShoK.vst

**Drum trigger for kick, snare, rack tom and floor tom. Designed by Later Works.**

Put shellShoK on a drum track: it detects every hit, fires up to **four layered one-shots** on each
one (lined up to the sample so nothing phases), and lets you **blend the layers with the original**.
Every hit also goes out as **MIDI**. Pick the drum and the detector, filters, MIDI note and
factory samples all switch to suit it.

![shellShoK.vst](docs/screenshot.png)

**For macOS**: an **Audio Unit** for Logic Pro (and GarageBand, MainStage), a **VST3** for other Mac
DAWs, and a standalone app. Universal build, Apple Silicon + Intel, macOS 11 or later.

---

## Install

1. Download the **shellShoK-mac** artifact from the latest run in the repo's **Actions** tab (or a
   Release). Inside is `shellShoK-0.2.0-mac.pkg`.
2. Double-click it. It isn't notarized by Apple, so the first time macOS blocks it: open
   **System Settings → Privacy & Security**, click **Open Anyway**, and run it again. It installs:
   - `/Library/Audio/Plug-Ins/Components/shellShoK.component` (AU, for Logic)
   - `/Library/Audio/Plug-Ins/VST3/shellShoK.vst3`
   - `/Applications/shellShoK.app`
3. In Logic: **Audio Units → Later Works → shellShoK**. If it's missing, open
   **Logic Pro → Settings → Plug-in Manager** and **Reset & Rescan Selection**.

> Upgrading from SnareStack: shellShoK is a new plugin (new name and IDs), so it installs next to
> SnareStack. Old projects keep using SnareStack; delete `SnareStack.component` / `.vst3` from the
> Plug-Ins folders when you no longer need it.

To build it yourself: `xcode-select --install`, `brew install cmake`, then `./build-mac.sh`
(add `--installer` for a .pkg in `./dist`).

---

## Using it

1. **Pick the drum** (left column, or **W / S**): KICK (C1·36), SNARE (D1·38), RACK TOM (C2·48),
   FLOOR TOM (G1·43). Each preset sets the detection band, sensitivity, floor, retrigger, bleed
   rejection and MIDI note, and loads that drum's **close** one-shot on layer A and **room** one-shot
   on layer B.
2. Play the track and watch the impact display: **LOCKED** + **HIT DETECTED!** on each hit, with violet
   lines on the waveform strip.
3. Press **LEARN** (or **L**) and play ~8 bars: shellShoK sets the Floor from what it hears, just
   under the quiet hits and above the bleed.
4. Fine-tune with the detect knobs if needed:
   - missed quiet hits → **SENS** up or **FLOOR** down
   - triggering on other drums → **FLOOR** up, **KICK REJ** / **HAT REJ** up, or narrow **LO CUT / HI CUT**;
     **LISTEN** lets you hear what the detector hears
   - double triggers → **RETRIG** up
5. **PAYLOAD**: four layers. Click a layer's name to load a file, a factory one-shot or a synth snare,
   or **drag WAVs** onto a layer (dropped onto the DROP WAVS card they fill the next free layer).
   Each layer has **LVL, PIT** (±12 st), **PAN, LEN** (shortens + fades).
6. **BLEND**: **ORIGINAL** vs **SAMPLES**. **DYNAMICS** sets how much the samples follow the
   playing, **ALIGN** nudges the samples ±5 ms, **DRIVE** saturates the samples.
7. **A / B** keeps two complete settings to flip between. **SAVE** stores a preset (with samples) in
   `~/Music/Later Works/shellShoK/Presets`; **Q / E** or ◀ ▶ step through factory + your presets.

**Latency:** shellShoK reports ~25 ms so it can line samples up with the original. Logic compensates
automatically; leave **Low Latency Mode** off while mixing and don't monitor through it while recording.

**MIDI out:** each hit is a note on channel 10 with velocity from the hit's level. Logic and Ableton
don't pass MIDI out of audio effects; Reaper, Bitwig, Cubase and Studio One can (use the VST3).

### Keyboard

| Key | Does |
|---|---|
| W / S | previous / next drum |
| Q / E | previous / next preset |
| L | Learn |

---

## Factory samples

Drop your one-shots into `Samples/` with these names and they're compiled into the plugin
(see `Samples/README.md`):

| Drum | Close (layer A) | Room (layer B) |
|---|---|---|
| Kick | `kick.wav` | `kick_room.wav` |
| Snare | `snare.wav` | `snare_room.wav` |
| Rack tom | `racktom.wav` | `racktom_room.wav` |
| Floor tom | `floortom.wav` | `floortom_room.wav` |

Any slot without a file uses a built-in synthesized sound (shown as SYNTH on the layer).

---

## How the detection works

`Source/TransientDetector.h`, header-only:

1. The input is band-limited (4th-order Low Cut / High Cut, set per drum).
2. Every 2 ms it measures the band's attack energy and compares it with the recent past. Snare uses
   the differenced signal (stick + wires); kick and toms use the band energy compared against the
   loudest point of the last cycle, so a long low ring doesn't retrigger.
3. Energy below and above the band is checked too, so kick/hat bleed is rejected.
4. The onset is refined to the sample and corrected for the filters' delay (tuned per drum), which is
   why the samples land on the original hit.

## Tests

Run on every Mac build (`ctest`), followed by Apple's `auval` and pluginval:

- `tests/detector_test.cpp`: synthetic snare grooves with ghost notes, bleed, rolls, at 44.1/48/96 kHz.
- `tests/host_test.cpp`: the real plugin, per drum preset on tracks with bleed from the other drums.
  Current results: kick, snare and rack tom 15/15 hits, no false triggers, worst timing ≤1.3 ms;
  floor tom 14/15 with worst timing 2.6 ms (see limitations). The original passes through bit-exact,
  dynamics follow the playing (r ≈ 0.99), Align/Drive, user WAVs, Learn, A/B, presets and saved
  projects are checked, and the interface is rendered for each drum.

## Known limitations (v0.2)

- Floor tom: a quiet hit that lands right on the ring of a louder one can be missed, and timing can
  be up to ~3 ms off (it's an ~85 Hz drum: one cycle is 12 ms). Use **ALIGN** if it sounds soft.
- Logic and Ableton can't use the MIDI out (see above).
- User samples are stored as file paths; if you move them the layer shows MISSING.
- One sample per layer (no velocity layers / round robin yet).
- Not notarized by Apple, hence the one-time **Open Anyway** step.

## Licensing

shellShoK's own code is yours. It's built on JUCE (AGPLv3 or commercial JUCE license — fine for
personal use; check JUCE's terms before selling it). The interface fonts (Archivo, Martian Mono,
Big Shoulders, Playfair) are under the SIL Open Font License; their licenses are in
`Resources/Fonts/`. Built-in fallback sounds are synthesized in code.
