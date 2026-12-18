#include "Tone.h"

#include <algorithm>

namespace
{
constexpr int kSub = 16;
}

void Tone::prepare (double sampleRate)
{
    sr = sampleRate;
    glide = 1.0f - std::exp (-float (kSub) / float (0.02 * sampleRate));
    now = target;
    for (int b = 0; b < 3; ++b)
        coeffs[size_t (b)] = design (b, now[size_t (b)], sr);
    for (auto& ch : z)
        for (auto& s : ch)
            s = { 0.0f, 0.0f };
}

Tone::Coeffs Tone::design (int band, double db, double fs)
{
    const double hz[] { 150.0, 650.0, 2000.0 };
    const double q = band == 1 ? 0.7 : 0.707;
    const double w = juce::MathConstants<double>::twoPi * hz[band] / fs;
    const double c = std::cos (w), alpha = std::sin (w) / (2.0 * q), A = std::pow (10.0, db / 40.0), sA = std::sqrt (A);
    double b0, b1, b2, a0, a1, a2;
    if (band == 1)
    {
        b0 = 1 + alpha * A; b1 = -2 * c; b2 = 1 - alpha * A; a0 = 1 + alpha / A; a1 = -2 * c; a2 = 1 - alpha / A;
    }
    else if (band == 0)
    {
        b0 = A * ((A + 1) - (A - 1) * c + 2 * sA * alpha); b1 = 2 * A * ((A - 1) - (A + 1) * c);
        b2 = A * ((A + 1) - (A - 1) * c - 2 * sA * alpha); a0 = (A + 1) + (A - 1) * c + 2 * sA * alpha;
        a1 = -2 * ((A - 1) + (A + 1) * c); a2 = (A + 1) + (A - 1) * c - 2 * sA * alpha;
    }
    else
    {
        b0 = A * ((A + 1) + (A - 1) * c + 2 * sA * alpha); b1 = -2 * A * ((A - 1) + (A + 1) * c);
        b2 = A * ((A + 1) + (A - 1) * c - 2 * sA * alpha); a0 = (A + 1) - (A - 1) * c + 2 * sA * alpha;
        a1 = 2 * ((A - 1) - (A + 1) * c); a2 = (A + 1) - (A - 1) * c - 2 * sA * alpha;
    }
    return { float (b0 / a0), float (b1 / a0), float (b2 / a0), float (a1 / a0), float (a2 / a0) };
}

void Tone::process (float* const* channels, int numChannels, int n) noexcept
{
    const int chans = std::min (2, numChannels);
    for (int start = 0; start < n; start += kSub)
    {
        const int len = std::min (kSub, n - start);
        for (int b = 0; b < 3; ++b)
        {
            auto& v = now[size_t (b)];
            const float t = target[size_t (b)];
            if (v != t)
            {
                v += (t - v) * glide;
                if (std::abs (t - v) < 0.002f)
                    v = t;
                coeffs[size_t (b)] = design (b, v, sr);
            }
            if (v == 0.0f)
            {
                for (auto& ch : z)
                    ch[size_t (b)] = { 0.0f, 0.0f };
                continue;
            }
            const auto k = coeffs[size_t (b)];
            for (int c = 0; c < chans; ++c)
            {
                auto* x = channels[c] + start;
                auto& s = z[size_t (c)][size_t (b)];
                for (int i = 0; i < len; ++i)
                {
                    const float in = x[i], out = k.b0 * in + s[0];
                    s[0] = k.b1 * in - k.a1 * out + s[1];
                    s[1] = k.b2 * in - k.a2 * out;
                    x[i] = out;
                }
            }
        }
    }
}
