#pragma once

#include "PluginProcessor.h"
#include "StageTabs.h"

#include "fjaru_ui/Editor.h"
#include "fjaru_ui/EqView.h"

/** fjaru-nam's window: one page per stage (the tabs in the header: 1 2 3 4). The shown stage's
    rack (L, R, CAB) at the top left, its tiles beside it, its input EQ under the tiles; the
    column (MIX, OUT, LIMIT, DELTA, NORM) is shared. */
class NamEditor final : public fjaru::ui::Editor
{
public:
    explicit NamEditor (NamProcessor&);
    void resized() override;

    StageTabs& getTabs() noexcept { return tabs; }
    fjaru::ui::EqView& getEqView (int stage) noexcept { return *eqViews[size_t (stage)]; }
    void showStage (int stage);

private:
    NamProcessor& proc;
    StageTabs tabs;
    std::array<std::unique_ptr<fjaru::ui::EqView>, NamProcessor::kStages> eqViews;
};
