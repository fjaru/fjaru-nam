#pragma once

#include <array>
#include <cmath>

#include <juce_core/juce_core.h>

/** BASS / MID / TREBLE after the amps (an amp's tone stack, simplified): a low shelf at 150 Hz,
    a bell at 650 Hz (Q 0.7), a high shelf at 2 kHz, each +-12 dB. The gains glide (~20 ms) and
    the coefficients follow every 16 samples while they move; a band at 0 dB is bypassed. */
class Tone
{
public:
    void prepare (double sampleRate);
    /** Targets in dB. */
    void set (float bassDb, float midDb, float trebleDb) noexcept { target = { bassDb, midDb, trebleDb }; }
    /** In place, the first 1 or 2 channels. */
    void process (float* const* channels, int numChannels, int n) noexcept;

private:
    struct Coeffs
    {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    };
    static Coeffs design (int band, double db, double sampleRate);
    double sr = 48000.0;
    float glide = 0.1f;
    std::array<float, 3> target {}, now {};
    std::array<Coeffs, 3> coeffs {};
    std::array<std::array<std::array<float, 2>, 3>, 2> z {};
};
