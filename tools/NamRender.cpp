// fjaru-nam engine check: two copies of one .nam model, left and right (dual mono).
// Renders a stereo test signal (different on each side) and reports the CPU cost.
//
// Usage: fjaru_nam_render <out-dir> <model.nam> [...]
// Per model: <name>-full.wav and <name>-lite.wav (stereo, 48 kHz, float), plus timings:
// one copy vs two, A2-Full vs A2-Lite (the slim setting), 128-sample blocks.

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include "NAM/dsp.h"
#include "NAM/get_dsp.h"
#include "NAM/slimmable.h"

namespace fs = std::filesystem;
constexpr double kRate = 48000.0;
constexpr int kBlock = 128;
constexpr double kSeconds = 8.0;

// Plucked saw notes, a different riff on each side, roughly DI-guitar level (peaks ~ -6 dBFS).
static std::vector<float> riff (const std::vector<double>& hz, double step, double offset, double detune)
{
    const auto n = (size_t) (kSeconds * kRate);
    std::vector<float> out (n, 0.0f);
    double phase = 0.0, phase2 = 0.0;
    for (size_t i = 0; i < n; ++i)
    {
        const double t = i / kRate + offset;
        const auto k = (size_t) std::floor (t / step);
        const double age = t - k * step;
        const double f = hz[k % hz.size()];
        phase += f / kRate;
        phase2 += f * detune / kRate;
        phase -= std::floor (phase);
        phase2 -= std::floor (phase2);
        const double saw = (2.0 * phase - 1.0) + 0.5 * (2.0 * phase2 - 1.0);
        out[i] = (float) (0.33 * saw * std::exp (-age * 3.5));
    }
    return out;
}

static void writeWav (const fs::path& path, const std::vector<float>& L, const std::vector<float>& R)
{
    std::ofstream f (path, std::ios::binary);
    auto u32 = [&] (uint32_t v) { f.write ((const char*) &v, 4); };
    auto u16 = [&] (uint16_t v) { f.write ((const char*) &v, 2); };
    const uint32_t frames = (uint32_t) L.size(), bytes = frames * 2 * 4;
    f.write ("RIFF", 4); u32 (36 + bytes); f.write ("WAVE", 4);
    f.write ("fmt ", 4); u32 (16); u16 (3); u16 (2); u32 ((uint32_t) kRate); u32 ((uint32_t) kRate * 8); u16 (8); u16 (32);
    f.write ("data", 4); u32 (bytes);
    for (uint32_t i = 0; i < frames; ++i) { f.write ((const char*) &L[i], 4); f.write ((const char*) &R[i], 4); }
}

static std::unique_ptr<nam::DSP> load (const fs::path& p, double slim)
{
    auto dsp = nam::get_dsp (p);
    if (auto* s = dynamic_cast<nam::SlimmableModel*> (dsp.get()))
        s->SetSlimmableSize (slim);
    dsp->Reset (kRate, kBlock);
    return dsp;
}

// Runs the input through the given copies (copy c gets input c); returns seconds of CPU time.
static double run (std::vector<std::unique_ptr<nam::DSP>>& copies, const std::vector<const std::vector<float>*>& in,
                   std::vector<std::vector<float>>& out)
{
    const size_t n = in[0]->size();
    out.assign (copies.size(), std::vector<float> (n, 0.0f));
    const auto t0 = std::chrono::steady_clock::now();
    for (size_t pos = 0; pos < n; pos += kBlock)
    {
        const int len = (int) std::min<size_t> (kBlock, n - pos);
        for (size_t c = 0; c < copies.size(); ++c)
        {
            float* i[] { const_cast<float*> (in[c]->data() + pos) };
            float* o[] { out[c].data() + pos };
            copies[c]->process (i, o, len);
        }
    }
    return std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
}

int main (int argc, char** argv)
{
    if (argc < 3) { std::fprintf (stderr, "usage: fjaru_nam_render <out-dir> <model.nam> [...]\n"); return 2; }
    const fs::path outDir = argv[1];
    fs::create_directories (outDir);
    const auto L = riff ({ 82.4, 82.4, 98.0, 110.0, 82.4, 123.5, 110.0, 98.0 }, 0.25, 0.0, 1.003);
    const auto R = riff ({ 164.8, 196.0, 146.8, 220.0 }, 0.375, 0.11, 0.997);
    writeWav (outDir / "input.wav", L, R);

    for (int a = 2; a < argc; ++a)
    {
        const fs::path model = argv[a];
        const auto name = model.stem().string();
        std::printf ("%s\n", name.c_str());
        for (const auto& [label, slim] : { std::pair { "full", 1.0 }, std::pair { "lite", 0.0 } })
        {
            try
            {
                std::vector<std::vector<float>> out;
                // One copy (what a mono loader costs), median of 3.
                std::vector<double> one, two;
                for (int k = 0; k < 3; ++k)
                {
                    std::vector<std::unique_ptr<nam::DSP>> c1;
                    c1.push_back (load (model, slim));
                    one.push_back (run (c1, { &L }, out));
                    std::vector<std::unique_ptr<nam::DSP>> c2;
                    c2.push_back (load (model, slim));
                    c2.push_back (load (model, slim));
                    two.push_back (run (c2, { &L, &R }, out));
                }
                std::sort (one.begin(), one.end());
                std::sort (two.begin(), two.end());
                writeWav (outDir / (name + "-" + label + ".wav"), out[0], out[1]);
                float peak = 0.0f;
                for (auto& ch : out) for (float v : ch) peak = std::max (peak, std::abs (v));
                std::printf ("  %-4s  one copy %5.2f %% of a core, two copies %5.2f %%  (peak out %.2f)\n", label,
                             100.0 * one[1] / kSeconds, 100.0 * two[1] / kSeconds, peak);
            }
            catch (const std::exception& e)
            {
                std::printf ("  %-4s  failed: %s\n", label, e.what());
            }
        }
    }
    return 0;
}
