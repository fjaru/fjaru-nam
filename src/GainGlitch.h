#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "fjaru_ui/Surface.h"

class NamProcessor;

/** GAIN's corruption (user, 2026-12-18): the wide GAIN slider's fill "corrupts", by place: nothing
    at its left end (0 dB), eased, full strength at its right end (+100 dB), so the fill shows more
    of it the higher GAIN goes. A layer over the slider (it takes no mouse: the slider under it
    works as ever) paints the fill as broken texture: dot cells flickering on and off, hollow cells,
    torn rows shifted sideways, scan lines, from the scheme's orange toward Signal Red to the right
    (Signal Red means clipping: up there the clipper is doing most of the work). It reacts to the
    audio: the louder the stage's clipper is hit, the denser and brighter it gets. */
class GainGlitch final : public juce::Component
{
public:
    explicit GainGlitch (NamProcessor&);
    /** Which stage's GAIN slider it sits on (the editor moves it with the tabs). */
    void follow (int stage, juce::Slider* slider);
    /** Each editor frame (~60 per second): the stage's clipper level, then a redraw if corrupted. */
    void frame (const fjaru::ui::Frame&);
    float corruption() const noexcept { return amount; } // the value: 0 (0 dB) .. 1 (100 dB), for tests
    float level() const noexcept { return hit; }

    void paint (juce::Graphics&) override;

private:
    NamProcessor& proc;
    int stage = 0;
    juce::Slider* slider = nullptr;
    float amount = 0.0f, hit = 0.0f; // hit: the clipper's level, decaying
    juce::uint32 tick = 0;
};
