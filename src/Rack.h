#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "fjaru_ui/Macros.h"

/** A stage's rack (fjaru-nam has four stages in a chain, each its own rack): which files play.
    Three strips: model A (a .nam), model B (a .nam, or none: "linked", BLEND has nothing to mix),
    the cab (an impulse response .wav, or none). Kept as properties of the plugin state's RACK child
    (saved with the session; stage 1 as ampL / ampR / cab, stage n as sNampL ...), so the files'
    paths are the truth and nothing else holds them. Message thread only.

    Stored copies (user, 2026-12-18): every file loaded is also kept, compressed, in the state's
    FILES child, so a session still sounds the same when a file is moved or deleted. Which file
    plays (resolved) is, in order: the file at its path; a file of the same name nearby (its old
    folder and the folders around it, the other strips' folders, the folders models were ever
    loaded from), which becomes the new path; the stored copy (written out to a cache folder);
    else nothing (FILE MISSING).

    On the dice (Macros::Rollable "amp", stage n: "sNamp"): a roll picks another .nam from model A's
    folder; back and a recalled like bring the old one back (a like keeps the amp with the sound). */
class Rack final : public fjaru::ui::Macros::Rollable,
                   public juce::ChangeBroadcaster
{
public:
    /** ampL is model A, ampR model B (the names from before the A / B blend: saved in sessions). */
    enum Slot { ampL, ampR, cab, numSlots };
    static constexpr Slot modelA = ampL, modelB = ampR;
    /** Where the file that plays comes from. */
    enum class Origin { none, file, found, stored, missing };

    /** stage: 0..3 (0 keeps the names from before the stages: old sessions load into stage 1). */
    Rack (juce::AudioProcessorValueTreeState&, int stage);
    int stage() const noexcept { return stageIndex; }

    /** The file a strip names (its saved path; ampR: empty when there is no B; cab: empty when off). */
    juce::File file (Slot) const;
    /** The file that plays (see above): the path, a file found by name, or the stored copy. */
    juce::File resolved (Slot s) const { return resolvedFiles[size_t (s)]; }
    Origin origin (Slot s) const { return origins[size_t (s)]; }
    /** No model B. */
    bool linked() const { return file (ampR) == juce::File(); }
    /** The file a strip steps from (ampR empty: model A's). */
    juce::File playing (Slot s) const { return s == ampR && linked() ? file (ampL) : file (s); }

    /** Puts a file in a strip (the wrong kind for the strip: ignored). */
    void load (Slot, const juce::File&);
    /** The next (dir 1) or previous (-1) file of the strip's kind in the same folder, wrapping.
        False when there is nothing to step to. */
    bool step (Slot, int dir);
    /** Right click: model A unloads, model B unloads, the cab goes off. */
    void clear (Slot);

    static bool accepts (Slot, const juce::File&);
    /** The strip's kind of file in its file's folder, sorted by name. */
    juce::Array<juce::File> siblings (Slot) const;

    /** After the plugin state was replaced (a session, a preset): finds the files again. */
    void stateLoaded();

    /** The folders models and IRs were ever loaded from (searched for a moved file by name), kept
        in a text file in the user's app data. Tests point it elsewhere. */
    static juce::File& libraryFile();
    /** Where stored copies are written out to be loaded. Tests point it elsewhere. */
    static juce::File& cacheFolder();
    static constexpr juce::int64 kMaxStored = 32 * 1024 * 1024; // bigger files are not stored

    // Macros::Rollable
    juce::String rollId() const override { return prefix + "amp"; }
    juce::var save() const override;
    void restore (const juce::var&) override;
    void roll (juce::Random&) override;

private:
    juce::Identifier key (Slot) const;
    void set (Slot, const juce::File&);
    void store (Slot, const juce::File&);
    void refresh (Slot);
    juce::File findByName (Slot, const juce::File& missing) const;
    juce::File writeStored (Slot) const;
    juce::AudioProcessorValueTreeState& apvts;
    int stageIndex;
    juce::String prefix; // "" (stage 1), "s2" ...
    std::array<juce::File, numSlots> resolvedFiles;
    std::array<Origin, numSlots> origins { Origin::none, Origin::none, Origin::none };
};
