// Measures how far apart in time (and polarity) models are: each model hears the same test signal,
// its output is cross-correlated with the first model's. Prints the lag (samples at 48 kHz, + =
// later than the first) and the correlation's sign (polarity). fjaru-nam research, 2026-12-18.
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <random>
#include <vector>

#include "NAM/dsp.h"
#include "NAM/get_dsp.h"

int main (int argc, char** argv)
{
    const int n = 48000, block = 128;
    std::vector<float> in (size_t (n), 0.0f);
    std::mt19937 rng (7);
    std::normal_distribution<float> noise (0.0f, 0.05f);
    // Band-limited noise bursts plus a few plucks: what the amps hear in music.
    for (int i = 0; i < n; ++i)
    {
        const float env = (i % 12000) < 6000 ? 1.0f : 0.0f;
        in[size_t (i)] = env * noise (rng);
    }
    std::vector<std::vector<float>> outs;
    for (int k = 1; k < argc; ++k)
    {
        auto dsp = nam::get_dsp (std::filesystem::path (argv[k]));
        dsp->Reset (48000.0, block);
        std::vector<float> out (size_t (n), 0.0f);
        for (int s = 0; s < n; s += block)
        {
            float* i[] { in.data() + s };
            float* o[] { out.data() + s };
            dsp->process (i, o, block);
        }
        // Without DC, so the correlation is about the waveform.
        double mean = 0;
        for (auto v : out) mean += v;
        mean /= n;
        for (auto& v : out) v -= float (mean);
        outs.push_back (out);
    }
    auto corr = [&] (const std::vector<float>& a, const std::vector<float>& b, int lag) {
        double s = 0, ea = 0, eb = 0;
        for (int i = 2000; i < n - 2000; ++i)
        {
            s += double (a[size_t (i)]) * b[size_t (i + lag)];
            ea += double (a[size_t (i)]) * a[size_t (i)];
            eb += double (b[size_t (i + lag)]) * b[size_t (i + lag)];
        }
        return s / std::sqrt (ea * eb + 1e-20);
    };
    for (size_t k = 0; k < outs.size(); ++k)
    {
        int best = 0;
        double bestC = 0;
        for (int lag = -480; lag <= 480; ++lag)
            if (const double c = corr (outs[0], outs[k], lag); std::abs (c) > std::abs (bestC))
                best = lag, bestC = c;
        std::printf ("%-60s lag %+4d samples (%+.2f ms)  corr %+.2f  at 0: %+.2f\n", std::filesystem::path (argv[k + 1]).filename().string().c_str(), best,
                     best / 48.0, bestC, corr (outs[0], outs[k], 0));
    }
}
