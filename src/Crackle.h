#pragma once

#include <memory>
#include <vector>

#include <juce_core/juce_core.h>

/** CRACKLE (user, 2026-12-18): what a "wild" module does randomly, which a NAM model averages away
    (a plasma tube's arc: lit or out, its fizz). nam-capture's crackle tool measures it from a
    capture's two validation passes (their difference is the random part) and writes a profile
    into the model's .nam (metadata "fjaru_crackle"), so it travels with the file and its stored
    copy. A model without one makes no crackle.

    The profile: the arc is lit or out, decided every step_ms (2 ms). Lit, its fizz sits at about
    lit_db (+- jitter_db per step) whatever the input; out, a faint glow (glow_db) while driven.
    The input's level (dBFS over the step) sets how often it is lit (lit_curve: input dBFS ->
    share of the time lit), each lit run lasting lit_ms on average (a two-state chain). The fizz:
    white noise shaped by the measured spectrum (third octaves), made once at load as a loop. All
    levels are the model's output's (before NORM), so NORM and BLEND treat it as the model's. */
namespace crackle
{
struct Profile
{
    float stepMs = 2.0f, litDb = -120.0f, glowDb = -120.0f, jitterDb = 0.0f, litMs = 10.0f;
    std::vector<float> curveIn, curveLit; // input dBFS (rising) -> share of the time lit
    std::vector<float> noise;             // the shaped fizz, a loop (power-of-two long), RMS 1
    float litShare (float inDb) const noexcept;
};

/** The profile in a .nam (nullptr: none, or not readable). Slow (parses the file): loader thread. */
std::unique_ptr<Profile> fromModel (const juce::File& nam, double sampleRate);

/** One side of one model: follows its input and adds the crackle to its output. Audio thread. */
class Voice
{
public:
    void reset (juce::int64 seed) noexcept;
    /** in: the model's input; out: the model's output (added to); amount: 1 = as measured. */
    void process (const Profile&, const float* in, float* out, int n, double rate, float amount) noexcept;

private:
    void decide (const Profile&, float inDb) noexcept;
    juce::Random rng;
    bool lit = false;
    float target = 0.0f, gain = 0.0f;
    double sumSq = 0.0;
    int count = 0;
    size_t pos = 0;
};
} // namespace crackle
