#pragma once

#include "PluginProcessor.h"

#include "fjaru_ui/Editor.h"
#include "fjaru_ui/EqView.h"

/** fjaru-nam's window: one page. The rack (L, R, CAB) at the top left, the tiles beside it,
    the input EQ under the tiles (8 x 4 tiles), the column with NORM. */
class NamEditor final : public fjaru::ui::Editor
{
public:
    explicit NamEditor (NamProcessor&);
    void resized() override;

private:
    fjaru::ui::EqView inputEq;
};
