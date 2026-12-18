#include "Crackle.h"

#include <cmath>

#include <juce_dsp/juce_dsp.h>

namespace crackle
{
float Profile::litShare (float inDb) const noexcept
{
    if (curveIn.empty())
        return 0.0f;
    if (inDb <= curveIn.front())
        return curveLit.front();
    for (size_t k = 1; k < curveIn.size(); ++k)
        if (inDb < curveIn[k])
        {
            const float t = (inDb - curveIn[k - 1]) / std::max (1.0e-6f, curveIn[k] - curveIn[k - 1]);
            return curveLit[k - 1] + t * (curveLit[k] - curveLit[k - 1]);
        }
    return curveLit.back();
}

std::unique_ptr<Profile> fromModel (const juce::File& nam, double sampleRate)
{
    const auto json = juce::JSON::parse (nam);
    const auto c = json["metadata"]["fjaru_crackle"];
    if (! c.isObject())
        return nullptr;
    auto p = std::make_unique<Profile>();
    p->stepMs = float (double (c.getProperty ("step_ms", 2.0)));
    p->litDb = float (double (c.getProperty ("lit_db", -120.0)));
    p->glowDb = float (double (c.getProperty ("glow_db", -120.0)));
    p->jitterDb = float (double (c.getProperty ("jitter_db", 0.0)));
    p->litMs = float (double (c.getProperty ("lit_ms", 10.0)));
    if (const auto* curve = c["lit_curve"].getArray())
        for (const auto& pt : *curve)
            if (pt.size() == 2 && (p->curveIn.empty() || float (double (pt[0])) > p->curveIn.back()))
            {
                p->curveIn.push_back (float (double (pt[0])));
                p->curveLit.push_back (juce::jlimit (0.0f, 1.0f, float (double (pt[1]))));
            }
    const auto* hz = c["bands_hz"].getArray();
    const auto* db = c["bands_db"].getArray();
    if (p->curveIn.empty() || hz == nullptr || db == nullptr || hz->size() != db->size() || hz->isEmpty()
        || p->stepMs <= 0.0f)
        return nullptr;

    // The fizz: the bands' magnitudes (interpolated over log frequency; above the last band
    // falling 24 dB), random phases, back to time: noise with that spectrum, looping cleanly.
    constexpr int order = 16, size = 1 << order;
    std::vector<float> data (size_t (size) * 2, 0.0f);
    juce::Random random (0xc4ac);
    const int bands = hz->size();
    auto magDb = [&] (double f) {
        const double lf = std::log2 (std::max (f, 1.0));
        if (lf <= std::log2 (double ((*hz)[0])))
            return double ((*db)[0]);
        for (int k = 1; k < bands; ++k)
        {
            const double l0 = std::log2 (double ((*hz)[k - 1])), l1 = std::log2 (double ((*hz)[k]));
            if (lf < l1)
                return double ((*db)[k - 1]) + (lf - l0) / std::max (1.0e-9, l1 - l0) * (double ((*db)[k]) - double ((*db)[k - 1]));
        }
        return double ((*db)[bands - 1]) - 24.0;
    };
    for (int k = 1; k < size / 2; ++k)
    {
        const double mag = std::pow (10.0, magDb (k * sampleRate / size) / 20.0);
        const double ph = random.nextDouble() * juce::MathConstants<double>::twoPi;
        data[size_t (2 * k)] = float (mag * std::cos (ph));
        data[size_t (2 * k + 1)] = float (mag * std::sin (ph));
    }
    juce::dsp::FFT (order).performRealOnlyInverseTransform (data.data());
    data.resize (size_t (size));
    double sq = 0.0;
    for (auto v : data)
        sq += double (v) * v;
    const auto rms = std::sqrt (sq / size);
    if (! (rms > 0.0))
        return nullptr;
    for (auto& v : data)
        v = float (v / rms);
    p->noise = std::move (data);
    return p;
}

void Voice::reset (juce::int64 seed) noexcept
{
    rng.setSeed (seed);
    lit = false;
    target = gain = 0.0f;
    sumSq = 0.0;
    count = 0;
    pos = 0;
}

void Voice::decide (const Profile& p, float inDb) noexcept
{
    const float share = juce::jlimit (0.0f, 0.98f, p.litShare (inDb));
    const float off = std::min (1.0f, p.stepMs / std::max (p.litMs, p.stepMs));        // lit -> out, per step
    const float on = std::min (1.0f, off * share / std::max (1.0f - share, 1.0e-3f));  // out -> lit
    const float u = rng.nextFloat();
    const bool was = lit;
    lit = lit ? ! (u < off) : u < on;
    if (lit && ! was)
        pos = size_t (rng.nextInt (int (p.noise.size()))); // each strike its own stretch of the fizz
    if (lit)
    {
        // Gaussian (Box-Muller), kept within 2.5 sigma: the level's jitter step to step.
        const float u1 = std::max (1.0e-7f, rng.nextFloat()), u2 = rng.nextFloat();
        const float g = std::sqrt (-2.0f * std::log (u1)) * std::cos (juce::MathConstants<float>::twoPi * u2);
        target = juce::Decibels::decibelsToGain (p.litDb + juce::jlimit (-2.5f, 2.5f, g) * p.jitterDb, -200.0f);
    }
    else
        target = share > 0.005f ? juce::Decibels::decibelsToGain (p.glowDb, -200.0f) : 0.0f;
}

void Voice::process (const Profile& p, const float* in, float* out, int n, double rate, float amount) noexcept
{
    const int step = std::max (1, int (std::lround (p.stepMs * 1.0e-3 * rate)));
    const float smooth = 1.0f - std::exp (-1.0f / float (0.0001 * rate)); // 0.1 ms: cuts in and out without clicks
    const size_t mask = p.noise.size() - 1;
    for (int i = 0; i < n; ++i)
    {
        sumSq += double (in[i]) * in[i];
        if (++count >= step)
        {
            decide (p, float (10.0 * std::log10 (sumSq / count + 1.0e-12)));
            sumSq = 0.0;
            count = 0;
        }
        gain += (target - gain) * smooth;
        out[i] += p.noise[pos] * gain * amount;
        pos = (pos + 1) & mask;
    }
}
} // namespace crackle
