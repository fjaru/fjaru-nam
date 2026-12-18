#include "PluginEditor.h"

#include "RackSurface.h"
#include "fjaru_ui/Placeholder.h"
#include "fjaru_ui/Texture.h"

namespace st = fjaru::ui::style;

NamEditor::NamEditor (NamProcessor& p)
    : Editor (p, p.getCore(), NamProcessor::sounds(), "fjaru-nam"), proc (p), tabs (p)
{
    // fjaru-nam's scheme: hazard orange (the left amp), cobalt (the right amp), rust, Volt.
    st::setScheme ({ juce::Colour (0xffff6a1f), juce::Colour (0xff2f7bff), juce::Colour (0xffa8380a), st::volt });
    fjaru::ui::texture::setCurrent (fjaru::ui::texture::codec());
    setTileGrid();
    setOnePage();
    setSurface (0, std::make_unique<RackSurface> (p.getRack()));
    setPageSurface (RackSurface::kBlocks);
    setNoModuleBar();     // the stage tabs pick the module (each stage's tiles are one)
    setRollShownModule(); // ROLL: the shown stage only
    rollGroup = [&p] (int stage) { p.rollStage (stage); };
    for (int s = 0; s < NamProcessor::kStages; ++s)
    {
        addSteppedSlider (NamProcessor::id (s, NamProcessor::size));
        addSuperKnob (NamProcessor::id (s, NamProcessor::width), NamProcessor::id (s, NamProcessor::bias)); // Y: tone tilt, X: drive bias
        addSuperKnob (NamProcessor::id (s, NamProcessor::blend), NamProcessor::id (s, NamProcessor::split)); // Y: A / B, X: one per side
        addSuperKnob (NamProcessor::id (s, NamProcessor::follow), NamProcessor::id (s, NamProcessor::speed)); // Y: amount, X: speed
        addSteppedSlider (NamProcessor::id (s, NamProcessor::ms));
        eqViews[size_t (s)] = std::make_unique<fjaru::ui::EqView> (p.getEq (s));
        addChildComponent (*eqViews[size_t (s)]);
    }
    addColumnSwitch (NamProcessor::kNormId, "Norm",
                     "NORM: every model at the same loudness (from the level the model was captured at), so switching\n"
                     "amps does not jump in volume. Off: each model as loud as it came out of training.");
    hideLevelGraphs();
    hideProbe();
    addAndMakeVisible (tabs);
    tabs.onShow = [this] (int stage) { showStage (stage); };

    // Phase 2 (2026-12-18): everything makes sound; no placeholders left.
    if (auto* rackView = dynamic_cast<RackSurface*> (getSurface (0)))
        rackView->problemOf = [this, &p] (int strip) { return p.problem (tabs.shown(), strip); };
    showStage (0);
}

void NamEditor::showStage (int stage)
{
    tabs.show (stage); // (calls back here once if it changed; harmless)
    showGroup (stage);
    if (auto* rackView = dynamic_cast<RackSurface*> (getSurface (0)))
        rackView->setRack (proc.getRack (stage));
    for (int s = 0; s < NamProcessor::kStages; ++s)
        eqViews[size_t (s)]->setVisible (s == stage);
}

void NamEditor::resized()
{
    Editor::resized();
    // The kit keeps a square for the page surface (8 x 8 blocks, the tiles flow around it); the
    // rack is only its three strips high, the rest of the square stays the calm grid.
    if (auto* rack = getSurface (0))
        rack->setBounds (rack->getBounds().withHeight (Rack::numSlots * RackSurface::kStripBlocks * fjaru::ui::texture::step
                                                       - fjaru::ui::texture::gutter));
    // Each stage's input EQ: under the two rows of tiles, right of the rack (only the shown stage's is visible).
    for (auto& v : eqViews)
        if (v != nullptr) // resized runs during construction too
            v->setBounds (fjaru::ui::texture::cells (RackSurface::kBlocks, 4, fjaru::ui::EqView::kCols, fjaru::ui::EqView::kRows));
    // The stage tabs: in the header, between the title and CLEAR LOCKS.
    tabs.setBounds (176, 4, 4 * 76 + 3 * 4, 26);
}
