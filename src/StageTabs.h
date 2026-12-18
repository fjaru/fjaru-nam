#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

class NamProcessor;

/** The stage tabs in the header (fjaru-nam, 2026-12-18): 1 2 3 4, the chain's stages. Left click
    shows a stage's page, right click turns the stage on / off (an off stage is skipped: no CPU),
    the wheel steps through the pages. A filled square: on; an empty one: off (its tab dim). The
    shown stage's plate is lit. */
class StageTabs final : public juce::Component,
                        public juce::SettableTooltipClient,
                        private juce::Timer
{
public:
    explicit StageTabs (NamProcessor&);

    int shown() const noexcept { return current; }
    /** Called when the shown stage changes (a click, the wheel, show()). */
    std::function<void (int stage)> onShow;
    void show (int stage);
    /** The tab at x (local), or -1. */
    int tabAt (int x) const;
    juce::Rectangle<int> tabBounds (int stage) const;

    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    void timerCallback() override;
    NamProcessor& proc;
    int current = 0, hovered = -1, onMask = -1;
    float wheelRest = 0.0f;
};
