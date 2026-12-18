// How models answer an extreme input (fjaru-nam research, 2026-12-18): a guitar-ish signal at
// 0.1 peak, boosted by +0 .. +100 dB (and the same clipped at +-16 first); the output's peak, NaN.
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <vector>

#include "NAM/dsp.h"
#include "NAM/get_dsp.h"

int main (int argc, char** argv)
{
    const int n = 48000, block = 128;
    for (int k = 1; k < argc; ++k)
    {
        std::printf ("%s\n", std::filesystem::path (argv[k]).filename().string().c_str());
        for (int clip = 0; clip < 2; ++clip)
            for (float gainDb : { 0.0f, 20.0f, 40.0f, 60.0f, 80.0f, 100.0f })
            {
                auto dsp = nam::get_dsp (std::filesystem::path (argv[k]));
                dsp->Reset (48000.0, block);
                const float g = std::pow (10.0f, gainDb / 20.0f);
                std::vector<float> in (static_cast<size_t> (n)), out (static_cast<size_t> (n));
                for (int i = 0; i < n; ++i)
                {
                    float x = g * 0.1f * std::sin (6.2831853f * 110.0f * i / 48000.0f) * std::exp (-float (i % 12000) / 4000.0f);
                    if (clip)
                    {
                        const float a = std::abs (x);
                        if (a > 4.0f)
                            x = std::copysign (4.0f + 12.0f * std::tanh ((a - 4.0f) / 12.0f), x);
                    }
                    in[size_t (i)] = x;
                }
                for (int s = 0; s < n; s += block)
                {
                    float* i[] { in.data() + s };
                    float* o[] { out.data() + s };
                    dsp->process (i, o, block);
                }
                float peak = 0;
                bool bad = false;
                for (auto v : out)
                {
                    bad |= ! std::isfinite (v);
                    peak = std::max (peak, std::abs (v));
                }
                std::printf ("  %s +%3.0f dB  out peak %10.3f%s\n", clip ? "clipped" : "raw    ", gainDb, peak, bad ? "  NaN/inf!" : "");
            }
    }
}
