#include "SectionBar.h"

#include "fjaru_ui/PixelFont.h"
#include "fjaru_ui/Style.h"

namespace st = fjaru::ui::style;

SectionBar::SectionBar (juce::String n) : name (std::move (n))
{
    setComponentID ("section " + name);
    setInterceptsMouseClicks (false, false);
}

void SectionBar::paint (juce::Graphics& g)
{
    auto r = getLocalBounds();
    g.setColour (st::panel);
    g.fillRect (r);
    g.setColour (st::scheme().main); // the notch: the section's left edge
    g.fillRect (r.removeFromLeft (4));
    g.setColour (st::light);
    fjaru::ui::pixel::draw (g, name, r.withTrimmedLeft (8), juce::Justification::centredLeft, 2);
}
