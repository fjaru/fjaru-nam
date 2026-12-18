#pragma once

#include <map>

#include "Rack.h"
#include "fjaru_ui/Surface.h"

/** The rack on the page (top left, 8 x 8 grid blocks): three strips, L (the left amp, main
    colour), R (the right amp, second colour, "= L" when linked), CAB (the impulse response).
    Each strip: left click picks a file, the wheel steps through the files in its folder, right
    click unloads (L) / links again (R) / turns the cab off. A file dropped on a strip loads there
    (a .wav anywhere: the cab). */
class RackSurface final : public fjaru::ui::Surface,
                          public juce::SettableTooltipClient,
                          public juce::FileDragAndDropTarget,
                          private juce::ChangeListener
{
public:
    static constexpr int kBlocks = 8;      // its side in grid blocks
    static constexpr int kStripBlocks = 2; // a strip's height

    explicit RackSurface (Rack&);
    ~RackSurface() override;
    /** Shows another stage's rack (the stage tabs). */
    void setRack (Rack&);
    Rack& getRack() const noexcept { return *rack; }

    /** The strip at a point (local), or -1 (below the strips). */
    int stripAt (juce::Point<int>) const;
    juce::Rectangle<int> stripBounds (int strip) const;
    /** What a strip shows: its two lines (for the test). */
    juce::String text (int strip);

    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool isInterestedInFileDrag (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray&, int x, int y) override;

    /** A strip's problem ("" = fine), drawn in Signal Red in place of its detail line. */
    std::function<juce::String (int strip)> problemOf;
    void frame (const fjaru::ui::Frame&) override;

    /** Opens the file picker for a strip (left click). Tests set this to skip the dialog. */
    std::function<void (int strip)> pickFile;

private:
    struct Info
    {
        juce::String name, detail;
    };
    const Info& info (const juce::File&);
    void changeListenerCallback (juce::ChangeBroadcaster*) override { repaint(); }
    void hover (int strip);
    juce::String hint (int strip) const;
    void openPicker (int strip);

    Rack* rack;
    int hovered = -1;
    float wheelRest = 0.0f; // the wheel's fraction of a step (smooth wheels)
    juce::String shownProblems;
    std::map<juce::String, Info> infos;
    std::unique_ptr<juce::FileChooser> chooser;
};
