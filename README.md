# fjaru-nam

A stereo Neural Amp Modeler loader (VST3, Windows). NAM loaders like the official one sum to mono;
this one runs each model twice, one copy per channel (dual mono), so a stereo synth or bus keeps
its width through the amp. Two models per stage (A and B) to blend or split across the sides,
four stages in a chain, a cab IR per stage. Loads NAM A2 files (Full and Lite in one) and older
A1 files through [NeuralAmpModelerCore](https://github.com/sdatkinson/NeuralAmpModelerCore) (MIT).

![fjaru-nam: the rack with models A and B and a cab, the DRIVE tiles, the input EQ, TONE](docs/screenshot.png)

**Listen:** [nam-example.mp3](docs/nam-example.mp3) (29 s). A stereo riff dry, then through a
eurorack folder model (0:04), a plasma tube model with CRACKLE off (0:10), the same with CRACKLE at
150 % (0:16: the arc's fizz back), then SPLIT, the folder on the left and the plasma on the right
(0:22). Rendered by `tests/RenderExample.cpp` through the plugin itself, with models captured from
the user's own modules (nam-capture).

## Playing it

- **Stages:** the tabs 1-4 in the header. Left click shows a stage, right click turns it on / off
  (only stage 1 is on in a new instance; an off stage costs nothing). Each stage feeds the next.
- **The rack (AMPS):** model A, model B, CAB (an impulse response .wav). Click a strip: pick a file;
  drop a file on it; wheel over it: the next / previous file in the folder; right click: unload.
  Every file is also stored in the session, so a moved or deleted file still plays (STORED).
- **DRIVE:** DRIVE; WIDTH (up / down: a tone tilt opposite per side; across: BIAS, the drive per
  side); BLEND (A to B; across: SPLIT, A to one side and B to the other); FOLLOW (the drive follows
  the playing; across: SPEED); GATE; WET; SIZE (LITE / FULL); L/R or M/S.
- **IN EQ:** the stage's input EQ, up to 8 bands plus high- and low-pass, with a spectrum.
- **TONE:** BASS, MID, TREBLE after the amps; CRACKLE; GAIN (up to +100 dB into a soft clipper,
  so it gets fuzzier, never just louder).
- **CRACKLE:** for "wild" modules (a plasma tube) whose randomness a model averages away. A model
  that carries a crackle profile (its strip says CRACKLE) gets its random part back: the arc
  striking and sputtering, more often the harder it is played. 0 (the default) to 300 %. Profiles
  come from the capture tools (nam-capture's `crackle`; its training saves one by itself).
- **Column:** MIX, OUT, LIMIT, DELTA, NORM (every model at the same loudness).
- **Dice:** ROLL rolls the shown stage and picks another model from model A's folder.

## Install

Download the zip from [Releases](../../releases), unzip `fjaru-nam.vst3` into
`C:\Program Files\Common Files\VST3`. The number after the name in the plugin (e.g. 2612181) is
its version: year, month, day, and that day's build. Models run at 48 kHz.

## Build

Needs the shared interface kit [fjaru-ui](https://github.com/fjaru/fjaru-ui) next to this folder, and the submodules.

```bash
git submodule update --init --recursive   # JUCE, NeuralAmpModelerCore (+ Eigen)
scripts/build-win.sh                      # Windows VST3 (MSVC, from WSL), installs to Common Files\VST3
cmake -S . -B build-snap -G Ninja -DCMAKE_BUILD_TYPE=Release && ninja -C build-snap
build-snap/fjaru_editor_snapshot <scratch-dir>              # checks + PNG snapshots (exit code = failures)
build-snap/nam_render_example <out.wav> <A.nam> <B.nam>     # the sound example
build-snap/fjaru_nam_render <out-dir> <model.nam> [...]     # dual-mono render + CPU cost
build-snap/fjaru_nam_process <model.nam> <in.f32> <out.f32> # a signal through a model, offline
```

## Releasing

Bump `FJARU_VERSION` in `CMakeLists.txt` (year month day + that day's count), commit, then
`scripts/release.sh "what changed"`: builds, zips, tags and creates the GitHub Release.

The design and its decisions: [DESIGN.md](DESIGN.md).

## Licence

The code is under **0BSD** ([LICENSE](LICENSE)): no rights reserved, use it any way you like. The
built plugin also includes JUCE, which is free under the AGPLv3; what that means, and the work this
builds on: [CREDITS.md](CREDITS.md).
