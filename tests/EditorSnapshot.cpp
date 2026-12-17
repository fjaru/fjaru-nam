// fjaru-nam: renders the editor to PNG files and checks its gestures, without a host.
// usage: fjaru_editor_snapshot <out-dir>      (exit code = number of failures)
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "PluginProcessor.h"
#include "RackSurface.h"
#include "fjaru_ui/Editor.h"
#include "fjaru_ui/EqView.h"
#include "fjaru_ui/Placeholder.h"
#include "fjaru_ui/Texture.h"

namespace
{
int failures = 0;
void check (bool ok, const char* what)
{
    std::printf ("%s  %s\n", ok ? "PASS" : "FAIL", what);
    failures += ok ? 0 : 1;
}

void snap (juce::Component& c, const juce::File& dir, const char* name)
{
    const auto img = c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f);
    const auto f = dir.getChildFile (name);
    f.deleteFile();
    juce::FileOutputStream os (f);
    juce::PNGImageFormat().writeImageToStream (img, os);
    std::printf ("%s\n", f.getFullPathName().toRawUTF8());
}

void fakeNam (const juce::File& f, const juce::String& name, const juce::String& make, const juce::String& model)
{
    f.replaceWithText ("{\"version\":\"0.7.0\",\"architecture\":\"SlimmableContainer\",\"metadata\":{\"name\":\"" + name
                       + "\",\"gear_make\":\"" + make + "\",\"gear_model\":\"" + model + "\"},\"config\":{},\"weights\":[]}");
}

void fakeIr (const juce::File& f, int channels, int samples)
{
    f.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> os (f.createOutputStream().release());
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), 48000.0, (unsigned) channels, 24, {}, 0));
    os.release();
    juce::AudioBuffer<float> b (channels, samples);
    b.clear();
    b.setSample (0, 0, 1.0f);
    w->writeFromAudioSampleBuffer (b, 0, samples);
}
} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;
    const juce::File outDir (argc > 1 ? juce::String (argv[1]) : juce::File::getCurrentWorkingDirectory().getFullPathName());
    outDir.createDirectory();
    const auto data = outDir.getChildFile ("fjaru-data");
    data.deleteRecursively();
#if JUCE_WINDOWS
    _putenv_s ("FJARU_DATA", data.getFullPathName().toRawUTF8());
#else
    setenv ("FJARU_DATA", data.getFullPathName().toRawUTF8(), 1);
#endif
    // A folder of fake models and IRs (the user's are never touched).
    const auto amps = outDir.getChildFile ("amps"), cabs = outDir.getChildFile ("cabs");
    amps.deleteRecursively();
    cabs.deleteRecursively();
    amps.createDirectory();
    cabs.createDirectory();
    fakeNam (amps.getChildFile ("a crunch.nam"), "Crunch Plexi", "Marshall", "1959 Super Lead");
    fakeNam (amps.getChildFile ("b clean.nam"), "Clean Twin", "Fender", "Fender Twin Reverb");
    fakeNam (amps.getChildFile ("c high gain with a very long name that will not fit.nam"), "CALYPSO SINGLE REC with a very long name",
             "MESA SINGLE RECTIFIER", "MESA SINGLE RECTIFIER");
    fakeIr (cabs.getChildFile ("4x12 v30.wav"), 1, 9600);
    fakeIr (cabs.getChildFile ("2x12 alnico.wav"), 2, 4800);
    const auto ampA = amps.getChildFile ("a crunch.nam"), ampB = amps.getChildFile ("b clean.nam");
    const auto ampC = amps.getChildFile ("c high gain with a very long name that will not fit.nam");

    std::unique_ptr<juce::AudioProcessor> proc (createPluginFilter());
    auto& np = dynamic_cast<NamProcessor&> (*proc);
    auto& core = np.getCore();
    auto& apvts = core.state();
    auto& rack = np.getRack();
    proc->setPlayConfigDetails (2, 2, 48000.0, 512);
    proc->prepareToPlay (48000.0, 512);

    auto* ed = dynamic_cast<fjaru::ui::Editor*> (proc->createEditorAndMakeActive());
    check (ed != nullptr && ed->getWidth() == 912 && ed->getHeight() == 430, "editor is the tile grid, 912 x 430");
    check (ed->isOnePage() && ed->findChildWithID ("playPage") != nullptr && ! ed->findChildWithID ("playPage")->isVisible(),
           "one page: no PLAY / EDIT buttons");
    snap (*ed, outDir, "empty.png");

    {
        namespace tx = fjaru::ui::texture;
        bool onGrid = true;
        for (auto* c : ed->getChildren())
        {
            const auto b = c->getBounds();
            if (! c->isVisible() || b.getY() < tx::originY || c->getComponentID() == "dice")
                continue;
            onGrid &= (b.getX() - tx::originX) % tx::step == 0 && (b.getY() - tx::originY) % tx::step == 0
                   && (b.getWidth() + tx::gutter) % tx::step == 0 && (b.getHeight() + tx::gutter) % tx::step == 0;
        }
        check (onGrid, "every control sits on the texture grid");
    }

    auto* rs = dynamic_cast<RackSurface*> (ed->findChildWithID ("slot0"));
    check (rs != nullptr && rs->isVisible() && rs->getWidth() == 8 * fjaru::ui::texture::step - fjaru::ui::texture::gutter
               && rs->getHeight() == 6 * fjaru::ui::texture::step - fjaru::ui::texture::gutter && rs->getPosition() == fjaru::ui::texture::cells (0, 0).getPosition(),
           "the rack: three strips, 8 x 6 blocks at the top left");
    {
        bool fillers = false;
        for (auto* c : ed->getChildren())
            fillers |= c->isVisible() && (dynamic_cast<fjaru::ui::Probe*> (c) != nullptr || dynamic_cast<fjaru::ui::LevelGraph*> (c) != nullptr);
        check (! fillers, "phase 1: no fillers (probe, level graphs)");
    }
    if (rs == nullptr)
        return failures + 1;
    {
        bool allGrey = fjaru::ui::isPlaceholder (*rs) && fjaru::ui::isPlaceholder (*ed->findChildWithID (NamProcessor::kNormId));
        for (const auto& s : NamProcessor::sounds())
            allGrey &= ed->findChildWithID (s.id) != nullptr && fjaru::ui::isPlaceholder (*ed->findChildWithID (s.id));
        check (allGrey, "phase 1: the rack, every tile and NORM are drawn as not working yet");
        bool besideRack = true;
        for (const auto& s : NamProcessor::sounds())
            besideRack &= ! ed->findChildWithID (s.id)->getBounds().intersects (rs->getBounds());
        check (besideRack, "the tiles flow around the rack");
    }
    check (rs->text (0) == "NO AMP" && rs->text (1) == "= L" && rs->text (2) == "NO CAB", "a new rack: no amp, R linked, no cab");

    // ---- gestures --------------------------------------------------------------------------
    auto src = juce::Desktop::getInstance().getMainMouseSource();
    auto ev = [&] (int strip, juce::ModifierKeys mods) {
        const auto pos = rs->stripBounds (strip).getCentre().toFloat();
        return juce::MouseEvent (src, pos, mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, rs, rs, juce::Time::getCurrentTime(), pos,
                                 juce::Time::getCurrentTime(), 1, false);
    };
    const auto L = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
    const auto R = juce::ModifierKeys (juce::ModifierKeys::rightButtonModifier);
    const juce::MouseWheelDetails down { 0.0f, -0.25f, false, false, false }, up { 0.0f, 0.25f, false, false, false };

    int picked = -1;
    rs->pickFile = [&] (int strip) { picked = strip; };
    rs->mouseDown (ev (0, L));
    check (picked == 0, "left click on L opens the file picker for L");
    rs->mouseDown (ev (2, L));
    check (picked == 2, "and on CAB for the cab");

    const auto lb = rs->stripBounds (0).getCentre(), cb = rs->stripBounds (2).getCentre();
    rs->filesDropped ({ ampA.getFullPathName() }, lb.x, lb.y);
    check (rack.file (Rack::ampL) == ampA && rack.playing (Rack::ampR) == ampA && rack.linked(), "a .nam dropped on L loads; R plays it too (= L)");
    check (rs->text (0) == "Crunch Plexi\nA2  Marshall 1959 Super Lead", "the strip shows the model's name, A2 and its gear");
    rs->filesDropped ({ cabs.getChildFile ("4x12 v30.wav").getFullPathName() }, lb.x, lb.y);
    check (rack.file (Rack::cab) == cabs.getChildFile ("4x12 v30.wav") && rack.file (Rack::ampL) == ampA,
           "a .wav dropped anywhere goes to the cab");
    check (rs->text (2) == "4x12 v30\nIR  MONO  200 MS", "the cab strip shows the IR's channels and length");

    rs->mouseWheelMove (ev (0, {}), down);
    check (rack.file (Rack::ampL) == ampB, "wheel down on L: the next model in its folder");
    rs->mouseWheelMove (ev (0, {}), down);
    rs->mouseWheelMove (ev (0, {}), down);
    check (rack.file (Rack::ampL) == ampA, "and it wraps round");
    rs->mouseWheelMove (ev (0, {}), up);
    check (rack.file (Rack::ampL) == ampC, "wheel up: the previous one");
    rs->mouseWheelMove (ev (0, {}), juce::MouseWheelDetails { 0.0f, -0.1f, false, true, false });
    check (rack.file (Rack::ampL) == ampC, "a smooth wheel's small move does not step yet");
    rs->mouseWheelMove (ev (0, {}), juce::MouseWheelDetails { 0.0f, -0.2f, false, true, false });
    check (rack.file (Rack::ampL) == ampA, "it steps once the moves add up to a notch");

    rs->mouseWheelMove (ev (1, {}), down);
    check (! rack.linked() && rack.file (Rack::ampR) == ampB && rack.file (Rack::ampL) == ampA,
           "wheel on R (linked): R gets the model after L's, L stays");
    rs->mouseDown (ev (1, R));
    check (rack.linked() && rack.playing (Rack::ampR) == ampA, "right click on R: = L again");
    rs->mouseWheelMove (ev (2, {}), down);
    check (rack.file (Rack::cab) == cabs.getChildFile ("2x12 alnico.wav") || rack.file (Rack::cab) == cabs.getChildFile ("4x12 v30.wav"),
           "wheel on CAB steps through the IRs");
    check (rack.file (Rack::cab) != cabs.getChildFile ("4x12 v30.wav"), "to the other one");
    rack.load (Rack::ampR, ampC);
    rack.load (Rack::cab, ampB); // a .nam in the cab: ignored
    check (rack.file (Rack::cab).hasFileExtension ("wav"), "the cab takes only .wav files");
    rs->mouseMove (ev (1, {}));
    check (rs->getTooltip().startsWith ("NOT WORKING YET") && rs->getTooltip().contains ("right channel"), "hover on R: its hint, tagged");
    snap (*ed, outDir, "loaded.png");
    rs->mouseExit (ev (1, {}));

    // ---- the dice --------------------------------------------------------------------------
    {
        auto& macros = core.macros();
        bool changed = false, inFolder = true;
        const auto rBefore = rack.file (Rack::ampR), cabBefore = rack.file (Rack::cab);
        for (int i = 0; i < 6; ++i)
        {
            const auto before = rack.file (Rack::ampL);
            macros.rollSound();
            changed |= rack.file (Rack::ampL) != before;
            inFolder &= rack.file (Rack::ampL).getParentDirectory() == amps && rack.file (Rack::ampL) != before;
        }
        check (changed && inFolder, "the dice picks another model from L's folder every roll");
        check (rack.file (Rack::ampR) == rBefore && rack.file (Rack::cab) == cabBefore, "the dice leaves R and the cab alone");
        const auto now = rack.file (Rack::ampL);
        macros.rollSound();
        const auto rolled = rack.file (Rack::ampL);
        check (macros.back() && rack.file (Rack::ampL) == now && rolled != now, "back brings the model back");
        bool sizeKept = true;
        for (int i = 0; i < 20; ++i)
        {
            macros.rollSound();
            sizeKept &= apvts.getParameter ("size")->getValue() == 1.0f;
        }
        check (sizeKept, "the dice never changes SIZE");
    }

    // ---- state -----------------------------------------------------------------------------
    {
        const auto l = rack.file (Rack::ampL), r = rack.file (Rack::ampR), c = rack.file (Rack::cab);
        juce::MemoryBlock state;
        proc->getStateInformation (state);
        rack.clear (Rack::ampL);
        rack.clear (Rack::ampR);
        rack.clear (Rack::cab);
        proc->setStateInformation (state.getData(), int (state.getSize()));
        check (rack.file (Rack::ampL) == l && rack.file (Rack::ampR) == r && rack.file (Rack::cab) == c, "the rack's files are saved with the plugin");
        rs->mouseDown (ev (0, R));
        rs->mouseDown (ev (2, R));
        check (rack.file (Rack::ampL) == juce::File() && rack.file (Rack::cab) == juce::File(), "right click: L unloads, the cab goes off");
        check (rs->text (0) == "NO AMP" && rs->text (2) == "NO CAB", "and the strips say so");
        proc->setStateInformation (state.getData(), int (state.getSize()));
        const auto old = juce::ValueTree ("STATE"); // a state with no RACK (never saved one): empty rack
        juce::MemoryBlock empty;
        if (auto xml = old.createXml())
            juce::AudioProcessor::copyXmlToBinary (*xml, empty);
        proc->setStateInformation (empty.getData(), int (empty.getSize()));
        check (rack.file (Rack::ampL) == juce::File() && rack.linked(), "a state without a rack loads as an empty rack");
        proc->setStateInformation (state.getData(), int (state.getSize()));
    }

    // ---- the input EQ ----------------------------------------------------------------------
    auto& eq = np.getInputEq();
    auto* ev2 = dynamic_cast<fjaru::ui::EqView*> (ed->findChildWithID ("eq"));
    check (ev2 != nullptr && ev2->getBounds() == fjaru::ui::texture::cells (8, 2, 14, 6), "the input EQ: 7 x 3 tiles under the tiles, right of the rack");
    if (ev2 == nullptr)
        return failures + 1;
    {
        using Eq = fjaru::ui::Eq;
        auto eev = [&] (juce::Point<float> pos, juce::ModifierKeys mods, int clicks = 1) {
            return juce::MouseEvent (src, pos, mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, ev2, ev2, juce::Time::getCurrentTime(), pos,
                                     juce::Time::getCurrentTime(), clicks, false);
        };
        const auto p = ev2->plot();
        auto at = [&] (float hz, float db) {
            const auto q = p.reduced (0.0f, 6.0f);
            return juce::Point<float> (p.getX() + Eq::toX (hz) * p.getWidth(), q.getCentreY() - db / 18.0f * q.getHeight() * 0.5f);
        };
        auto count = [&] { int n = 0; for (const auto& b : eq.bands()) n += b.on ? 1 : 0; return n; };
        check (count() == 0 && eq.hpOn().getValue() == 0.0f && eq.lpOn().getValue() == 0.0f, "EQ: a new one is flat, the filters off");

        ev2->mouseDown (eev (at (1000.0f, 6.0f), L));
        ev2->mouseDrag (eev (at (1500.0f, 9.0f), L));
        ev2->mouseUp (eev (at (1500.0f, 9.0f), {}));
        const auto& b0 = eq.bands()[0];
        check (count() == 1 && std::abs (b0.hz - 1500.0f) < 30.0f && std::abs (b0.db - 9.0f) < 0.3f && b0.type == Eq::Type::bell,
               "EQ: left click on empty adds a bell and drags it (1.5 kHz, +9 dB)");
        const float q0 = b0.q;
        ev2->mouseWheelMove (eev (ev2->bandPoint (0), {}), up);
        check (std::abs (eq.bands()[0].q - q0 * 1.15f) < 1.0e-3f, "EQ: wheel on a band: its Q");
        ev2->mouseWheelMove (eev (ev2->bandPoint (0), juce::ModifierKeys (juce::ModifierKeys::shiftModifier)), up);
        check (eq.bands()[0].type == Eq::Type::lowShelf, "EQ: Shift + wheel: its type (bell -> low shelf)");
        ev2->mouseWheelMove (eev (ev2->bandPoint (0), juce::ModifierKeys (juce::ModifierKeys::shiftModifier)), down);
        check (eq.bands()[0].type == Eq::Type::bell, "and back");
        ev2->mouseMove (eev (ev2->bandPoint (0), {}));
        check (ev2->readout().startsWith ("1.5K +9.0 Q") && ev2->readout().length() <= 14, "EQ: the band under the mouse in the readout");
        ev2->mouseDown (eev (at (200.0f, -6.0f), L));
        ev2->mouseUp (eev (at (200.0f, -6.0f), {}));
        ev2->mouseDown (eev (at (6000.0f, 3.0f), L));
        ev2->mouseUp (eev (at (6000.0f, 3.0f), {}));
        check (count() == 3, "EQ: more bands");
        ev2->mouseDoubleClick (eev (ev2->bandPoint (2), L, 2));
        check (eq.bands()[2].db == 0.0f, "EQ: double click a band: 0 dB");
        ev2->mouseDown (eev (ev2->bandPoint (2), R));
        check (count() == 2 && ! eq.bands()[2].on, "EQ: right click a band: deleted");
        for (int i = 0; i < 10; ++i)
        {
            ev2->mouseDown (eev (at (100.0f + 900.0f * float (i), 0.0f), L));
            ev2->mouseUp (eev (at (100.0f + 900.0f * float (i), 0.0f), {}));
        }
        check (count() == Eq::kMaxBands, "EQ: up to 8 bands, a click past that adds none");
        auto bands = eq.bands();
        for (int i = 2; i < Eq::kMaxBands; ++i)
            bands[size_t (i)].on = false;
        eq.setBands (bands);

        const auto hp = ev2->hpBox().getCentre().toFloat(), lp = ev2->lpBox().getCentre().toFloat();
        ev2->mouseDown (eev (hp, R));
        check (eq.hpOn().getValue() == 1.0f, "HP: right click turns it on");
        ev2->mouseDown (eev (hp, L));
        ev2->mouseDrag (eev (hp + juce::Point<float> (50.0f, 0.0f), L));
        ev2->mouseUp (eev (hp + juce::Point<float> (50.0f, 0.0f), {}));
        check (std::abs (eq.hp().getValue() - 0.2f) < 0.01f && std::abs (eq.hpHz() - 80.0f) < 2.0f, "HP: drag across 50 px: a fifth of the range (20 -> 80 Hz)");
        ev2->mouseWheelMove (eev (hp, {}), up);
        check (std::abs (eq.hp().getValue() - (0.2f + 1.0f / 60.0f)) < 1.0e-3f, "HP: a wheel notch: 1/6 octave");
        ev2->mouseDown (eev (lp, R));
        check (eq.lpOn().getValue() == 1.0f, "LP: right click turns it on");
        ev2->mouseMove (eev (lp, {}));
        check (ev2->getTooltip().startsWith ("LP: a low-pass"), "LP: its hint on hover");
        snap (*ed, outDir, "eq.png");
        ev2->mouseDoubleClick (eev (lp, L, 2));
        check (std::abs (eq.lpHz() - 16000.0f) < 1.0f, "LP: double click: back to 16 kHz");
        ev2->mouseDown (eev (lp, R));
        check (eq.lpOn().getValue() == 0.0f, "LP: right click again: off");
        ev2->mouseExit (eev (lp, {}));

        // Saved with the plugin; an old state (no EQ) loads flat.
        juce::MemoryBlock st;
        proc->getStateInformation (st);
        const auto saved = Eq::toText (eq.bands());
        eq.setBands ({});
        proc->setStateInformation (st.getData(), int (st.getSize()));
        check (Eq::toText (eq.bands()) == saved && count() == 2 && eq.hpOn().getValue() == 1.0f, "EQ: bands and filters are saved with the plugin");

        // The sound: response and DSP.
        Eq::Bands one {};
        one[0] = { true, Eq::Type::bell, 1000.0f, 12.0f, 1.0f };
        eq.setBands (one);
        eq.hpOn().setValueNotifyingHost (0.0f);
        check (std::abs (eq.responseDb (1000.0f) - 12.0f) < 0.05f && std::abs (eq.responseDb (50.0f)) < 0.2f, "EQ: the drawn response (+12 dB at 1 kHz, flat far away)");
        auto level = [&] (float hz) {
            juce::AudioBuffer<float> b (2, 512);
            juce::MidiBuffer m;
            float peak = 0.0f;
            for (int blk = 0; blk < 40; ++blk)
            {
                for (int c = 0; c < 2; ++c)
                    for (int i = 0; i < 512; ++i)
                        b.setSample (c, i, 0.1f * std::sin (juce::MathConstants<float>::twoPi * hz * float (blk * 512 + i) / 48000.0f));
                proc->processBlock (b, m);
                if (blk >= 30)
                    peak = std::max (peak, b.getMagnitude (1, 0, 512));
            }
            return juce::Decibels::gainToDecibels (peak / 0.1f);
        };
        check (std::abs (level (1000.0f) - 12.0f) < 0.3f && std::abs (level (60.0f)) < 0.3f, "EQ: a +12 dB bell at 1 kHz lifts a 1 kHz tone by 12 dB, not a 60 Hz one");
        eq.setBands ({});
        eq.hpOn().setValueNotifyingHost (1.0f);
        eq.hp().setValueNotifyingHost (eq.hp().convertTo0to1 (500.0f));
        check (level (100.0f) < -40.0f && std::abs (level (5000.0f)) < 0.3f, "HP at 500 Hz (24 dB / oct): 100 Hz down 40 dB+, 5 kHz untouched");
        eq.hpOn().setValueNotifyingHost (0.0f);
        level (1000.0f); // the high-pass sweeps out and bypasses
    }

    // ---- audio: the rest passes through (phase 1) ------------------------------------------
    {
        juce::AudioBuffer<float> buf (2, 512);
        juce::MidiBuffer midi;
        for (int b = 0; b < 8; ++b)
        {
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < 512; ++i)
                    buf.setSample (c, i, (c == 0 ? 0.5f : -0.25f) * std::sin (0.01f * float (b * 512 + i)));
            proc->processBlock (buf, midi);
        }
        const float expectL = 0.5f * std::sin (0.01f * float (7 * 512 + 100)), expectR = -0.25f * std::sin (0.01f * float (7 * 512 + 100));
        check (std::abs (buf.getSample (0, 100) - expectL) < 1.0e-4f && std::abs (buf.getSample (1, 100) - expectR) < 1.0e-4f,
               "phase 1: with a flat EQ the audio passes through untouched, L and R apart");
    }

    {
        // How long a whole window paints (the EQ with bands, the finer texture): printed, not checked.
        fjaru::ui::Eq::Bands some {};
        some[0] = { true, fjaru::ui::Eq::Type::bell, 300.0f, 8.0f, 0.7f };
        some[1] = { true, fjaru::ui::Eq::Type::highShelf, 5000.0f, -6.0f, 0.7f };
        np.getInputEq().setBands (some);
        juce::Image img (juce::Image::ARGB, ed->getWidth(), ed->getHeight(), true);
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        for (int i = 0; i < 30; ++i)
        {
            juce::Graphics gg (img);
            ed->paintEntireComponent (gg, true);
        }
        std::printf ("INFO  a whole window paints in %.2f ms\n", (juce::Time::getMillisecondCounterHiRes() - t0) / 30.0);
    }
    snap (*ed, outDir, "final.png");
    delete ed;
    std::printf ("%d failure(s)\n", failures);
    return failures;
}
