# fjaru-nam — design (approved 2026-12-17; phase 1 built; phase 2, the engine, built 2026-12-18)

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

## 7. Colours and texture
**BLOOD on STATIC** (user, 2026-12-18, after comparing eight textures and six schemes): main deep red
`b3263f` (amp A, values), second bone `e8e2d0` (amp B, the EQ's spectrum, modulation), deep = the red
mixed 45 % into the canvas (`style::dim`), Volt. The texture is fjaru-nam's own STATIC (src/Textures.h:
grain, dots of random size and brightness, density = the level; the file also holds SCAN, HALFTONE,
GRILLE, HATCH from the comparison). Was hazard orange / cobalt / rust on CODEC.

## 8. Likes and taste
The dice (user, 2026-12-17): ROLL also picks a random .nam from the left amp's folder (Rack, a Macros::Rollable "amp"); back undoes it. R and CAB are not rolled. A like keeps the amp with the sound (rollables are saved in likes).

## 9. Not doing
Training models. Sample-rate conversion of the files themselves.

## 10. Breaks from the rules
- One page, no PLAY pads (user, 2026-12-17).
- No QUALITY / oversampling: the models are fixed at 48 kHz; resampling replaces it.
- No modulation matrix / MOD page (rule 14): one page (as fjaru-verb, fjaru-space).
- No MIDI in (no matrix, no PLAY).
- **BLOOD**: the main colour sits near Signal Red (which means clipping) and is a deep shade, not a
  bright (user's choice, 2026-12-18: a darker identity). Clipping still shows as the brighter Signal Red
  (GAIN's corruption runs from the blood red to it).
- **Its own texture** (STATIC, not one of the kit's three).

## Phase 2: the engine (built 2026-12-18)

Signal: input EQ -> GATE (one envelope for both sides, 20 ms hold) -> WIDTH tilt + DRIVE +- BIAS / 2 -> the two
amps (src/AmpEngine: one model copy per side; loads on its own thread, lock-free handoff; a model
switch fades 3 ms out and 3 ms in, no crossfade: user 2026-12-18) with NORM inside (each model to
-18 dB by the loudness in its file) -> BASS / MID / TREBLE (src/Tone: shelf 150 Hz, bell 650 Hz,
shelf 2 kHz) -> CAB (JUCE Convolution, mono IR on both sides, stereo IR L / R, not trimmed) -> kit
MIX / OUT / LIMIT. SIZE reloads the model at LITE or FULL. No resampling: the user runs 48 kHz;
a model whose rate differs says RUNS AT n KHZ ONLY on its strip (red), as does LOAD FAILED / FILE
MISSING. The engine's object files go straight into each binary (static-object registration).

WIDTH (user, 2026-12-18) replaces SPREAD: a super knob. Y = "width", a tone tilt into the amps,
opposite per side (+-12 dB: up = L brighter / R darker, a one-pole split at 700 Hz, highs +t/2,
lows -t/2); X = "bias", the drive tilted L / R (left of centre = the left amp harder). Both neutral
at the centre and only with two channels. The "spread" parameter is gone (it lived one night).

## Stages (user, 2026-12-18)

Four stages in a chain (1 -> 2 -> 3 -> 4), each a tab in the header and its own page: its rack,
its EQ (the stage's input; stage 1's is the plugin's input), its tiles (kit modules "STAGE n",
setNoModuleBar, the tabs call showGroup). Only stage 1 is on in a new instance (stage1On ..
stage4On); right click a tab turns its stage on / off (10 ms fade against the stage's input; off
= skipped, no CPU); left click shows its page; the wheel steps pages. ROLL rolls the shown stage
only (kit: setRollShownModule). MIX / OUT / LIMIT / DELTA / NORM shared, after the chain.
IDs: stage 1 keeps the old ones (drive ..., RACK ampL / ampR / cab, inEq) so older sessions load
into stage 1; stage n: sNdrive ..., sNampL ..., sNEq; host names "1 Drive", "2 Drive" ...

## A / B blend, M/S, FOLLOW, WET (user, 2026-12-18)

The rack's strips are A, B, CAB: R became model B (properties ampL / ampR unchanged). Each stage
runs up to four models (A-L, A-R, B-L, B-R); a model no side hears is not run. Tiles, two rows
beside the rack: DRIVE WIDTH(+BIAS) BLEND(+SPLIT) FOLLOW(+SPEED) GATE WET [SIZE / L/R-M/S stacked],
then BASS MID TREBLE; the EQ moved down to rows 4..9.
- BLEND (Y, 0..100 %): A to B. SPLIT (X, -1..1): right of centre A to the left and B to the
  right, all the way: one model per side whatever BLEND says.
- L/R | M/S ("ms"): encode after the stage EQ, decode after the tone stack, before the cab (10 ms
  glide on a switch). WIDTH, BIAS, SPLIT then tilt middle vs sides.
- FOLLOW (Y, +-12 dB): the drive follows the level (-48..0 dBFS -> 0..1 of the amount), one
  envelope for both sides, before the drive; SPEED (X): attack 1..30 ms, release 40..800 ms.
- WET: the stage against its input (before its EQ), sharing the on / off glide.
Old sessions: no "ab" mark on RACK and a model in ampR -> SPLIT set all the way right (A left,
B right, as the old L / R amps).

## Stored copies (user, 2026-12-18)

Every loaded file is also kept gzip-compressed (base64) in the state's FILES child (key = the RACK
property, name, size, data; ~130 KB a model). On a load each strip plays, in order: the file at
its path; a file of the same name in its old folder or the one above (and their subfolders), the
other strips' folders, or any folder models were ever loaded from (AppData/fjaru/fjaru-nam/
folders.txt), which becomes the new path; the stored copy, written to AppData/fjaru/fjaru-nam/
stored/<hash>/ and marked STORED on the strip; else FILE MISSING. Sessions from before get their
copies stored when they load. Files over 32 MB are not stored.

## A / B alignment (user, 2026-12-18)

With A and B loaded, the loader plays 1 s of noise bursts (0.1 peak) through A-L and B-L,
removes DC and cross-correlates them over +-2 ms; at the best match B's lag is matched by
delaying the earlier model (a small delay line per slot) and B is flipped when the match is
negative. Below a match of 0.2 (two very unlike sounds) nothing is moved. Measured per load
(~0.1 s more loading), applied always while B is loaded. tools/NamAlign.cpp measures files.
Measured on the user's models: lags up to 14 samples (0.3 ms), several pairs upside down.

## Sections and GAIN (user, 2026-12-18)

Title bars (src/SectionBar: panel grey, a main-colour notch, the name; no data codes or hazard
tape, both tried and dropped) over four sections, laid out by NamEditor::layoutSections over the
kit's flow: AMPS (rack, rows 1-6), TONE (row 7; BASS MID TREBLE rows 8-9; GAIN rows 10-11, a wide
slider 8 blocks), DRIVE (tiles rows 1-2), IN EQ (rows 4-11, 16 wide, down to the bottom).
GAIN ("gain", 0..+100 dB): after the gate and the tilt, into a soft clipper (straight to 0.5, a
tanh knee to a ceiling of 1, faded in over the first 6 dB), then DRIVE and the amps. Measured
(tools/NamHot.cpp): past ~+40 dB a model does not distort more, it extrapolates and only gets
louder (+100 dB raw: outputs up to ~8700); the clipper keeps the amps in their captured range.

GAIN's corruption (user, 2026-12-18): by place along the wide slider, nothing at its left end (0 dB), eased, full at its right end (+100 dB), so the higher GAIN the more of it the fill shows; the fill breaks up (the kit's fjaru::ui::Corruption since 2026-12-18, first built here,
a layer over the slider that takes no mouse): a dark red wash, 4 px dot cells flickering (some
hollow, some smeared), torn rows shifted sideways, scan lines; orange toward Signal Red left to
right; denser and brighter with the level of the stage's clipper (NamProcessor::takeClipPeak,
falling over ~150 ms), a slow smoulder when silent. Redrawn each editor frame while corrupted.

## CRACKLE (user, 2026-12-18)

For "wild" modules (a plasma tube) a NAM model learns only the repeatable part; the random part
(the arc striking and sputtering) averages away. nam-capture's `crackle` tool measures it from a
capture's two validation passes (their difference) and writes a profile into the .nam's metadata
("fjaru_crackle"; `train` does so itself when the random part is under 24 dB below the sound), so
it travels with the file and its stored copy. src/Crackle: every 2 ms the arc is lit or out (a
two-state chain); the input's level over the step sets how often it is lit (lit_curve), a lit run
lasts lit_ms on average; lit, a fizz at lit_db +- jitter_db (the measured spectrum, a 65536-sample
loop made at load, random phases); out but driven, a faint glow. Added to each model's output per
side (driven by that side's input) before NORM and BLEND. "crackle" (0..300 %, 100 = as measured;
default 0, user 2026-12-18: turned up by hand) per stage, a tile in TONE after TREBLE; a strip whose model has a profile says CRACKLE.
Measured on the Plasma Drive (medium): real 13.0 dB under the sound, 37 bursts / s; generated
13.3 dB, 41 bursts / s; the user listened to the previews: "sounds about right".

## EQ analyser (user, 2026-12-18; in the kit's EQ)

fjaru::ui::EqView (on by default in the kit since 2026-12-18; showSpectrum (false) leaves it out): the EQ's output (L+R) as a spectrum behind the curve, lit
blocks in the scheme's second colour (cobalt here) from -90 dBFS at the bottom to 0 at the top,
tilted +3 dB / octave around 1 kHz, rising fast, falling ~36 dB/s. Eq keeps a 4096-sample ring
only while analysing (a hidden stage's view switches it off); the view does a 4096-point FFT
(Hann, the kit's own radix-2, no juce_dsp needed) ~30 times a second. Each stage's EQ shows what
goes into that stage's amps.
