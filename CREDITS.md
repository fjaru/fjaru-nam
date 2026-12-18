# Credits

fjaru-nam stands on other people's work. Thank you.

- **Neural Amp Modeler** by Steven Atkinson and contributors (https://github.com/sdatkinson):
  - **NeuralAmpModelerCore**, the engine that runs the models (`libs/NeuralAmpModelerCore`): MIT.
  - **AudioDSPTools** (one of its dependencies): MIT.
  - The **neural-amp-modeler** trainer and its `v3_0_0` test signal, which the captures behind
    the example models and CRACKLE's profiles were made with (not part of this repository).
- **Eigen** (linear algebra, through NeuralAmpModelerCore): MPL 2.0.
- **nlohmann/json** by Niels Lohmann (through NeuralAmpModelerCore): MIT.
- **JUCE** (`libs/JUCE`), the framework: AGPLv3 or the JUCE licence (see below).
- **fjaru-ui** (https://github.com/fjaru/fjaru-ui), the shared interface kit (0BSD), and with it:
  - **Rajdhani** font by the Indian Type Foundry: SIL Open Font License 1.1.
  - **ArdourMono** font from the Ardour project, based on Droid Sans Mono (Google): Apache 2.0.
  - `fjaru_vst3_link_abi.h`, shared with fjarudaw (an Ardour fork), keeps Ardour's GPL-2.0-or-later
    header.
  - The VST3 format by Steinberg (its SDK, which JUCE includes): MIT.
- The idea of a stereo, dual-mono NAM loader answers loaders such as the official NAM plugin and
  Gateway, which sum to mono.

Each component's full licence text ships in its own folder (`libs/...`, and fjaru-ui's
`LICENSES/`).

## What this means in practice

The code written for this project is under **0BSD** (`LICENSE`): do anything with it, no
conditions, no credit required, no rights reserved. Copy it, change it, sell it, relicense it.

The one string attached comes from JUCE, which the plugin is built on. JUCE is free to use under
the **AGPLv3** (or under a paid JUCE licence). So a plugin *built* from this code with free JUCE,
including the zips on the Releases page, is covered by the AGPLv3 as a whole: if you release a
modified build, publish its source too. Want no strings at all? Build it with a JUCE licence, or
take the parts you want (the DSP, the ideas) without JUCE: those are 0BSD.
