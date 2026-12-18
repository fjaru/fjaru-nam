#include "Textures.h"

#include <cmath>

namespace namtex
{
namespace
{
using fjaru::ui::texture::Block;
using fjaru::ui::texture::Texture;

juce::uint32 mix (juce::uint32 x)
{
    x ^= x >> 16;
    x *= 0x7feb352dU;
    x ^= x >> 15;
    x *= 0x846ca68bU;
    x ^= x >> 16;
    return x;
}
float unit (juce::uint32 h) { return float (h & 0xffffffU) / float (0x1000000); }
int at (juce::Rectangle<int> r, int n) { return n * r.getWidth() / 8; } // the n-th of 8 dot cells

void quietDot (juce::Graphics& g, juce::Rectangle<int> r, const Block& b)
{
    const int cell = juce::roundToInt (float (r.getWidth()) / 8.0f);
    g.setColour (b.colour.withMultipliedAlpha (0.55f * b.alpha));
    g.fillRect (juce::Rectangle<int> (cell, cell).withCentre (r.getCentre()));
}

//==============================================================================
class Static final : public Texture
{
public:
    void paint (juce::Graphics& g, juce::Rectangle<int> r, const Block& b, juce::uint32 seed) const override
    {
        if (b.alpha <= 0.0f)
            return;
        // Quiet: a couple of faint specks, wherever the seed puts them.
        const float density = b.level <= 0.01f ? 0.03f : 0.08f + 0.8f * b.level;
        for (int y = 0; y < 8; ++y)
            for (int x = 0; x < 8; ++x)
            {
                const auto h = mix (seed ^ juce::uint32 (y * 8 + x) * 0x9e3779b9U);
                if (unit (h) > density)
                    continue;
                const float bright = 0.25f + 0.75f * unit (mix (h));
                const int cx = at (r, x), cw = at (r, x + 1) - cx, cy = at (r, y), ch = at (r, y + 1) - cy;
                const int d = (h >> 28) > 11 ? cw : std::max (1, cw - 2);
                // now and then a smear: two cells wide
                const int w = (h >> 24 & 15U) == 0 && x < 7 ? cw * 2 : d;
                g.setColour (b.colour.withMultipliedAlpha (b.alpha * bright * (b.level <= 0.01f ? 0.5f : 1.0f)));
                g.fillRect (r.getX() + cx + (cw - d) / 2, r.getY() + cy + (ch - d) / 2, w, d);
            }
    }
};

//==============================================================================
class Scan final : public Texture
{
public:
    void paint (juce::Graphics& g, juce::Rectangle<int> r, const Block& b, juce::uint32 seed) const override
    {
        if (b.alpha <= 0.0f)
            return;
        if (b.level <= 0.01f)
        {
            g.setColour (b.colour.withMultipliedAlpha (0.45f * b.alpha));
            g.fillRect (r.getX() + r.getWidth() / 4, r.getCentreY(), r.getWidth() / 2, 1);
            return;
        }
        const int lines = 1 + juce::roundToInt (b.level * 7.0f); // how many of the 8 rows are lit
        for (int y = 0; y < 8; ++y)
        {
            const auto h = mix (seed + juce::uint32 (y) * 0x85ebca6bU);
            if (int (h % 8U) >= lines)
                continue;
            const int cy = at (r, y) + (at (r, y + 1) - at (r, y)) / 2;
            // a line broken in one place, its ends wandering
            const int a = int ((h >> 4) % 6U), e = r.getWidth() - int ((h >> 8) % 6U);
            const int gap = int ((h >> 12) % juce::uint32 (r.getWidth()));
            const int gw = b.level > 0.7f ? 0 : 2 + int ((h >> 20) % 5U);
            g.setColour (b.colour.withMultipliedAlpha (b.alpha * (0.45f + 0.55f * unit (mix (h)))));
            const int thick = b.level > 0.6f && (h >> 30) == 0 ? 2 : 1;
            if (gap > a && gap + gw < e)
            {
                g.fillRect (r.getX() + a, r.getY() + cy, gap - a, thick);
                g.fillRect (r.getX() + gap + gw, r.getY() + cy, e - gap - gw, thick);
            }
            else
                g.fillRect (r.getX() + a, r.getY() + cy, e - a, thick);
        }
    }
};

//==============================================================================
class Halftone final : public Texture
{
public:
    void paint (juce::Graphics& g, juce::Rectangle<int> r, const Block& b, juce::uint32 seed) const override
    {
        if (b.alpha <= 0.0f)
            return;
        if (b.level <= 0.01f)
            return quietDot (g, r, b);
        // A 4 x 4 screen, the dots grow with the level, shaded across the block one way (from the seed).
        const float cell = float (r.getWidth()) / 4.0f;
        const int dir = int (seed % 4U);
        g.setColour (b.colour.withMultipliedAlpha (b.alpha));
        for (int y = 0; y < 4; ++y)
            for (int x = 0; x < 4; ++x)
            {
                const float t = dir == 0 ? float (x) : dir == 1 ? float (y) : dir == 2 ? float (3 - x) : float (3 - y);
                const float lv = juce::jlimit (0.0f, 1.0f, b.level * (0.75f + 0.5f * t / 3.0f));
                const float d = cell * (0.2f + 0.85f * std::sqrt (lv));
                g.fillEllipse (juce::Rectangle<float> (d, d).withCentre ({ float (r.getX()) + (float (x) + 0.5f) * cell,
                                                                          float (r.getY()) + (float (y) + 0.5f) * cell }));
            }
    }
};

//==============================================================================
class Grille final : public Texture
{
public:
    void paint (juce::Graphics& g, juce::Rectangle<int> r, const Block& b, juce::uint32 seed) const override
    {
        if (b.alpha <= 0.0f)
            return;
        // Basket weave: 2 x 2 groups of cells, the strands across in one, down in the next.
        const float lv = b.level <= 0.01f ? 0.15f : 0.3f + 0.7f * b.level;
        for (int y = 0; y < 8; ++y)
            for (int x = 0; x < 8; ++x)
            {
                const auto h = mix (seed ^ juce::uint32 (y * 8 + x) * 0x27d4eb2dU);
                if (b.level > 0.01f && unit (h) > 0.35f + 0.65f * b.level)
                    continue; // worn: strands missing where it is quiet
                if (b.level <= 0.01f && ((x + y) & 3) != 0)
                    continue;
                const bool across = (((x >> 1) + (y >> 1)) & 1) == 0;
                const int cx = at (r, x), cw = at (r, x + 1) - cx, cy = at (r, y), ch = at (r, y + 1) - cy;
                g.setColour (b.colour.withMultipliedAlpha (b.alpha * lv * (0.6f + 0.4f * unit (mix (h)))));
                if (across)
                    g.fillRect (r.getX() + cx, r.getY() + cy + ch / 2 - 1, cw, 2);
                else
                    g.fillRect (r.getX() + cx + cw / 2 - 1, r.getY() + cy, 2, ch);
            }
    }
};

//==============================================================================
class Hatch final : public Texture
{
public:
    void paint (juce::Graphics& g, juce::Rectangle<int> r, const Block& b, juce::uint32 seed) const override
    {
        if (b.alpha <= 0.0f)
            return;
        if (b.level <= 0.01f)
            return quietDot (g, r, b);
        juce::Graphics::ScopedSaveState keep (g);
        g.reduceClipRegion (r);
        const float w = float (r.getWidth());
        const float gap = juce::jmap (b.level, 12.0f, 4.0f); // finer with the level
        const float phase = unit (seed) * gap;
        g.setColour (b.colour.withMultipliedAlpha (b.alpha * (0.5f + 0.5f * b.level)));
        const auto x0 = float (r.getX()), y0 = float (r.getY());
        for (float o = -w + phase; o < w; o += gap)
            g.drawLine (x0 + o, y0 + w, x0 + o + w, y0, 1.0f);
        if (b.level > 0.75f) // crossed near the top
            for (float o = -w + phase; o < w; o += gap * 1.5f)
                g.drawLine (x0 + o, y0, x0 + o + w, y0 + w, 1.0f);
    }
};
} // namespace

const Texture& staticGrain() { static const Static t; return t; }
const Texture& scan() { static const Scan t; return t; }
const Texture& halftone() { static const Halftone t; return t; }
const Texture& grille() { static const Grille t; return t; }
const Texture& hatch() { static const Hatch t; return t; }

std::vector<Named> all()
{
    namespace tx = fjaru::ui::texture;
    return { { "CODEC", &tx::codec() }, { "DITHER", &tx::dither() }, { "FLAT", &tx::flat() },
             { "STATIC", &staticGrain() }, { "SCAN", &scan() }, { "HALFTONE", &halftone() },
             { "GRILLE", &grille() }, { "HATCH", &hatch() } };
}
} // namespace namtex
