#include "GainGlitch.h"

#include "PluginProcessor.h"
#include "fjaru_ui/Style.h"

namespace st = fjaru::ui::style;

namespace
{
constexpr float kFromDb = 0.0f, kToDb = 100.0f; // from the left end (0 dB), stronger to the right
}

GainGlitch::GainGlitch (NamProcessor& p) : proc (p)
{
    setComponentID ("gainGlitch");
    setInterceptsMouseClicks (false, false);
}

void GainGlitch::follow (int s, juce::Slider* sl)
{
    stage = s;
    slider = sl;
    if (slider != nullptr)
        setBounds (slider->getBounds());
    repaint();
}

void GainGlitch::frame (const fjaru::ui::Frame& f)
{
    if (slider == nullptr)
        return;
    if (getBounds() != slider->getBounds())
        setBounds (slider->getBounds());
    // What the sound gets now (the kit's live value), else the value set.
    float v01 = float (slider->valueToProportionOfLength (slider->getValue()));
    if (const auto* now = slider->getProperties().getVarPointer ("fjaruNow"))
        v01 = static_cast<float> (static_cast<double> (*now));
    const float db = NamProcessor::sounds()[NamProcessor::gain].unit.toUnits (v01);
    const float was = amount;
    amount = juce::jlimit (0.0f, 1.0f, (db - kFromDb) / (kToDb - kFromDb));
    // The clipper's level (0..1 = its ceiling): jumps up, falls over ~150 ms.
    const float peak = juce::jlimit (0.0f, 1.0f, proc.takeClipPeak (stage));
    hit = std::max (peak, hit * std::exp (-f.dt / 0.15f));
    ++tick;
    if (amount > 0.0f || was > 0.0f)
        repaint();
}

void GainGlitch::paint (juce::Graphics& g)
{
    if (amount <= 0.0f || slider == nullptr)
        return;
    // The slider's inside (the kit draws it 1 px in) and where 40 dB and the value fall on it.
    const auto a = getLocalBounds().reduced (1);
    float v01 = float (slider->valueToProportionOfLength (slider->getValue()));
    if (const auto* now = slider->getProperties().getVarPointer ("fjaruNow"))
        v01 = static_cast<float> (static_cast<double> (*now));
    const auto& unit = NamProcessor::sounds()[NamProcessor::gain].unit;
    const int x40 = a.getX() + juce::roundToInt (unit.toNorm (kFromDb) * float (a.getWidth())); // (where it starts: 30 dB)
    const int xv = a.getX() + juce::roundToInt (v01 * float (a.getWidth()));
    const auto zone = a.withLeft (x40).withRight (std::max (x40, xv - 2)); // the value line stays
    if (zone.isEmpty())
        return;
    juce::Graphics::ScopedSaveState keep (g);
    g.reduceClipRegion (zone);

    const float drive = 0.35f + 0.65f * hit; // silent: a slow smoulder; hit hard: a storm
    // The strength is where you are on the slider: nothing at its left end (0 dB), eased, full at
    // its right end (+100 dB). The fill shows the strengths up to the value.
    auto strength = [&] (int x) { return std::pow (juce::jlimit (0.0f, 1.0f, float (x - a.getX()) / float (std::max (1, a.getWidth()))), 1.15f); };
    auto hotAt = [&] (float e) { return st::scheme().main.interpolatedWith (st::signalRed, e); };
    const float eEnd = strength (zone.getRight()); // the strongest shown: at the value
    const int cell = 4;

    // The ground, column by column: from the fill's own orange (its texture showing through)
    // toward a dark red wash.
    for (int x = zone.getX(); x < zone.getRight(); x += cell)
    {
        const float e = strength (x);
        g.setColour (st::dim (hotAt (e), 0.3f + 0.05f * e * drive, st::button).withAlpha (0.9f * e));
        g.fillRect (x, zone.getY(), cell, zone.getHeight());
    }

    // Dot cells (4 px, the kit texture's grain), each flickering on its own, more of them and
    // brighter the further right and the harder the clipper is hit.
    juce::Random random (juce::int64 (tick / 2) * 7919 + stage); // a new state every other frame
    for (int y = zone.getY(); y < zone.getBottom(); y += cell)
    {
        // A torn row: shifted sideways, smeared (more often the higher the value).
        const bool torn = random.nextFloat() < eEnd * (0.04f + 0.22f * hit);
        const int shift = torn ? random.nextInt ({ -12, 13 }) : 0;
        for (int x = zone.getX(); x < zone.getRight(); x += cell)
        {
            const float e = strength (x);
            const float density = (0.25f + 0.45f * e) * e * drive * 1.4f;
            const float r = random.nextFloat();
            if (r > density)
                continue;
            const auto hot = hotAt (e);
            const auto c = r < density * 0.25f ? st::white.interpolatedWith (hot, 0.55f) : hot;
            g.setColour (c.withAlpha ((0.35f + 0.65f * e) * (0.45f + 0.55f * random.nextFloat() * drive)));
            const juce::Rectangle<int> dot (x + shift, y, cell - 1, cell - 1);
            if (r < density * 0.15f)
                g.drawRect (dot.expanded (1), 1); // a hollow cell: a broken pixel
            else if (torn)
                g.fillRect (dot.withWidth (cell * (2 + random.nextInt (4)))); // a smear
            else
                g.fillRect (dot);
        }
    }
    // Scan bars: a thin bright line across now and then, fading in from the left.
    if (random.nextFloat() < eEnd * (0.15f + 0.6f * hit))
    {
        const int y = zone.getY() + random.nextInt (std::max (1, zone.getHeight()));
        for (int x = zone.getX(); x < zone.getRight(); x += cell)
        {
            const float e = strength (x);
            g.setColour (hotAt (e).brighter (0.4f).withAlpha (0.7f * e));
            g.fillRect (x, y, cell, 1);
        }
    }
}
