#include "StageTabs.h"

#include "PluginProcessor.h"
#include "fjaru_ui/LookAndFeel.h"
#include "fjaru_ui/PixelFont.h"
#include "fjaru_ui/Style.h"

namespace st = fjaru::ui::style;
using fjaru::ui::FjaruLookAndFeel;

namespace
{
constexpr int kGap = 4;
}

StageTabs::StageTabs (NamProcessor& p) : proc (p)
{
    setComponentID ("stageTabs");
    setTooltip ("STAGES: four amps in a chain, 1 into 2 into 3 into 4 (a pedal model into an amp ...).\n"
                "Click: that stage's page. Right click: the stage on / off (off: skipped, no CPU).\n"
                "Filled square: on. Wheel: the next / previous page.");
    startTimerHz (10); // on / off from automation, a session, a like
}

juce::Rectangle<int> StageTabs::tabBounds (int stage) const
{
    const int w = (getWidth() - kGap * (NamProcessor::kStages - 1)) / NamProcessor::kStages;
    return { stage * (w + kGap), 0, w, getHeight() };
}

int StageTabs::tabAt (int x) const
{
    for (int i = 0; i < NamProcessor::kStages; ++i)
        if (tabBounds (i).contains (x, getHeight() / 2))
            return i;
    return -1;
}

void StageTabs::show (int stage)
{
    stage = juce::jlimit (0, NamProcessor::kStages - 1, stage);
    if (stage == current)
        return;
    current = stage;
    repaint();
    if (onShow)
        onShow (stage);
}

void StageTabs::timerCallback()
{
    int mask = 0;
    for (int i = 0; i < NamProcessor::kStages; ++i)
        mask |= proc.stageOn (i) ? 1 << i : 0;
    if (mask != onMask)
    {
        onMask = mask;
        repaint();
    }
}

void StageTabs::paint (juce::Graphics& g)
{
    for (int i = 0; i < NamProcessor::kStages; ++i)
    {
        const auto r = tabBounds (i);
        const bool on = proc.stageOn (i), shownHere = i == current, hover = i == hovered;
        FjaruLookAndFeel::drawProbePlate (g, r, shownHere ? st::scheme().main : st::gridBar, hover, true);
        const auto pip = juce::Rectangle<float> (10.0f, 10.0f).withCentre ({ float (r.getX()) + 16.0f, float (r.getCentreY()) });
        if (on)
        {
            g.setColour (st::scheme().main);
            g.fillRect (pip);
        }
        else
        {
            g.setColour (st::textDim);
            g.drawRect (pip, 1.0f);
        }
        g.setColour (shownHere ? (on ? st::scheme().main : st::light) : hover ? st::light : st::textDim);
        fjaru::ui::pixel::draw (g, juce::String (i + 1), r.withTrimmedLeft (27), juce::Justification::centredLeft, 2);
    }
}

void StageTabs::mouseMove (const juce::MouseEvent& e)
{
    if (const int t = tabAt (e.x); t != hovered)
    {
        hovered = t;
        repaint();
    }
}

void StageTabs::mouseExit (const juce::MouseEvent&)
{
    hovered = -1;
    repaint();
}

void StageTabs::mouseDown (const juce::MouseEvent& e)
{
    const int t = tabAt (e.x);
    if (t < 0)
        return;
    if (e.mods.isPopupMenu())
    {
        proc.toggleStage (t);
        timerCallback();
    }
    else
        show (t);
}

void StageTabs::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    wheelRest += w.deltaY * (w.isReversed ? -1.0f : 1.0f) / 0.25f;
    const int steps = int (wheelRest);
    if (steps == 0)
        return;
    wheelRest -= float (steps);
    show (juce::jlimit (0, NamProcessor::kStages - 1, current - steps)); // wheel down = the next stage
}
