#include "PluginEditor.h"

#include "RackSurface.h"
#include "Textures.h"
#include "fjaru_ui/Placeholder.h"
#include "fjaru_ui/Texture.h"

namespace st = fjaru::ui::style;

NamEditor::NamEditor (NamProcessor& p)
    : Editor (p, p.getCore(), NamProcessor::sounds(), "fjaru-nam"), proc (p), tabs (p)
{
    // fjaru-nam's look (user, 2026-12-18): BLOOD (deep red, bone, the red's own deep shade, Volt)
    // on its own STATIC texture (grain, src/Textures.h).
    const juce::Colour blood (0xffb3263f);
    st::setScheme ({ blood, juce::Colour (0xffe8e2d0), st::dim (blood, 0.45f), st::volt });
    fjaru::ui::texture::setCurrent (namtex::staticGrain());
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
        addWideSlider (NamProcessor::id (s, NamProcessor::gain)); // TONE's wide GAIN (layoutSections: 8 x 2)
        eqViews[size_t (s)] = std::make_unique<fjaru::ui::EqView> (p.getEq (s));
        addChildComponent (*eqViews[size_t (s)]);
    }
    addColumnSwitch (NamProcessor::kNormId, "Norm",
                     "NORM: every model at the same loudness (from the level the model was captured at), so switching\n"
                     "amps does not jump in volume. Off: each model as loud as it came out of training.");
    hideLevelGraphs();
    hideProbe();
    // The section title bars.
    for (auto* name : { "AMPS", "DRIVE", "TONE", "IN EQ" })
        bars.push_back (std::make_unique<SectionBar> (name));
    for (auto& b : bars)
        addAndMakeVisible (*b);
    addAndMakeVisible (glitch); // over the tiles (added before it)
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
    glitch.follow (dynamic_cast<juce::Slider*> (findChildWithID (NamProcessor::id (stage, NamProcessor::gain))));
}

void NamEditor::frameTick (const fjaru::ui::Frame& f) { glitch.frame (f); }

float NamEditor::units (NamProcessor::Index i) const
{
    const auto id = NamProcessor::id (tabs.shown(), i);
    return NamProcessor::sounds()[size_t (i)].unit.toUnits (proc.getState().getParameter (id)->getValue());
}

void NamEditor::layoutSections()
{
    // The grid (28 x 12 blocks; the column from 24 on):
    //   row 0      AMPS (0..7)                DRIVE (8..23)
    //   rows 1-6   the rack (A, B, CAB)       rows 1-2: DRIVE WIDTH BLEND FOLLOW GATE WET, SIZE / STEREO
    //   row 3                                 IN EQ (8..23)
    //   row 7      TONE (0..7)                rows 4-11: the stage's EQ
    //   rows 8-9   BASS MID TREBLE CRACKLE
    //   rows 10-11 GAIN (8 wide, left to right)
    using fjaru::ui::texture::cells;
    if (bars.size() == 4)
    {
        bars[0]->setBounds (cells (0, 0, 8, 1));
        bars[1]->setBounds (cells (8, 0, 16, 1));
        bars[2]->setBounds (cells (0, 7, 8, 1));
        bars[3]->setBounds (cells (8, 3, 16, 1));
    }
    if (auto* rack = getSurface (0))
        rack->setBounds (cells (0, 1, RackSurface::kBlocks, Rack::numSlots * RackSurface::kStripBlocks));
    for (int s = 0; s < NamProcessor::kStages; ++s)
    {
        auto place = [&] (NamProcessor::Index i, juce::Rectangle<int> r) {
            if (auto* c = findChildWithID (NamProcessor::id (s, i)))
                c->setBounds (r);
        };
        int col = 8;
        for (auto i : { NamProcessor::drive, NamProcessor::width, NamProcessor::blend, NamProcessor::follow, NamProcessor::gate, NamProcessor::wet })
        {
            place (i, cells (col, 1, 2, 2));
            col += 2;
        }
        place (NamProcessor::size, cells (20, 1, 4, 1));
        place (NamProcessor::ms, cells (20, 2, 4, 1));
        col = 0;
        for (auto i : { NamProcessor::bass, NamProcessor::mid, NamProcessor::treble })
        {
            place (i, cells (col, 8, 2, 2));
            col += 2;
        }
        place (NamProcessor::crackle, cells (6, 8, 2, 2)); // after the tone stack's three
        place (NamProcessor::gain, cells (0, 10, 8, 2)); // four tiles wide, left to right
        if (eqViews[size_t (s)] != nullptr) // (resized runs during construction too)
            eqViews[size_t (s)]->setBounds (cells (8, 4, 16, 8)); // down to the bottom
    }
}

void NamEditor::resized()
{
    Editor::resized();
    layoutSections(); // over the kit's flow: the tiles into their sections
    // The stage tabs: in the header, between the title and CLEAR LOCKS.
    tabs.setBounds (176, 4, 4 * 76 + 3 * 4, 26);
}
