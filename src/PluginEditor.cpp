#include "PluginEditor.h"

#include "RackSurface.h"
#include "fjaru_ui/Placeholder.h"
#include "fjaru_ui/Texture.h"

namespace st = fjaru::ui::style;

NamEditor::NamEditor (NamProcessor& p)
    : Editor (p, p.getCore(), NamProcessor::sounds(), "fjaru-nam"), inputEq (p.getInputEq())
{
    // fjaru-nam's scheme: hazard orange (the left amp), cobalt (the right amp), rust, Volt.
    st::setScheme ({ juce::Colour (0xffff6a1f), juce::Colour (0xff2f7bff), juce::Colour (0xffa8380a), st::volt });
    fjaru::ui::texture::setCurrent (fjaru::ui::texture::codec());
    setTileGrid();
    setOnePage();
    setSurface (0, std::make_unique<RackSurface> (p.getRack()));
    setPageSurface (RackSurface::kBlocks);
    addSteppedSlider ("size");
    addColumnSwitch (NamProcessor::kNormId, "Norm",
                     "NORM: every model at the same loudness (from the level the model was captured at), so switching\n"
                     "amps does not jump in volume. Off: each model as loud as it came out of training.");
    hideLevelGraphs();
    hideProbe();
    addAndMakeVisible (inputEq);

    // Phase 1 (concept): nothing makes sound yet.
    for (const auto& s : NamProcessor::sounds())
        setPlaceholder (s.id);
    setPlaceholder (NamProcessor::kNormId);
    setPlaceholder ("slot0");
}

void NamEditor::resized()
{
    Editor::resized();
    // The kit keeps a square for the page surface (8 x 8 blocks, the tiles flow around it); the
    // rack is only its three strips high, the rest of the square stays the calm grid.
    if (auto* rack = getSurface (0))
        rack->setBounds (rack->getBounds().withHeight (Rack::numSlots * RackSurface::kStripBlocks * fjaru::ui::texture::step
                                                       - fjaru::ui::texture::gutter));
    // The input EQ: under the tiles, right of the rack, 8 x 4 tiles.
    inputEq.setBounds (fjaru::ui::texture::cells (RackSurface::kBlocks, 2, fjaru::ui::EqView::kCols, fjaru::ui::EqView::kRows));
}
