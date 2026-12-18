#pragma once

#include <array>
#include <atomic>
#include <memory>
#include <mutex>
#include <vector>

#include <juce_core/juce_core.h>

#include "Crackle.h"

namespace nam
{
class DSP;
}

/** A stage's amps (fjaru-nam): two models, A and B, each as two copies, one per side (dual mono):
    four NAM models at most (A-L, A-R, B-L, B-R; slot = model * 2 + side). Each side hears A and B
    blended by its own weight (setBlend); a model a side does not hear is not run.

    Loading is slow (parsing, building, prewarming), so it happens on the engine's own thread:
    the message thread asks for what should play (request), the loader builds it and hands it to
    the audio thread lock-free. The audio thread swaps at a block boundary with a short fade out
    and in (~3 ms each, no crossfade: the user chose that, 2026-12-18), and passes the old amps
    back to the loader to be freed there. Nothing on the audio thread allocates or waits.

    No model A: that path passes its input through (dry). No model B: B is not heard.

    CRACKLE (Crackle.h): a model whose file has a crackle profile gets its random part back,
    added to its output on each side (driven by that side's input), before NORM and BLEND.

    Alignment (user, 2026-12-18): with A and B both loaded, the loader plays a second of test noise
    through both and cross-correlates them: the later one's lag (up to 2 ms) is matched by delaying
    the earlier one, and B is flipped when it comes out upside down against A, so a blend does not
    comb or cancel. Measured once per load, applied always (also with SPLIT: a centred image). */
class AmpEngine
{
public:
    struct Request
    {
        juce::File a, b;   // an empty file: no model
        float size = 1.0f;      // A2: 0 = Lite, 1 = Full (SetSlimmableSize)
    };

    AmpEngine();
    ~AmpEngine();

    // ---- message thread ---------------------------------------------------------------------
    /** What should play. Only the newest request counts; the same request again does nothing. */
    void request (const Request&);
    /** Is a load running or waiting for the audio thread (tests: wait for it). */
    bool busy() const;
    /** A model's problem (0 = A, 1 = B), for its strip ("" = fine): a file that did not load, a
        wrong sample rate. */
    juce::String problem (int model) const;

    // ---- not concurrent with process() (prepareToPlay) ------------------------------------------
    void prepare (double sampleRate, int maxBlock);

    // ---- audio thread ---------------------------------------------------------------------------
    /** How much of B each side hears (0 = A only, 1 = B only); glides (~20 ms). */
    void setBlend (float left, float right) noexcept { blendTarget = { left, right }; }
    /** CRACKLE: the models' crackle (0 = none, 1 = as measured). */
    void setCrackle (float amount) noexcept { crackleAmount = amount; }
    /** Runs the amps in place on the first 1 or 2 channels (n <= the prepared block size).
        norm: each model brought to normTargetDb by the loudness in its file (NORM); its gain
        changes with the model inside the swap's fade, and glides (~30 ms) when norm flips. */
    void process (float* const* channels, int numChannels, int n, bool norm, float normTargetDb) noexcept;
    /** A slot's model loudness (dB, from the file), or NAN when unknown / no model. */
    float loudness (int slot) const noexcept;
    bool hasAmp (int slot) const noexcept;
    static constexpr int kSlots = 4; // A-L, A-R, B-L, B-R

    /** What the alignment measured for the models playing now (message thread: tests, the hint). */
    struct Alignment
    {
        bool measured = false; // A and B both loaded and alike enough to line up
        int lag = 0;           // samples B is later than A (negative: earlier)
        bool flipped = false;  // B is upside down against A
        float match = 0.0f;    // the correlation lined up (0..1)
    };
    Alignment alignment() const noexcept;
    /** Does model (0 = A, 1 = B) playing now have a crackle profile (message thread: the strips). */
    bool crackles (int model) const noexcept;
    static constexpr double kMaxAlignSeconds = 0.002;
    /** Below this a pair is too unlike to line up (two very different amps): left as they are. */
    static constexpr float kMinMatch = 0.2f;

private:
    struct State;
    class Loader;
    void retire (State*) noexcept;
    void freeTrash(); // the loader thread (and the destructor)

    std::mutex requestMutex; // message thread vs prepareToPlay
    Request last;
    bool hasRequest = false;
    std::unique_ptr<Loader> loader; // last: it stops first
    std::atomic<State*> incoming { nullptr };
    State* current = nullptr;
    // The audio thread's old states, freed by the loader (single producer, single consumer).
    static constexpr int kTrash = 16;
    std::array<std::atomic<State*>, kTrash> trash {};
    double rate = 48000.0;
    int block = 512;
    // The swap's fade: gain 0..1, step per sample; out (-) until 0, then swap, then in (+).
    float fade = 1.0f;
    bool fadingOut = false;
    std::array<float, kSlots> normNow { 1.0f, 1.0f, 1.0f, 1.0f }; // the NORM gain per slot, gliding
    std::array<float, 2> blendTarget {}, blendNow {};              // B's weight per side
    float crackleAmount = 1.0f;
    std::array<crackle::Voice, kSlots> crackleVoices;
    juce::int64 crackleSeed = 1;
    std::vector<float> scratch[kSlots];
    // The alignment's delay lines, one per slot (a path's delay is its model's: State::delay).
    std::array<std::vector<float>, kSlots> rings;
    std::array<int, kSlots> ringAt {};
    std::atomic<State*> shown { nullptr }; // for alignment(): what plays (never freed while playing)

    friend class Loader;
};
