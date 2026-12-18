#pragma once

#include "PluginProcessor.h"
#include "fjaru_ui/Corruption.h"
#include "SectionBar.h"
#include "StageTabs.h"

#include "fjaru_ui/Editor.h"
#include "fjaru_ui/EqView.h"

/** fjaru-nam's window: one page per stage (the tabs in the header: 1 2 3 4). Four titled
    sections (SectionBar): AMPS (the rack: A, B, CAB) at the top left, TONE under it (BASS MID TREBLE, the wide GAIN), DRIVE (the
    tiles before the amps) beside it, the stage's IN EQ under that; the column (MIX, OUT, LIMIT,
    DELTA, NORM) is shared. The kit lays the tiles out, resized() then puts them in their sections. */
class NamEditor final : public fjaru::ui::Editor
{
public:
    explicit NamEditor (NamProcessor&);
    void resized() override;

    StageTabs& getTabs() noexcept { return tabs; }
    fjaru::ui::Corruption& getGlitch() noexcept { return glitch; }
    fjaru::ui::EqView& getEqView (int stage) noexcept { return *eqViews[size_t (stage)]; }
    void showStage (int stage);

private:
    NamProcessor& proc;
    StageTabs tabs;
    std::array<std::unique_ptr<fjaru::ui::EqView>, NamProcessor::kStages> eqViews;
    std::vector<std::unique_ptr<SectionBar>> bars; // AMPS, DRIVE, TONE, IN EQ
    fjaru::ui::Corruption glitch { [this] { return proc.takeClipPeak (tabs.shown()); } }; // over the shown stage's GAIN, driven by its clipper
    void frameTick (const fjaru::ui::Frame&) override;
    float units (NamProcessor::Index) const;       // the shown stage's value
    void layoutSections();
};
