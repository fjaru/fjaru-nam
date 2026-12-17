#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "fjaru_ui/Macros.h"

/** The rack: which files play. Three strips: the left amp (a .nam), the right amp (a .nam, or
    "linked": the left one's), the cab (an impulse response .wav, or none). Kept as properties of
    the plugin state's RACK child (saved with the session), so the files' paths are the truth and
    nothing else holds them. Message thread only.

    On the dice (Macros::Rollable "amp"): a roll picks another .nam from the left amp's folder;
    back and a recalled like bring the old one back (a like keeps the amp with the sound). */
class Rack final : public fjaru::ui::Macros::Rollable,
                   public juce::ChangeBroadcaster
{
public:
    enum Slot { ampL, ampR, cab, numSlots };

    explicit Rack (juce::AudioProcessorValueTreeState&);

    /** The file a strip names (ampR: empty when linked; cab: empty when off). */
    juce::File file (Slot) const;
    /** The right amp plays the left one's model. */
    bool linked() const { return file (ampR) == juce::File(); }
    /** The file a strip plays (ampR linked: the left amp's). */
    juce::File playing (Slot s) const { return s == ampR && linked() ? file (ampL) : file (s); }

    /** Puts a file in a strip (the wrong kind for the strip: ignored). */
    void load (Slot, const juce::File&);
    /** The next (dir 1) or previous (-1) file of the strip's kind in the same folder, wrapping.
        False when there is nothing to step to. */
    bool step (Slot, int dir);
    /** Right click: the left amp unloads, the right one links again, the cab goes off. */
    void clear (Slot);

    static bool accepts (Slot, const juce::File&);
    /** The strip's kind of file in its file's folder, sorted by name. */
    juce::Array<juce::File> siblings (Slot) const;

    /** After the plugin state was replaced (a session, a preset). */
    void stateLoaded() { sendChangeMessage(); }

    // Macros::Rollable
    juce::String rollId() const override { return "amp"; }
    juce::var save() const override;
    void restore (const juce::var&) override;
    void roll (juce::Random&) override;

private:
    static juce::Identifier key (Slot);
    void set (Slot, const juce::File&);
    juce::AudioProcessorValueTreeState& apvts;
};
