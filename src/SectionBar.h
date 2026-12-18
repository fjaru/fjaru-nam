#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

/** fjaru-nam's section title bar (user, 2026-12-18: "title bars on the knob sections"): one grid
    block tall, the panel grey, a main-colour notch on the left, the section's name in the pixel
    type. Nothing else (the data codes and hazard tape were tried and dropped the same day).
    A deliberate exception to the kit's "no titled sections" rule, for this plugin's identity. */
class SectionBar final : public juce::Component
{
public:
    explicit SectionBar (juce::String name);
    void paint (juce::Graphics&) override;

private:
    juce::String name;
};
