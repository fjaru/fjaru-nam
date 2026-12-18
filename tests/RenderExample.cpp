// Renders the README's sound example through the processor (docs/nam-example.mp3): a stereo
// riff dry, then through model A, model B (a "wild" one with a crackle profile) with CRACKLE off,
// then CRACKLE up, then SPLIT: A on the left, B on the right.
// usage: nam_render_example <out.wav> <modelA.nam> <modelB.nam>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>

#include "PluginProcessor.h"

#include <cmath>
#include <cstdio>

namespace
{
constexpr double kFs = 48000.0;
constexpr int kBlock = 512;

/** Plucked saw notes (two detuned saws, a fast decay): a different riff on each side, DI level. */
std::vector<float> riff (double seconds, const std::vector<double>& hz, double step, double offset, double detune)
{
    std::vector<float> out (size_t (seconds * kFs), 0.0f);
    double phase = 0.0, phase2 = 0.0;
    for (size_t i = 0; i < out.size(); ++i)
    {
        const double t = double (i) / kFs + offset;
        const auto k = size_t (std::floor (t / step));
        const double age = t - double (k) * step, f = hz[k % hz.size()];
        phase += f / kFs;
        phase2 += f * detune / kFs;
        phase -= std::floor (phase);
        phase2 -= std::floor (phase2);
        const double saw = (2.0 * phase - 1.0) + 0.5 * (2.0 * phase2 - 1.0);
        out[i] = float (0.33 * saw * std::exp (-age * 3.5));
    }
    return out;
}
} // namespace

int main (int argc, char** argv)
{
    if (argc < 4)
    {
        std::fprintf (stderr, "usage: nam_render_example <out.wav> <modelA.nam> <modelB.nam>\n");
        return 2;
    }
    juce::ScopedJuceInitialiser_GUI gui;
    const auto cwd = juce::File::getCurrentWorkingDirectory();
    const juce::File outFile = cwd.getChildFile (argv[1]), modelA = cwd.getChildFile (argv[2]), modelB = cwd.getChildFile (argv[3]);
    std::unique_ptr<juce::AudioProcessor> proc { createPluginFilter() };
    auto& np = dynamic_cast<NamProcessor&> (*proc);
    proc->setPlayConfigDetails (2, 2, kFs, kBlock);
    proc->prepareToPlay (kFs, kBlock);
    auto set = [&] (const char* id, float units) {
        for (const auto& s : NamProcessor::sounds())
            if (s.id == id)
                np.getState().getParameter (id)->setValueNotifyingHost (s.unit.toNorm (units));
    };

    // Sections (s): dry 4, A 6, B 6, B + CRACKLE 6, SPLIT 6, then a second of tail.
    const double sec = 6.0, dryLen = 4.0, total = dryLen + 4 * sec + 1.0;
    const auto inL = riff (total - 1.0, { 82.4, 82.4, 98.0, 110.0, 82.4, 123.5, 110.0, 98.0 }, 0.25, 0.0, 1.003);
    const auto inR = riff (total - 1.0, { 164.8, 196.0, 146.8, 220.0 }, 0.375, 0.11, 0.997);
    const int n = int (total * kFs);
    std::vector<float> outL (size_t (n), 0.0f), outR (size_t (n), 0.0f);
    juce::AudioBuffer<float> buf (2, kBlock);
    juce::MidiBuffer midi;
    auto in = [&] (const std::vector<float>& v, int i) { return i < int (v.size()) ? v[size_t (i)] : 0.0f; };
    auto run = [&] (int from, int to) {
        for (int start = from; start < to; start += kBlock)
        {
            const int len = std::min (kBlock, to - start);
            buf.setSize (2, len, false, false, true);
            for (int i = 0; i < len; ++i)
                buf.setSample (0, i, in (inL, start + i)), buf.setSample (1, i, in (inR, start + i));
            proc->processBlock (buf, midi);
            for (int i = 0; i < len; ++i)
                outL[size_t (start + i)] = buf.getSample (0, i), outR[size_t (start + i)] = buf.getSample (1, i);
        }
    };
    // Loads models and waits (silence, not written) until they play.
    auto load = [&] (const juce::File& a, const juce::File& b) {
        np.getRack().load (Rack::modelA, a);
        if (b == juce::File())
            np.getRack().clear (Rack::modelB);
        else
            np.getRack().load (Rack::modelB, b);
        np.syncEngine();
        juce::AudioBuffer<float> quiet (2, kBlock);
        for (int k = 0; k < 4000 && (k < 8 || np.getAmps().busy()); ++k)
        {
            quiet.clear();
            proc->processBlock (quiet, midi);
            juce::Thread::sleep (1);
        }
        for (int k = 0; k < 8; ++k)
        {
            quiet.clear();
            proc->processBlock (quiet, midi);
        }
    };
    auto at = [&] (double s) { return int (s * kFs); };

    for (int i = 0; i < at (dryLen); ++i) // dry
        outL[size_t (i)] = in (inL, i), outR[size_t (i)] = in (inR, i);
    load (modelA, {});
    run (at (dryLen), at (dryLen + sec));
    load (modelB, {});
    set ("crackle", 0.0f);
    run (at (dryLen + sec), at (dryLen + 2 * sec));
    set ("crackle", 150.0f);
    run (at (dryLen + 2 * sec), at (dryLen + 3 * sec));
    load (modelA, modelB); // A and B, SPLIT all the way: A left, B right
    set ("split", 1.0f);
    set ("crackle", 100.0f);
    run (at (dryLen + 3 * sec), n);

    // Normalise to -1 dBFS, fade the last second.
    float peak = 1.0e-6f;
    for (size_t i = 0; i < outL.size(); ++i)
        peak = std::max ({ peak, std::abs (outL[i]), std::abs (outR[i]) });
    const float g = std::pow (10.0f, -1.0f / 20.0f) / peak;
    juce::AudioBuffer<float> wav (2, n);
    for (int i = 0; i < n; ++i)
    {
        const float f = std::min (1.0f, float (n - i) / float (kFs));
        wav.setSample (0, i, outL[size_t (i)] * g * f);
        wav.setSample (1, i, outR[size_t (i)] * g * f);
    }
    outFile.deleteFile();
    juce::WavAudioFormat fmt;
    std::unique_ptr<juce::OutputStream> os (outFile.createOutputStream().release());
    auto writer = fmt.createWriterFor (os, juce::AudioFormatWriterOptions {}.withSampleRate (kFs).withNumChannels (2).withBitsPerSample (24));
    if (writer == nullptr)
        return 1;
    writer->writeFromAudioSampleBuffer (wav, 0, n);
    std::printf ("wrote %s (%.1f s, peak gain %.2f)\n", outFile.getFullPathName().toRawUTF8(), double (n) / kFs, double (g));
    return 0;
}
