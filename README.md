# fjaru-nam

A stereo Neural Amp Modeler loader (VST3 + Standalone, JUCE, on the `../fjaru-ui` kit). NAM
loaders like Gateway sum to mono; this one runs a model twice, one copy per channel (dual mono),
so a stereo sound stays stereo through the amp. Loads NAM A2 files (Full + Lite) and older A1
files through NeuralAmpModelerCore (MIT, `libs/NeuralAmpModelerCore`). Design: `DESIGN.md`.

One page:
- **Rack** (top left): L amp, R amp ("= L" until it gets its own), CAB (impulse response .wav).
  Click: pick a file. Wheel: next / previous file in the folder. Right click: unload / relink / off.
- **Tiles:** DRIVE, SPREAD, BASS, MID, TREBLE, GATE, SIZE (Lite / Full).
- **Input EQ** (the kit's EQ module): up to 8 bands, high-pass and low-pass.
- **Column:** MIX, OUT, LIMIT, DELTA, NORM.
- **Dice:** rolls the tiles and picks a random amp from the L amp's folder.

Status (2026-12-18): phase 1 (concept). The interface and the input EQ work; the amps, cab,
tone and gate come in phase 2 (grey until then).

## Setup and build

```bash
git submodule update --init --recursive   # JUCE, NeuralAmpModelerCore (+ Eigen, AudioDSPTools)
scripts/build-win.sh                      # Windows VST3 (MSVC, from WSL), installs to Common Files\VST3
cmake -S . -B build-snap -G Ninja -DCMAKE_BUILD_TYPE=Release && ninja -C build-snap
build-snap/fjaru_editor_snapshot <scratch-dir>                       # gesture checks + PNGs
build-snap/fjaru_nam_render <out-dir> <model.nam> [...]              # dual-mono render + CPU cost
```

`../fjaru-ui` must sit next to this folder.
