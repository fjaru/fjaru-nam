// Runs a mono signal through a .nam model (the plugin's engine, NeuralAmpModelerCore), for offline
// previews (nam-capture's crackle tool, 2026-12-18). Raw float32 in and out, 48 kHz, so the caller
// does the WAV files.
//
// Usage: fjaru_nam_process <model.nam> <in.f32> <out.f32> [full|lite]
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <vector>

#include "NAM/dsp.h"
#include "NAM/get_dsp.h"
#include "NAM/slimmable.h"

int main (int argc, char** argv)
{
    if (argc < 4)
    {
        std::fprintf (stderr, "usage: fjaru_nam_process <model.nam> <in.f32> <out.f32> [full|lite]\n");
        return 2;
    }
    std::ifstream in (argv[2], std::ios::binary | std::ios::ate);
    if (! in) { std::fprintf (stderr, "can't read %s\n", argv[2]); return 1; }
    std::vector<float> x (size_t (in.tellg()) / sizeof (float));
    in.seekg (0);
    in.read (reinterpret_cast<char*> (x.data()), std::streamsize (x.size() * sizeof (float)));
    auto dsp = nam::get_dsp (std::filesystem::path (argv[1]));
    const bool lite = argc > 4 && std::string (argv[4]) == "lite";
    if (auto* s = dynamic_cast<nam::SlimmableModel*> (dsp.get()))
        s->SetSlimmableSize (lite ? 0.0 : 1.0);
    constexpr int block = 128;
    dsp->Reset (48000.0, block);
    std::vector<float> y (x.size(), 0.0f);
    for (size_t pos = 0; pos < x.size(); pos += block)
    {
        const int len = int (std::min<size_t> (block, x.size() - pos));
        float* i[] { x.data() + pos };
        float* o[] { y.data() + pos };
        dsp->process (i, o, len);
    }
    std::ofstream out (argv[3], std::ios::binary);
    out.write (reinterpret_cast<const char*> (y.data()), std::streamsize (y.size() * sizeof (float)));
    return 0;
}
