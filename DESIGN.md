# fjaru-nam — design (approved 2026-12-17; phase 1, concept, built)

## 1. The idea
A Neural Amp Modeler loader that is **stereo**: two copies of the model, one per channel (dual mono),
so a stereo synth or bus keeps its width through the amp. Gateway / the official NAM plugin sum
L+R to mono first. Loads NAM A2 files (Full + Lite in one slimmable file) and older A1 files
(the engine, NeuralAmpModelerCore 0.7.0, MIT, reads both).

Engine check 2026-12-17 (`tools/NamRender.cpp`, i7-12700K, 128-sample blocks, the user's three
A2 models in E:\NAM): two copies A2-Full ~9.3 % of one core, A2-Lite ~2.0 %. One copy is half that.

## 2. Kind
Effect (from `fjaru-template`). Mod matrix on (rule 14). Starting routes: velocity -> DRIVE (open).

## 3. Sound parameters (all on the one page)
| ID | Name | Unit, range | Default | What it does (the tile's hint) | Taste |
|---|---|---|---|---|---|
| drive | DRIVE | dB, -20..+20 | 0 | how hard the signal hits the amp | rolls |
| spread | SPREAD | dB, 0..12 | 0 | left gets +x/2 dB drive, right -x/2: width from a mono source with one model | rolls low |
| bass | BASS | dB, -12..+12 | 0 | tone after the amp | rolls |
| mid | MID | dB, -12..+12 | 0 | tone after the amp | rolls |
| treble | TREBLE | dB, -12..+12 | 0 | tone after the amp | rolls |
| gate | GATE | dB, -90 (off)..-20 | off | noise gate before the amp, one envelope for both sides | keep default |
| slim | SIZE | Lite..Full (steps at the file's breakpoints) | Full | A2 quality vs CPU | keep default, never on pads |

## 4. The page (setOnePage, no PLAY pads)
- **The rack** (the plugin's own surface, top left, 8 x 6 blocks): three strips, each a tag (L / R / CAB) and the file's name + detail.
  - **L** (main colour): the left amp, a .nam. **R** (second colour): the right amp; "= L" (linked) until it gets its own.
  - **CAB** (user, 2026-12-17): an impulse response .wav after both amps; a mono IR on each side, a stereo IR L / R.
  - Left click: pick a file. A file dropped on a strip loads there (a .wav anywhere: the cab).
  - **Wheel over a strip: next / previous file in the same folder**, wrapping (hover and scroll, no menu).
  - Right click: L unloads (dry passes), R links again, CAB off.
- Tiles beside the rack (section 3): DRIVE, SPREAD (user: yes), BASS, MID, TREBLE, GATE; SIZE as a stepped slider (LITE | FULL).
- Column: MIX, OUT, LIMIT (off), DELTA + **NORM** (on: level matched by the model's loudness, so models swap at the same volume).
- **INPUT EQ** (user, 2026-12-17; the kit's Eq / EqView, built as an optional kit module for other plugins too): 7 x 3 tiles under the tiles, right of the rack (was 8 x 4: too big, user 2026-12-17), before the gate and the amps. Up to 8 bands (click empty adds, drag moves, wheel = Q, Shift + wheel = bell / low shelf / high shelf, double click = 0 dB, right click deletes); HP and LP (24 dB / oct) in the bottom bar: drag or wheel = frequency, right click = on / off, double click = default (20 Hz / 16 kHz). Bands are state (RACK's sibling EQ child), HP / LP host parameters (inEqHpOn, inEqHp, inEqLpOn, inEqLp). Works already (phase 1 exception). Not on the dice.
- Idea, not built: a DRIVE x TONE combi pad.

## 5. Engine notes
- Models load on a background thread, swap into the audio thread lock-free (rule 9); SIZE changes rebuild off the audio thread too.
- A2 runs at 48 kHz: at other host rates, resample around the model (as the official plugin does).
- A model with 2 outputs (rare, stereo-trained): open.

## 6. Live readouts
Phase 3.

## 7. Colours
Proposed: Hazard orange `ff6a1f` (main, left) · Cobalt `2f7bff` (second, right / modulation) · Rust `a8380a` · Volt.
(Orange was archived fjaru-ruse's main.)

## 8. Likes and taste
The dice (user, 2026-12-17): ROLL also picks a random .nam from the left amp's folder (Rack, a Macros::Rollable "amp"); back undoes it. R and CAB are not rolled. A like keeps the amp with the sound (rollables are saved in likes).

## 9. Not doing
Training models. Sample-rate conversion of the files themselves.

## 10. Breaks from the rules
- One page, no PLAY pads (user, 2026-12-17).
- No QUALITY / oversampling: the models are fixed at 48 kHz; resampling replaces it.
- No modulation matrix / MOD page (rule 14): one page (as fjaru-verb, fjaru-space).
- No MIDI in (no matrix, no PLAY).
