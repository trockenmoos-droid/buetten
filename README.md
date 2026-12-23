# BÜTTEN

**A spectral image synth that reads ink drawings like a score.**
VST3 / AU / Standalone · Windows · macOS · Linux · JUCE 8 · C++17 · by trockenmoos

*Bütten* is handmade paper, scooped by hand from the vat, with its torn, deckled
edges. BÜTTEN lays an ink drawing on that paper and plays it: a read head moves across
the sheet from left to right. The height of a mark is its pitch, the amount of ink is its loudness.

- a fine stroke → a single tone
- a broad brush stroke → a band of sound
- a diluted wash → noise around its pitch
- bare paper → silence (or, with a low threshold, the fibres themselves sing)

The idea goes back to Yevgeny Murzin's ANS synthesizer (1958), where composers scratched
sound into black-glass plates. BÜTTEN does the same with ink on paper.

![BÜTTEN reading “Geflecht”](docs/screenshot-geflecht.png)

The read-out is literal. Below are spectrograms of BÜTTEN playing two of its sheets: the
*Choral* sheet (four held chords) and the *Seeufer* sheet (birds, ripples and reeds).
The drawing comes back out of the sound.

![spectrograms](docs/spektrogramm.png)

## Sheets

- **10 ink drawings by Christoph Campregher** (scans): Kreise, Notizen, Herzen,
  Nachtblatt, Tropfen, Saturn, Wirbel, Fenster, Geflecht, Nest
- **8 drawings generated in code:** Seeufer, Grat, Regen, Nebel, Choral, Flechte, Spuren, Moos
- **your own pictures:** PNG / JPG / GIF, via *Bild laden*, a double-click on the sheet, or drag & drop.
  The picture is stored inside your project, so the session still sounds the same when the original file is gone.

## Features (v1.0)

- polyphonic over MIDI (8 voices); the played key transposes the whole sheet (C3 = as drawn)
- read head: free (0.25–120 s per pass) or synced to the song (¼ to 64 bars, locked to the song position),
  forward / backward / pendulum, head width from razor-sharp to smeared, reading range (start / end)
- *Neustart*: every note starts its own read head
- pitch mapping: linear, logarithmic, or quantised to a scale (chromatic, major, minor, Dorian,
  pentatonic, minor pentatonic, whole tone, fifths); lowest pitch and range in octaves
- ink: contrast, threshold (how much of the paper sounds), *Lavierung* (how much wash turns to noise),
  stereo spread, dynamics, *Negativ* (read the paper instead of the ink: for very dark sheets)
- ADSR envelope, multimode filter, reverb, output level with a soft safety limiter
- 24 presets “by trockenmoos”, version number in the interface

## Install (pre-built)

Download the ZIP for your system from the **Releases** page (built automatically by GitHub Actions).

| System | Copy | to |
|---|---|---|
| Windows | `BUETTEN.vst3` | `C:\Program Files\Common Files\VST3\` |
| macOS | `BUETTEN.vst3` | `/Library/Audio/Plug-Ins/VST3/` |
| macOS (Logic, GarageBand) | `BUETTEN.component` | `/Library/Audio/Plug-Ins/Components/` |
| Linux | `BUETTEN.vst3` | `~/.vst3/` |

Rescan plug-ins in your DAW. BÜTTEN appears under *trockenmoos → BUETTEN* (instrument).

**macOS:** the builds are ad-hoc signed, not notarised. If macOS refuses to load the plug-in, run once:

```bash
xattr -cr /Library/Audio/Plug-Ins/VST3/BUETTEN.vst3
xattr -cr /Library/Audio/Plug-Ins/Components/BUETTEN.component
```

## Build from source

CMake ≥ 3.22 and a C++17 compiler. JUCE 8.0.15 is fetched automatically.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target Buetten_VST3
```

Offline tests (all presets, dense images, state round trip, tempo sync, GUI snapshots):
`-DBUETTEN_BUILD_TESTS=ON`, then run `BuettenTests <outDir>` and `BuettenHostCheck BUETTEN.vst3`.

### Adding scans

Put scans into `assets/sheets/` (PNG/JPG) and rebuild: each file becomes a sheet in the menu.
A leading `NN_` in the file name sets the order and is not shown. See `assets/README.md`.

## Credits

Concept, ink drawings, sound design and testing: **Christoph Campregher (trockenmoos)**.
The code was written entirely by Claude (Anthropic) from Christoph's concept, an openly declared AI collaboration.
Built with JUCE. Free plug-in.

The ink drawings in `assets/sheets/` are © Christoph Campregher.

## Licence

BÜTTEN is free software: you can redistribute it and/or modify it under the terms of the **GNU Affero General Public License, version 3**, as published by the Free Software Foundation. See [LICENSE](LICENSE) for the full text.

The plugin is built with [JUCE](https://juce.com), used here under the AGPLv3 arm of its dual licence, together with the Steinberg VST3 SDK that ships with JUCE. Choosing AGPLv3 is what keeps those licences compatible, and it is why the complete source is published here.

It comes with no warranty.
