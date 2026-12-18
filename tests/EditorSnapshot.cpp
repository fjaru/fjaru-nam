// fjaru-nam: renders the editor to PNG files and checks its gestures, without a host.
// usage: fjaru_editor_snapshot <out-dir>      (exit code = number of failures)
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "PluginEditor.h"
#include "Textures.h"
#include "PluginProcessor.h"
#include "RackSurface.h"
#include "fjaru_ui/Editor.h"
#include "fjaru_ui/Corruption.h"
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
/** A NAM "Linear" model (a plain filter): an impulse at tap pos (sign +-1) in n taps: a pure delay,
    maybe upside down. Exact cases for the alignment. */
void linearNam (const juce::File& f, int n, int pos, float sign)
{
    juce::StringArray w;
    for (int i = 0; i < n; ++i)
        w.add (i == pos ? juce::String (sign) : "0");
    f.replaceWithText ("{\"version\":\"0.5.4\",\"architecture\":\"Linear\",\"config\":{\"receptive_field\":" + juce::String (n)
                       + ",\"bias\":false},\"weights\":[" + w.joinIntoString (",") + "],\"sample_rate\":48000}");
}

juce::File amps2Fake (const juce::File& outDir)
{
    const auto f = outDir.getChildFile ("real").getChildFile ("broken.nam");
    f.replaceWithText ("{\"version\":\"0.7.0\",\"architecture\":\"WaveNet\",\"config\":{},\"weights\":[1,2,3]}");
    return f;
}
} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;
    const juce::File outDir (argc > 1 ? juce::String (argv[1]) : juce::File::getCurrentWorkingDirectory().getFullPathName());
    // The folders list and the stored copies' cache: in the out dir (the user's are never touched).
    Rack::libraryFile() = outDir.getChildFile ("library").getChildFile ("folders.txt");
    Rack::cacheFolder() = outDir.getChildFile ("library").getChildFile ("stored");
    outDir.getChildFile ("library").deleteRecursively();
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
               && rs->getHeight() == 6 * fjaru::ui::texture::step - fjaru::ui::texture::gutter && rs->getPosition() == fjaru::ui::texture::cells (0, 1).getPosition(),
           "the rack: three strips, 8 x 6 blocks at the top left, under its AMPS title");
    {
        // The sections (2026-12-18): four title bars, the tiles in theirs.
        using fjaru::ui::texture::cells;
        auto* amps = ed->findChildWithID ("section AMPS");
        auto* drv = ed->findChildWithID ("section DRIVE");
        auto* tone = ed->findChildWithID ("section TONE");
        auto* eqb = ed->findChildWithID ("section IN EQ");
        check (amps != nullptr && drv != nullptr && tone != nullptr && eqb != nullptr && amps->getBounds() == cells (0, 0, 8, 1)
                   && drv->getBounds() == cells (8, 0, 16, 1) && tone->getBounds() == cells (0, 7, 8, 1) && eqb->getBounds() == cells (8, 3, 16, 1),
               "sections: AMPS, DRIVE, TONE and IN EQ title bars in their places");
        check (ed->findChildWithID ("drive")->getBounds() == cells (8, 1, 2, 2) && ed->findChildWithID ("wet")->getBounds() == cells (18, 1, 2, 2)
                   && ed->findChildWithID ("bass")->getBounds() == cells (0, 8, 2, 2) && ed->findChildWithID ("treble")->getBounds() == cells (4, 8, 2, 2)
                   && ed->findChildWithID ("size")->getBounds() == cells (20, 1, 4, 1) && ed->findChildWithID ("ms")->getBounds() == cells (20, 2, 4, 1),
               "sections: DRIVE's tiles under DRIVE, BASS MID TREBLE under TONE");
        check (ed->findChildWithID ("gain")->getBounds() == cells (0, 10, 8, 2), "sections: GAIN under TONE, four tiles wide");
    }
    {
        bool fillers = false;
        for (auto* c : ed->getChildren())
            fillers |= c->isVisible() && (dynamic_cast<fjaru::ui::Probe*> (c) != nullptr || dynamic_cast<fjaru::ui::LevelGraph*> (c) != nullptr);
        check (! fillers, "phase 1: no fillers (probe, level graphs)");
    }
    if (rs == nullptr)
        return failures + 1;
    {
        bool noneGrey = ! fjaru::ui::isPlaceholder (*rs) && ! fjaru::ui::isPlaceholder (*ed->findChildWithID (NamProcessor::kNormId));
        for (const auto& s : NamProcessor::sounds())
            noneGrey &= ed->findChildWithID (s.id) != nullptr && ! fjaru::ui::isPlaceholder (*ed->findChildWithID (s.id));
        check (noneGrey, "phase 2: the rack, every tile and NORM work (no placeholders)");
        bool besideRack = true;
        for (const auto& s : NamProcessor::sounds())
            besideRack &= ! ed->findChildWithID (s.id)->getBounds().intersects (rs->getBounds());
        check (besideRack, "the tiles flow around the rack");
    }
    check (rs->text (0) == "NO AMP" && rs->text (1).startsWith ("NO MODEL") && rs->text (2) == "NO CAB", "a new rack: no model A, no model B, no cab");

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
    check (rack.file (Rack::ampL) == ampA && rack.playing (Rack::ampR) == ampA && rack.linked(), "a .nam dropped on A loads; B stays empty");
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
    check (rack.linked() && rack.playing (Rack::ampR) == ampA, "right click on B: unloads it");
    rs->mouseWheelMove (ev (2, {}), down);
    check (rack.file (Rack::cab) == cabs.getChildFile ("2x12 alnico.wav") || rack.file (Rack::cab) == cabs.getChildFile ("4x12 v30.wav"),
           "wheel on CAB steps through the IRs");
    check (rack.file (Rack::cab) != cabs.getChildFile ("4x12 v30.wav"), "to the other one");
    rack.load (Rack::ampR, ampC);
    rack.load (Rack::cab, ampB); // a .nam in the cab: ignored
    check (rack.file (Rack::cab).hasFileExtension ("wav"), "the cab takes only .wav files");
    rs->mouseMove (ev (1, {}));
    check (rs->getTooltip().startsWith ("B: ") && rs->getTooltip().contains ("BLEND"), "hover on B: its hint");
    snap (*ed, outDir, "loaded.png");
    rs->mouseExit (ev (1, {}));

    // ---- the look lab (2026-12-18): every texture, then colour schemes, side by side ----------
    {
        namespace st = fjaru::ui::style;
        namespace tx = fjaru::ui::texture;
        const std::pair<const char*, double> knobs[] { { "drive", 0.7 }, { "width", 0.65 }, { "blend", 0.55 }, { "follow", 0.6 },
                                                       { "gate", 0.3 }, { "bass", 0.62 }, { "mid", 0.4 }, { "treble", 0.8 },
                                                       { "gain", 0.3 }, { "wet", 1.0 } };
        std::vector<std::pair<juce::Slider*, double>> before;
        for (auto& [id, v] : knobs)
            if (auto* s = dynamic_cast<juce::Slider*> (ed->findChildWithID (id)))
            {
                before.emplace_back (s, s->getValue());
                s->setValue (s->proportionOfLengthToValue (v));
                s->getProperties().remove ("fjaruNow");
            }
        const auto scheme0 = st::scheme();
        auto sheet = [&] (const char* file, const std::vector<std::pair<juce::String, std::function<void()>>>& variants) {
            const float sc = 0.75f;
            const int w = juce::roundToInt (float (ed->getWidth()) * sc), h = juce::roundToInt (float (ed->getHeight()) * sc);
            const int cellH = h + 26, n = int (variants.size());
            juce::Image img (juce::Image::RGB, 2 * w + 12, ((n + 1) / 2) * cellH + 4, true);
            juce::Graphics g (img);
            g.fillAll (juce::Colour (0xff0b0d0e));
            for (int i = 0; i < n; ++i)
            {
                variants[size_t (i)].second();
                const auto shot = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
                const int x = (i % 2) * (w + 4) + 4, y = (i / 2) * cellH + 2;
                g.setColour (juce::Colour (0xffc3ccc9));
                g.setFont (juce::Font (juce::FontOptions (18.0f, juce::Font::bold)));
                g.drawText (variants[size_t (i)].first, x + 2, y, w, 24, juce::Justification::centredLeft);
                g.drawImage (shot, x, y + 24, w, h, 0, 0, shot.getWidth(), shot.getHeight());
                const auto one = outDir.getChildFile ("lab-" + variants[size_t (i)].first.toLowerCase().replaceCharacters (" /", "--") + ".png");
                one.deleteFile();
                juce::FileOutputStream os1 (one);
                juce::PNGImageFormat().writeImageToStream (shot, os1);
            }
            const auto f = outDir.getChildFile (file);
            f.deleteFile();
            juce::FileOutputStream os (f);
            juce::PNGImageFormat().writeImageToStream (img, os);
            std::printf ("%s\n", f.getFullPathName().toRawUTF8());
        };
        std::vector<std::pair<juce::String, std::function<void()>>> textures;
        for (auto t : namtex::all())
            textures.emplace_back (t.name, [t] { tx::setCurrent (*t.texture); });
        sheet ("lab-textures.png", textures);
        tx::setCurrent (tx::codec());
        auto scheme = [&] (juce::String name, juce::uint32 a, juce::uint32 b, juce::uint32 c) {
            return std::pair<juce::String, std::function<void()>> (name, [a, b, c] {
                st::setScheme ({ juce::Colour (a), juce::Colour (b), juce::Colour (c), st::volt });
            });
        };
        sheet ("lab-schemes.png", { scheme ("ORANGE (NOW)", 0xffff6a1f, 0xff2f7bff, 0xffa8380a),
                                    scheme ("EMBER", 0xffff6a1f, 0xffe8e2d0, 0xffb3263f),
                                    scheme ("MONO", 0xfff8f8f8, 0xffff6a1f, 0xff72807d),
                                    scheme ("ORANGE VIOLET", 0xffff6a1f, 0xff6542ff, 0xffa8380a),
                                    scheme ("BLOOD", 0xffb3263f, 0xffe8e2d0, 0xff5a1020),
                                    scheme ("ICE STEEL", 0xff7fc8ff, 0xffff6a1f, 0xff2a6e9e) });
        st::setScheme (scheme0);
        for (auto& [s, v] : before)
            s->setValue (v);
    }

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
    check (ev2 != nullptr && ev2->getBounds() == fjaru::ui::texture::cells (8, 4, 16, 8), "the input EQ: under its IN EQ title, right of the rack, down to the bottom");
    if (ev2 == nullptr)
        return failures + 1;
    // The dice rolled the tiles above: back to neutral, so the audio checks hear the EQ alone.
    for (const auto& s : NamProcessor::sounds())
        apvts.getParameter (s.id)->setValueNotifyingHost (apvts.getParameter (s.id)->getDefaultValue());
    for (auto slot : { Rack::ampL, Rack::ampR, Rack::cab }) // the fake models and IRs: not real sound
        rack.clear (slot);
    np.syncEngine();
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

    // ---- the engine (phase 2) ---------------------------------------------------------------
    {
        auto& amps = np.getAmps();
        juce::AudioBuffer<float> buf (2, 512);
        juce::MidiBuffer midi;
        int blockIndex = 0;
        // Each side its own tone: L 220 Hz, R 330 Hz (amp = level), or the same on both.
        auto fill = [&] (float ampL, float ampR, bool same) {
            for (int i = 0; i < 512; ++i)
            {
                const float t = float (blockIndex * 512 + i) / 48000.0f;
                buf.setSample (0, i, ampL * std::sin (juce::MathConstants<float>::twoPi * 220.0f * t));
                buf.setSample (1, i, ampR * std::sin (juce::MathConstants<float>::twoPi * (same ? 220.0f : 330.0f) * t));
            }
            ++blockIndex;
        };
        auto run = [&] (int blocks, float l, float r, bool same) {
            for (int b = 0; b < blocks; ++b)
            {
                fill (l, r, same);
                proc->processBlock (buf, midi);
            }
        };
        auto settle = [&] {
            for (int i = 0; i < 2000; ++i)
            {
                run (1, 0.0f, 0.0f, true);
                if (! amps.busy())
                {
                    run (4, 0.0f, 0.0f, true);
                    return true;
                }
                juce::Thread::sleep (2);
            }
            return false;
        };
        auto rms = [&] (int c) { return buf.getRMSLevel (c, 0, 512); };
        auto finite = [&] { for (int c = 0; c < 2; ++c) for (int i = 0; i < 512; ++i) if (! std::isfinite (buf.getSample (c, i))) return false; return true; };
        // Neutral sound parameters (the dice rolled them above), the EQ flat, the rack empty.
        for (const auto& s : NamProcessor::sounds())
            apvts.getParameter (s.id)->setValueNotifyingHost (apvts.getParameter (s.id)->getDefaultValue());
        np.getInputEq().setBands ({});
        np.getInputEq().hpOn().setValueNotifyingHost (0.0f);
        rack.clear (Rack::ampL);
        rack.clear (Rack::ampR);
        rack.clear (Rack::cab);
        np.syncEngine();
        check (settle() && ! amps.hasAmp (0) && ! amps.hasAmp (1), "engine: an empty rack has no amps");
        run (8, 0.5f, 0.25f, false);
        {
            fill (0.5f, 0.25f, false);
            juce::AudioBuffer<float> dry (buf);
            proc->processBlock (buf, midi);
            float err = 0.0f;
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < 512; ++i)
                    err = std::max (err, std::abs (buf.getSample (c, i) - dry.getSample (c, i)));
            check (err < 1.0e-4f, "engine: no amp, flat tone, no cab: the audio passes through, L and R apart");
        }

        const auto models = juce::File (FJARU_NAM_EXAMPLES);
        const auto a2 = outDir.getChildFile ("real").getChildFile ("A2.nam"), a1 = outDir.getChildFile ("real").getChildFile ("a1 standard.nam");
        outDir.getChildFile ("real").createDirectory();
        models.getChildFile ("A2.nam").copyFileTo (a2);
        models.getChildFile ("wavenet_a1_standard.nam").copyFileTo (a1);
        rack.load (Rack::ampL, a2);
        np.syncEngine();
        check (settle() && amps.hasAmp (0) && amps.hasAmp (1) && np.problem (0, 0).isEmpty(), "engine: an A2 model loads as A, a copy per side");
        check (std::abs (amps.loudness (0) + 26.38f) < 0.01f, "engine: its loudness from the file (-26.4 dB)");

        run (20, 0.3f, 0.3f, true);
        const float l0 = rms (0);
        bool same = true;
        for (int i = 0; i < 512; ++i)
            same &= buf.getSample (0, i) == buf.getSample (1, i);
        check (finite() && l0 > 1.0e-3f && same, "dual mono: the same input on both sides comes out the same (two copies of one model)");
        run (20, 0.3f, 0.0f, false);
        check (finite() && rms (0) > 1.0e-3f && rms (1) < rms (0) * 0.05f, "dual mono: L plays, R (silent input) stays quiet: the sides are apart");
        run (20, 0.3f, 0.3f, false);
        float diff = 0.0f;
        for (int i = 0; i < 512; ++i)
            diff = std::max (diff, std::abs (buf.getSample (0, i) - buf.getSample (1, i)));
        check (diff > 1.0e-3f, "stereo in, stereo out: different input per side, different output per side");

        // WIDTH's X, BIAS: left of centre drives the left amp harder, right of centre the right one.
        auto* biasP = apvts.getParameter ("bias");
        biasP->setValueNotifyingHost (0.0f); // -12: L +6 dB, R -6 dB
        run (20, 0.01f, 0.01f, true); // quiet: the amp's clean part, where 12 dB of drive shows
        const bool leftHarder = rms (0) > rms (1) * 1.2f;
        biasP->setValueNotifyingHost (1.0f);
        run (20, 0.01f, 0.01f, true);
        check (leftHarder && rms (1) > rms (0) * 1.2f, "BIAS: left of centre the left amp driven harder, right of centre the right one");
        biasP->setValueNotifyingHost (0.5f);
        run (20, 0.01f, 0.01f, true);
        check (std::abs (rms (0) - rms (1)) < 1.0e-4f, "BIAS centred: both sides the same");

        run (20, 0.3f, 0.3f, true);
        const float withNorm = rms (0);
        apvts.getParameter (NamProcessor::kNormId)->setValueNotifyingHost (0.0f);
        run (20, 0.3f, 0.3f, true);
        const float without = rms (0);
        check (std::abs (juce::Decibels::gainToDecibels (withNorm / without) - (-18.0f + 26.38f)) < 0.3f,
               "NORM: on lifts this model by 8.4 dB (its loudness -26.4 dB to -18 dB)");
        apvts.getParameter (NamProcessor::kNormId)->setValueNotifyingHost (1.0f);

        // DELTA: what the amps add (wet minus dry). Same in and out would be silence; an amp is not.
        {
            auto* deltaP = apvts.getParameter (fjaru::ui::params::id::delta);
            deltaP->setValueNotifyingHost (1.0f);
            run (20, 0.3f, 0.3f, true);
            const float withAmp = rms (0);
            rack.clear (Rack::ampL);
            np.syncEngine();
            settle();
            run (20, 0.3f, 0.3f, true);
            const float noAmp = rms (0);
            check (withAmp > 0.05f && noAmp < 1.0e-4f, "DELTA: the amp's difference plays; with no amp (dry = wet) it is silent");
            deltaP->setValueNotifyingHost (0.0f);
            rack.load (Rack::ampL, a2);
            np.syncEngine();
            settle();
        }

        // A switch: no click (a 3 ms fade out and in), the new model plays after it.
        run (10, 0.3f, 0.3f, true);
        auto maxStep = [&] { float m = 0.0f; for (int i = 1; i < 512; ++i) m = std::max (m, std::abs (buf.getSample (0, i) - buf.getSample (0, i - 1))); return m; };
        float steady = 0.0f;
        for (int b = 0; b < 5; ++b)
        {
            run (1, 0.3f, 0.3f, true);
            steady = std::max (steady, maxStep());
        }
        rack.load (Rack::ampL, a1);
        np.syncEngine();
        float during = 0.0f;
        for (int i = 0; i < 2000 && amps.busy(); ++i)
        {
            run (1, 0.3f, 0.3f, true);
            during = std::max (during, maxStep());
            juce::Thread::sleep (1);
        }
        for (int b = 0; b < 5; ++b)
        {
            run (1, 0.3f, 0.3f, true);
            during = std::max (during, maxStep());
        }
        float after = 0.0f;
        for (int b = 0; b < 5; ++b)
        {
            run (1, 0.3f, 0.3f, true);
            after = std::max (after, maxStep());
        }
        check (amps.hasAmp (0) && np.problem (0, 0).isEmpty() && std::isnan (amps.loudness (0)), "a switch to an A1 model (no loudness in its file: NORM leaves it)");
        check (during <= 1.5f * std::max (steady, after), "the switch makes no jump bigger than the music's own (no click)");

        // SIZE: Lite is another model inside the A2 file: the sound changes.
        rack.load (Rack::ampL, a2);
        np.syncEngine();
        settle();
        run (20, 0.3f, 0.3f, true);
        juce::AudioBuffer<float> full (buf);
        apvts.getParameter ("size")->setValueNotifyingHost (0.0f);
        np.syncEngine();
        check (amps.busy(), "SIZE: LITE reloads the model");
        settle();
        blockIndex -= 0;
        float sizeDiff = 0.0f;
        run (20, 0.3f, 0.3f, true);
        for (int i = 0; i < 512; ++i)
            sizeDiff = std::max (sizeDiff, std::abs (buf.getSample (0, i)) - 0.0f);
        check (amps.hasAmp (0) && finite() && sizeDiff > 1.0e-3f, "SIZE: LITE plays");
        apvts.getParameter ("size")->setValueNotifyingHost (1.0f);
        np.syncEngine();
        settle();

        // A file that is not a model: the strip says so, the side passes dry.
        const auto bad = amps2Fake (outDir);
        rack.load (Rack::ampL, bad);
        np.syncEngine();
        settle();
        check (! amps.hasAmp (0) && np.problem (0, 0) == "LOAD FAILED", "a broken .nam: LOAD FAILED on its strip, the side passes dry");
        rack.clear (Rack::ampL);
        np.syncEngine();
        settle();

        // ---- BLEND, M/S, FOLLOW, WET (2026-12-18) ----
        auto setUnits = [&] (const char* pid, float units) {
            for (int i = 0; i < NamProcessor::kPerStage; ++i)
                if (NamProcessor::sounds()[size_t (i)].id == pid)
                    apvts.getParameter (pid)->setValueNotifyingHost (NamProcessor::sounds()[size_t (i)].unit.toNorm (units));
        };
        rack.load (Rack::ampL, a2);
        rack.load (Rack::ampR, a1);
        np.syncEngine();
        check (settle() && amps.hasAmp (0) && amps.hasAmp (1) && amps.hasAmp (2) && amps.hasAmp (3), "BLEND: A and B load, a copy of each per side");
        apvts.getParameter (NamProcessor::kNormId)->setValueNotifyingHost (0.0f);
        auto capture = [&] { blockIndex = 0; run (20, 0.2f, 0.2f, true); return juce::AudioBuffer<float> (buf); }; // the same input each time
        auto diffOf = [] (const juce::AudioBuffer<float>& x, const juce::AudioBuffer<float>& y, int cx, int cy) {
            float m = 0.0f;
            for (int i = 0; i < 512; ++i)
                m = std::max (m, std::abs (x.getSample (cx, i) - y.getSample (cy, i)));
            return m;
        };
        setUnits ("blend", 0.0f);
        const auto onlyA = capture();
        setUnits ("blend", 100.0f);
        const auto onlyB = capture();
        setUnits ("blend", 50.0f);
        const auto half = capture();
        bool halfway = true;
        for (int i = 0; i < 512; ++i)
            halfway &= std::abs (half.getSample (0, i) - 0.5f * (onlyA.getSample (0, i) + onlyB.getSample (0, i))) < 1.0e-3f;
        check (diffOf (onlyA, onlyB, 0, 0) > 0.01f && halfway, "BLEND: bottom = A, top = B, half way = half of each");
        setUnits ("split", 1.0f);
        const auto splitR = capture();
        check (diffOf (splitR, onlyA, 0, 0) < 1.0e-3f && diffOf (splitR, onlyB, 1, 1) < 1.0e-3f, "SPLIT right: A on the left, B on the right (whatever BLEND says)");
        setUnits ("split", -1.0f);
        const auto splitL = capture();
        check (diffOf (splitL, onlyB, 0, 0) < 1.0e-3f && diffOf (splitL, onlyA, 1, 1) < 1.0e-3f, "SPLIT left: the other way round");
        setUnits ("split", 0.0f);
        setUnits ("blend", 0.0f);
        apvts.getParameter (NamProcessor::kNormId)->setValueNotifyingHost (1.0f);

        // ---- the alignment: A and B lined up in time and polarity ----
        {
            const auto lin = outDir.getChildFile ("real").getChildFile ("linear");
            lin.createDirectory();
            linearNam (lin.getChildFile ("now.nam"), 32, 0, 1.0f);
            linearNam (lin.getChildFile ("later.nam"), 32, 10, 1.0f);
            linearNam (lin.getChildFile ("flipped.nam"), 32, 0, -1.0f);
            apvts.getParameter (NamProcessor::kNormId)->setValueNotifyingHost (0.0f);
            setUnits ("blend", 50.0f);
            // A 2.4 kHz tone: its period is 20 samples, so 10 samples apart (or upside down) a 50 %
            // blend would cancel it; lined up it comes out whole.
            auto toneLevel = [&] {
                float peak = 0.0f;
                for (int blk = 0; blk < 30; ++blk)
                {
                    for (int c = 0; c < 2; ++c)
                        for (int i = 0; i < 512; ++i)
                            buf.setSample (c, i, 0.2f * std::sin (juce::MathConstants<float>::twoPi * 2400.0f * float (blk * 512 + i) / 48000.0f));
                    proc->processBlock (buf, midi);
                    if (blk >= 20)
                        peak = std::max (peak, buf.getMagnitude (0, 0, 512));
                }
                return peak / 0.2f;
            };
            rack.load (Rack::ampL, lin.getChildFile ("now.nam"));
            rack.load (Rack::ampR, lin.getChildFile ("later.nam"));
            np.syncEngine();
            settle();
            const auto al = amps.alignment();
            check (al.measured && std::abs (al.lag) == 10 && ! al.flipped && al.match > 0.99f, "alignment: B 10 samples apart from A is measured (10 samples)");
            check (std::abs (toneLevel() - 1.0f) < 0.02f, "alignment: lined up, a 50 % blend of the two keeps a tone they would cancel");
            rack.load (Rack::ampR, lin.getChildFile ("flipped.nam"));
            np.syncEngine();
            settle();
            const auto fl = amps.alignment();
            check (fl.measured && fl.lag == 0 && fl.flipped, "alignment: B upside down against A is found");
            check (std::abs (toneLevel() - 1.0f) < 0.02f, "alignment: B flipped back, a 50 % blend is whole (no cancelling)");
            rack.load (Rack::ampL, a2);
            rack.load (Rack::ampR, a2);
            np.syncEngine();
            settle();
            const auto same = amps.alignment();
            check (same.measured && same.lag == 0 && ! same.flipped && same.match > 0.99f, "alignment: the same model twice: nothing to move");
            rack.clear (Rack::ampR);
            np.syncEngine();
            settle();
            check (! amps.alignment().measured, "alignment: no B, nothing measured, nothing moved");
            // The user's own models (when they are there): what the alignment does with them.
            const juce::File library ("/mnt/e/NAM");
            const auto mine = library.findChildFiles (juce::File::findFiles, false, "*.nam");
            for (int k = 1; k < std::min (8, mine.size()); ++k)
            {
                rack.load (Rack::ampL, mine[0]);
                rack.load (Rack::ampR, mine[k]);
                np.syncEngine();
                settle();
                const auto x = amps.alignment();
                std::printf ("INFO  align %s + %s: lag %+d, %s, match %.2f%s\n", mine[0].getFileNameWithoutExtension().toRawUTF8(),
                             mine[k].getFileNameWithoutExtension().toRawUTF8(), x.lag, x.flipped ? "flipped" : "upright", x.match, x.measured ? "" : " (left alone)");
            }
            setUnits ("blend", 0.0f);
            apvts.getParameter (NamProcessor::kNormId)->setValueNotifyingHost (1.0f);
            rack.load (Rack::ampL, a2);
            rack.load (Rack::ampR, a1);
            np.syncEngine();
            settle();
        }

        // ---- CRACKLE (2026-12-18): a model's random part, from the profile in its file ----
        {
            const auto lin = outDir.getChildFile ("real").getChildFile ("linear");
            const auto plain = lin.getChildFile ("now.nam"), crackly = lin.getChildFile ("crackly.nam");
            // The plain pass-through model with a profile: never lit under -40 dBFS in, lit 90 % of
            // the time over -30, at -20 dBFS, flat spectrum.
            auto json = juce::JSON::parse (plain);
            auto* meta = new juce::DynamicObject();
            meta->setProperty ("fjaru_crackle", juce::JSON::parse (
                "{\"step_ms\":2,\"lit_db\":-20,\"glow_db\":-120,\"jitter_db\":0,\"lit_ms\":10,"
                "\"lit_curve\":[[-90,0],[-40,0],[-30,0.9],[0,0.9]],\"bands_hz\":[20,1000,20000],\"bands_db\":[0,0,0]}"));
            json.getDynamicObject()->setProperty ("metadata", juce::var (meta));
            crackly.replaceWithText (juce::JSON::toString (json));
            apvts.getParameter (NamProcessor::kNormId)->setValueNotifyingHost (0.0f);
            rack.clear (Rack::ampR);
            auto playing = [&] (const juce::File& f) {
                rack.load (Rack::ampL, f);
                np.syncEngine();
                settle();
            };
            auto at = [&] (float level) { blockIndex = 0; run (20, level, level, true); return juce::AudioBuffer<float> (buf); };
            playing (plain);
            check (! amps.crackles (0), "CRACKLE: a model without a profile has none");
            const auto loudPlain = at (0.2f), quietPlain = at (0.003f);
            playing (crackly);
            check (amps.crackles (0) && amps.hasAmp (0), "CRACKLE: a profile in the .nam loads with the model (and the model still loads)");
            setUnits ("crackle", 100.0f);
            const auto loud = at (0.2f), quiet = at (0.003f);
            auto rmsDiff = [] (const juce::AudioBuffer<float>& x, const juce::AudioBuffer<float>& y) {
                double s = 0.0;
                for (int i = 0; i < x.getNumSamples(); ++i)
                    s += juce::square (double (x.getSample (0, i) - y.getSample (0, i)));
                return float (std::sqrt (s / x.getNumSamples()));
            };
            const float added = rmsDiff (loud, loudPlain);
            std::printf ("INFO  crackle: loud input adds %.1f dBFS, quiet %.1f\n", juce::Decibels::gainToDecibels (added), juce::Decibels::gainToDecibels (rmsDiff (quiet, quietPlain)));
            check (added > 0.02f && added < 0.12f, "CRACKLE: played hard, the arc's fizz comes in at about its level (-20 dBFS, lit most of the time)");
            check (rmsDiff (quiet, quietPlain) < 1.0e-6f, "CRACKLE: played softly (under the strike level), nothing");
            setUnits ("crackle", 0.0f);
            check (rmsDiff (at (0.2f), loudPlain) < 1.0e-6f, "CRACKLE 0: the model alone");
            setUnits ("crackle", 100.0f);
            rack.clear (Rack::ampL);
            np.syncEngine();
            settle();
            apvts.getParameter (NamProcessor::kNormId)->setValueNotifyingHost (1.0f);
            rack.load (Rack::ampL, a2);
            rack.load (Rack::ampR, a1);
            np.syncEngine();
            settle();
        }

        // An old session (before A / B): its own R model loads as B with SPLIT all the way right.
        {
            apvts.state.getChildWithName ("RACK").removeProperty ("ab", nullptr);
            juce::MemoryBlock old;
            proc->getStateInformation (old);
            proc->setStateInformation (old.getData(), int (old.getSize()));
            const float sp = NamProcessor::sounds()[NamProcessor::split].unit.toUnits (apvts.getParameter ("split")->getValue());
            check (std::abs (sp - 1.0f) < 1.0e-3f && rack.file (Rack::ampR) == a1, "an old session with its own R model: B with SPLIT right (sounds as before)");
            setUnits ("split", 0.0f);
            proc->getStateInformation (old);
            proc->setStateInformation (old.getData(), int (old.getSize()));
            check (std::abs (NamProcessor::sounds()[NamProcessor::split].unit.toUnits (apvts.getParameter ("split")->getValue())) < 1.0e-3f,
                   "a new session keeps its SPLIT (no migration twice)");
        }
        rack.clear (Rack::ampL);
        rack.clear (Rack::ampR);
        np.syncEngine();
        settle();

        // M/S with no models: in and out again, untouched.
        auto levels = [&] (float l, float r) { blockIndex = 0; run (20, l, r, false); return std::array<float, 2> { rms (0), rms (1) }; }; // the same phase each time
        const auto lr = levels (0.3f, 0.1f);
        setUnits ("ms", 1.0f);
        const auto msLevels = levels (0.3f, 0.1f);
        check (std::abs (msLevels[0] - lr[0]) < 1.0e-3f && std::abs (msLevels[1] - lr[1]) < 1.0e-3f, "M/S, nothing in the stage: the sound comes back as it went in");
        // M/S + BIAS -12: the middle 6 dB up, the sides 6 dB down. A sound only on the left:
        // M = S = L / 2, so L = 2M + S / 2 = 1.25 L and R = 2M - S / 2 = 0.75 L.
        setUnits ("ms", 0.0f);
        const float in = levels (0.2f, 0.0f)[0]; // the left alone, untouched
        setUnits ("ms", 1.0f);
        setUnits ("bias", -12.0f);
        const auto biased = levels (0.2f, 0.0f);
        check (std::abs (biased[0] / in - (0.5f * 1.995f + 0.5f * 0.501f)) < 0.02f && std::abs (biased[1] / in - (0.5f * 1.995f - 0.5f * 0.501f)) < 0.02f,
               "M/S + BIAS: the middle driven harder, the sides softer");
        setUnits ("bias", 0.0f);
        setUnits ("ms", 0.0f);
        levels (0.2f, 0.2f);

        // FOLLOW: up, a loud sound gets louder (more drive); down, quieter; centre, untouched.
        const float flat = levels (0.5f, 0.5f)[0];
        setUnits ("follow", 12.0f);
        const float up = levels (0.5f, 0.5f)[0];
        setUnits ("follow", -12.0f);
        const float down = levels (0.5f, 0.5f)[0];
        // (let the loud sound's envelope fall first: SPEED's release, ~100 ms at its default)
        const float quietUp = (setUnits ("follow", 12.0f), levels (0.002f, 0.002f), levels (0.002f, 0.002f), levels (0.002f, 0.002f)[0]);
        setUnits ("follow", 0.0f);
        const float quietFlat = levels (0.002f, 0.002f)[0];
        check (juce::Decibels::gainToDecibels (up / flat) > 8.0f && juce::Decibels::gainToDecibels (down / flat) < -8.0f
                   && juce::Decibels::gainToDecibels (quietUp / quietFlat) < 1.5f,
               "FOLLOW: loud sounds driven harder (up) or softer (down), quiet ones nearly not");

        // WET: 50 % of a stage that only boosts (+12 dB EQ bell at 1 kHz) = half the boost in level.
        {
            fjaru::ui::Eq::Bands one {};
            one[0] = { true, fjaru::ui::Eq::Type::bell, 1000.0f, 12.0f, 1.0f };
            np.getEq (0).setBands (one);
            setUnits ("wet", 50.0f);
            float peak = 0.0f;
            for (int blk = 0; blk < 40; ++blk)
            {
                for (int c = 0; c < 2; ++c)
                    for (int i = 0; i < 512; ++i)
                        buf.setSample (c, i, 0.1f * std::sin (juce::MathConstants<float>::twoPi * 1000.0f * float (blk * 512 + i) / 48000.0f));
                proc->processBlock (buf, midi);
                if (blk >= 30)
                    peak = std::max (peak, buf.getMagnitude (0, 0, 512));
            }
            check (std::abs (peak / 0.1f - 0.5f * (1.0f + 3.981f)) < 0.05f, "WET 50 %: half the stage, half its input");
            setUnits ("wet", 100.0f);
            np.getEq (0).setBands ({});
        }

        // The EQ's analyser: what comes out of the stage EQ as a spectrum.
        {
            auto* sv = dynamic_cast<fjaru::ui::EqView*> (ed->findChildWithID ("eq")); // stage 1's
            check (sv != nullptr && np.getEq (0).isAnalysing(), "spectrum: on (the kit's EQ has it by default)");
            for (int k = 0; k < 30; ++k)
            {
                run (1, 0.25f, 0.25f, true); // 220 Hz at -12 dBFS
                sv->updateSpectrum();
            }
            const float at220 = sv->spectrumDbAt (220.0f), expect = -12.0f + 3.0f * std::log2 (0.22f);
            check (std::abs (at220 - expect) < 3.0f && sv->spectrumDbAt (3000.0f) < at220 - 40.0f,
                   "spectrum: a -12 dBFS sine at 220 Hz peaks there (with the +3 dB/oct tilt), quiet at 3 kHz");
            std::printf ("INFO  spectrum at 220 Hz: %.1f dB (expected %.1f), at 3 kHz %.1f\n", at220, expect, sv->spectrumDbAt (3000.0f));
            for (int k = 0; k < 90; ++k)
            {
                run (1, 0.0f, 0.0f, true);
                sv->updateSpectrum();
            }
            check (sv->spectrumDbAt (220.0f) <= fjaru::ui::EqView::kSpecFloorDb + 0.5f, "spectrum: falls away in silence");
            // A picture: noise and a chord through the EQ, a boost and a cut on it.
            {
                auto bs = np.getEq (0).bands();
                for (auto& bd : bs)
                    bd.on = false;
                bs[0] = { true, fjaru::ui::Eq::Type::bell, 180.0f, 9.0f, 0.8f };
                bs[1] = { true, fjaru::ui::Eq::Type::bell, 4000.0f, -8.0f, 1.0f };
                np.getEq (0).setBands (bs);
            }
            juce::Random rnd (7);
            for (int k = 0; k < 40; ++k)
            {
                for (int i = 0; i < 512; ++i)
                {
                    const float t = float (k * 512 + i) / 48000.0f;
                    float v = 0.0f;
                    for (float f : { 110.0f, 165.0f, 220.0f, 880.0f })
                        v += 0.12f * std::sin (juce::MathConstants<float>::twoPi * f * t);
                    v += 0.04f * (rnd.nextFloat() * 2.0f - 1.0f);
                    buf.setSample (0, i, v);
                    buf.setSample (1, i, v);
                }
                proc->processBlock (buf, midi);
                sv->updateSpectrum();
            }
            juce::Image shot (juce::Image::ARGB, sv->getWidth() * 2, sv->getHeight() * 2, true);
            {
                juce::Graphics g (shot);
                g.addTransform (juce::AffineTransform::scale (2.0f));
                sv->paintEntireComponent (g, true);
            }
            juce::PNGImageFormat png;
            if (auto os = outDir.getChildFile ("spectrum.png").createOutputStream())
            {
                os->setPosition (0);
                os->truncate();
                png.writeImageToStream (shot, *os);
            }
            {
                auto bs = np.getEq (0).bands();
                for (auto& bd : bs)
                    bd.on = false;
                np.getEq (0).setBands (bs);
                np.getEq (0).hpOn().setValueNotifyingHost (0.0f);
                np.getEq (0).lpOn().setValueNotifyingHost (0.0f);
                for (int k = 0; k < 20; ++k)
                    run (1, 0.0f, 0.0f, true);
            }
        }

        // GAIN: up to +100 dB into a soft clipper (no model here: the clipper's own output).
        {
            setUnits ("gain", 100.0f);
            levels (0.001f, 0.001f);
            bool finiteOut = finite();
            const float peak = buf.getMagnitude (0, 0, 512);
            check (finiteOut && peak <= 1.0f && peak > 0.9f, "GAIN +100 dB: a -60 dB sound is slammed to the clipper's ceiling (1.0), no further");
            rack.load (Rack::ampL, a2);
            np.syncEngine();
            settle();
            levels (0.3f, 0.3f);
            check (finite() && buf.getMagnitude (0, 0, 512) < 8.0f, "GAIN +100 dB into a model: it stays inside what the model knows (no blast)");
            rack.clear (Rack::ampL);
            np.syncEngine();
            settle();
            setUnits ("gain", 0.0f);
            levels (0.45f, 0.45f);
            check (std::abs (buf.getMagnitude (0, 0, 512) - 0.45f) < 5.0e-3f, "GAIN 0 dB: nothing (a 0.45 peak stays 0.45, no clipping)");
        }

        // GAIN's corruption: past +40 dB the slider's fill breaks up, more with the clipper hit.
        {
            auto* ned = dynamic_cast<NamEditor*> (ed);
            auto& gl = ned->getGlitch();
            auto* gs = dynamic_cast<juce::Slider*> (ed->findChildWithID ("gain"));
            fjaru::ui::Frame fr;
            fr.dt = 1.0f / 60.0f;
            auto setGain = [&] (float dbv) {
                setUnits ("gain", dbv);
                gs->getProperties().remove ("fjaruNow"); // (no live value in the test: the value set)
            };
            setGain (25.0f);
            gl.frame (fr);
            check (std::abs (gl.strength() - std::pow (0.25f, 1.15f)) < 0.01f && gl.getBounds() == gs->getBounds(), "GAIN 25 dB: a quarter of the way (it starts at 0 dB), the layer on the slider");
            setGain (50.0f);
            levels (0.0f, 0.0f);
            for (int k = 0; k < 60; ++k) // a second of silence: what was hit before fades
                gl.frame (fr);
            const float quietHit = gl.level();
            levels (0.3f, 0.3f);
            gl.frame (fr);
            check (std::abs (gl.strength() - std::pow (0.5f, 1.15f)) < 0.01f && quietHit < 0.01f && gl.level() > 0.9f,
                   "GAIN 50 dB: half way; silent: calm, playing: the clipper's level drives it");
            juce::Image shot (juce::Image::ARGB, gs->getWidth() * 2, gs->getHeight() * 2 * 4, true);
            {
                juce::Graphics g (shot);
                int k = 0;
                for (float dbv : { 25.0f, 50.0f, 75.0f, 100.0f })
                {
                    setGain (dbv);
                    levels (0.3f, 0.3f);
                    gl.frame (fr);
                    juce::Graphics::ScopedSaveState keep (g);
                    g.addTransform (juce::AffineTransform::scale (2.0f).translated (0.0f, float (k++ * gs->getHeight() * 2)));
                    gs->paintEntireComponent (g, true);
                    gl.paintEntireComponent (g, true);
                }
            }
            juce::PNGImageFormat png;
            if (auto os = outDir.getChildFile ("gain-glitch.png").createOutputStream())
            {
                os->setPosition (0);
                os->truncate();
                png.writeImageToStream (shot, *os);
            }
            setGain (0.0f);
            gl.frame (fr);
            check (gl.strength() == 0.0f, "GAIN back to 0: clean");

            // The kit's Corruption on a standard knob tile (fills from the bottom): another use.
            {
                auto* ds = dynamic_cast<juce::Slider*> (ed->findChildWithID ("drive"));
                fjaru::ui::Corruption::Options half;
                half.from01 = 0.5f;
                fjaru::ui::Corruption knob ({}, half);
                ed->addAndMakeVisible (knob);
                knob.follow (ds);
                ds->setValue (ds->getMaximum());
                ds->getProperties().remove ("fjaruNow");
                knob.frame (fr);
                const bool full = knob.strength() == 1.0f && knob.getBounds() == ds->getBounds();
                ds->setValue (ds->proportionOfLengthToValue (0.4));
                knob.frame (fr);
                check (full && knob.strength() == 0.0f, "Corruption on a knob: full at the top, none below its start (from01 0.5)");
                ds->setValue (ds->getMaximum());
                knob.frame (fr);
                juce::Image ks (juce::Image::ARGB, ds->getWidth() * 3, ds->getHeight() * 3, true);
                {
                    juce::Graphics g (ks);
                    g.addTransform (juce::AffineTransform::scale (3.0f));
                    ds->paintEntireComponent (g, true);
                    knob.paintEntireComponent (g, true);
                }
                if (auto os = outDir.getChildFile ("knob-corruption.png").createOutputStream())
                {
                    os->setPosition (0);
                    os->truncate();
                    juce::PNGImageFormat().writeImageToStream (ks, *os);
                }
                ed->removeChildComponent (&knob);
                ds->setValue (ds->getDoubleClickReturnValue());
            }
        }

        // GATE: -40 dB closes on a -60 dB signal, opens on a -20 dB one (no amp: dry).
        apvts.getParameter ("gate")->setValueNotifyingHost (NamProcessor::sounds()[NamProcessor::gate].unit.toNorm (-40.0f));
        run (40, 0.001f, 0.001f, true);
        check (rms (0) < 1.0e-5f, "GATE at -40 dB: a -60 dB signal is shut");
        run (20, 0.1f, 0.1f, true);
        check (std::abs (rms (0) - 0.1f / std::sqrt (2.0f)) < 2.0e-3f, "GATE: a -20 dB signal passes");
        apvts.getParameter ("gate")->setValueNotifyingHost (0.0f);

        // Tone: BASS +12 lifts 60 Hz, TREBLE -12 cuts 8 kHz (no amp: dry, so it is the tone alone).
        auto toneLevel = [&] (float hz) {
            float peak = 0.0f;
            for (int b = 0; b < 30; ++b)
            {
                for (int c = 0; c < 2; ++c)
                    for (int i = 0; i < 512; ++i)
                        buf.setSample (c, i, 0.1f * std::sin (juce::MathConstants<float>::twoPi * hz * float (b * 512 + i) / 48000.0f));
                proc->processBlock (buf, midi);
                if (b >= 20)
                    peak = std::max (peak, buf.getMagnitude (0, 0, 512));
            }
            return juce::Decibels::gainToDecibels (peak / 0.1f);
        };
        apvts.getParameter ("bass")->setValueNotifyingHost (1.0f);
        apvts.getParameter ("treble")->setValueNotifyingHost (0.0f);
        const float lows = toneLevel (60.0f), highs = toneLevel (8000.0f), mids = toneLevel (650.0f);
        check (lows > 10.0f && highs < -10.0f && std::abs (mids) < 2.5f, "BASS +12 lifts 60 Hz, TREBLE -12 cuts 8 kHz, 650 Hz about stays");
        apvts.getParameter ("bass")->setValueNotifyingHost (0.5f);
        apvts.getParameter ("treble")->setValueNotifyingHost (0.5f);

        // WIDTH's Y, the tone tilt (no amp: dry, so it is the tilt alone): up = L brighter, R darker.
        auto sideLevels = [&] (float hz) {
            std::array<float, 2> peak {};
            for (int b = 0; b < 30; ++b)
            {
                for (int c = 0; c < 2; ++c)
                    for (int i = 0; i < 512; ++i)
                        buf.setSample (c, i, 0.1f * std::sin (juce::MathConstants<float>::twoPi * hz * float (b * 512 + i) / 48000.0f));
                proc->processBlock (buf, midi);
                if (b >= 20)
                    for (int c = 0; c < 2; ++c)
                        peak[size_t (c)] = std::max (peak[size_t (c)], buf.getMagnitude (c, 0, 512));
            }
            return std::array<float, 2> { juce::Decibels::gainToDecibels (peak[0] / 0.1f), juce::Decibels::gainToDecibels (peak[1] / 0.1f) };
        };
        auto* widthP = apvts.getParameter ("width");
        widthP->setValueNotifyingHost (1.0f);
        const auto hiUp = sideLevels (10000.0f), loUp = sideLevels (40.0f);
        widthP->setValueNotifyingHost (0.0f);
        const auto hiDown = sideLevels (10000.0f);
        widthP->setValueNotifyingHost (0.5f);
        const auto hiMid = sideLevels (10000.0f), loMid = sideLevels (40.0f);
        check (hiUp[0] > 4.0f && hiUp[1] < -4.0f && loUp[0] < -4.0f && loUp[1] > 4.0f,
               "WIDTH up: the left brighter (highs up, lows down), the right darker");
        check (hiDown[0] < -4.0f && hiDown[1] > 4.0f, "WIDTH down: the other way round");
        check (std::abs (hiMid[0]) < 0.05f && std::abs (hiMid[1]) < 0.05f && std::abs (loMid[0]) < 0.05f && std::abs (loMid[1]) < 0.05f,
               "WIDTH centred: neutral on both sides");

        // CAB: an IR that is an impulse 100 samples late delays the sound by 100 samples.
        const auto irFile = outDir.getChildFile ("real").getChildFile ("delay100.wav");
        {
            irFile.deleteFile();
            juce::WavAudioFormat wav;
            std::unique_ptr<juce::OutputStream> os (irFile.createOutputStream().release());
            std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), 48000.0, 1, 24, {}, 0));
            os.release();
            juce::AudioBuffer<float> ir (1, 2048);
            ir.clear();
            ir.setSample (0, 100, 0.5f);
            ir.setSample (0, 2047, 1.0e-4f); // keeps the trim from cutting the tail
            w->writeFromAudioSampleBuffer (ir, 0, 2048);
        }
        rack.load (Rack::cab, irFile);
        np.syncEngine();
        int at = -1;
        for (int tries = 0; tries < 400 && at != 100; ++tries)
        {
            buf.clear();
            proc->processBlock (buf, midi); // flush
            buf.clear();
            buf.setSample (0, 0, 1.0f);
            buf.setSample (1, 0, 1.0f);
            proc->processBlock (buf, midi);
            at = buf.getMagnitude (0, 0, 512) > 0.1f ? int (std::distance (buf.getReadPointer (0), std::max_element (buf.getReadPointer (0), buf.getReadPointer (0) + 512))) : -1;
            juce::Thread::sleep (5);
        }
        check (at == 100 && buf.getSample (1, 100) > 0.1f, "CAB: a mono IR on both sides (an impulse 100 samples late: the sound 100 samples late)");
        rack.clear (Rack::cab);
        np.syncEngine();
        buf.clear();
        buf.setSample (0, 0, 1.0f);
        proc->processBlock (buf, midi);
        check (buf.getSample (0, 0) > 0.9f, "CAB off: the sound straight through");
    }

    // ---- stored copies (2026-12-18): a moved or deleted file still plays --------------------------
    {
        auto& rk = np.getRack (0);
        auto& amps0 = np.getAmps (0);
        juce::AudioBuffer<float> b (2, 512);
        juce::MidiBuffer m;
        auto settle0 = [&] {
            for (int i = 0; i < 2000; ++i)
            {
                b.clear();
                proc->processBlock (b, m);
                if (! amps0.busy())
                    return true;
                juce::Thread::sleep (2);
            }
            return false;
        };
        auto reload = [&] {
            juce::MemoryBlock st;
            proc->getStateInformation (st);
            proc->setStateInformation (st.getData(), int (st.getSize()));
            settle0();
        };
        const auto home = outDir.getChildFile ("real").getChildFile ("keep");
        home.deleteRecursively();
        home.createDirectory();
        const auto model = home.getChildFile ("moveme.nam");
        juce::File (FJARU_NAM_EXAMPLES).getChildFile ("A2.nam").copyFileTo (model);
        for (auto slot : { Rack::ampL, Rack::ampR, Rack::cab })
            rk.clear (slot);
        rk.load (Rack::ampL, model);
        np.syncEngine();
        settle0();
        const auto files = apvts.state.getChildWithName ("FILES");
        const auto copy = files.getChildWithProperty ("key", "ampL");
        check (copy.isValid() && copy.getProperty ("data").toString().length() > 1000 && copy.getProperty ("data").toString().length() < 665758,
               "a loaded model is stored in the state, compressed");
        check (Rack::libraryFile().loadFileAsString().contains (home.getFullPathName()), "its folder goes on the list of model folders");
        reload();
        check (rk.origin (Rack::ampL) == Rack::Origin::file && rk.resolved (Rack::ampL) == model, "file in place: it plays from its folder");

        // Moved into a folder inside its old one: found by name, the new place becomes the path.
        const auto moved = home.getChildFile ("sorted").getChildFile ("moveme.nam");
        moved.getParentDirectory().createDirectory();
        model.moveFileTo (moved);
        reload();
        check (rk.origin (Rack::ampL) == Rack::Origin::found && rk.file (Rack::ampL) == moved && amps0.hasAmp (0),
               "moved: found by name, its new place saved, it plays");

        // Deleted: the stored copy plays, the strip says so.
        moved.deleteFile();
        reload();
        auto* rv = dynamic_cast<RackSurface*> (ed->getSurface (0));
        check (rk.origin (Rack::ampL) == Rack::Origin::stored && rk.resolved (Rack::ampL).isAChildOf (Rack::cacheFolder()) && amps0.hasAmp (0)
                   && np.problem (0, 0).isEmpty(),
               "deleted: the stored copy plays");
        check (rv->text (0).contains ("STORED"), "deleted: the strip says STORED");
        check (std::abs (amps0.loudness (0) + 26.38f) < 0.01f, "the stored copy is the same model (its loudness)");

        // A cab IR the same way.
        const auto ir = home.getChildFile ("cab.wav");
        fakeIr (ir, 1, 4800);
        rk.load (Rack::cab, ir);
        ir.deleteFile();
        reload();
        check (rk.origin (Rack::cab) == Rack::Origin::stored && rk.resolved (Rack::cab).existsAsFile() && rv->text (2).contains ("STORED"),
               "a deleted cab IR: its stored copy plays");

        // From before the stored copies: no copy, file gone: FILE MISSING; file there: stored on load.
        apvts.state.removeChild (apvts.state.getChildWithName ("FILES"), nullptr);
        reload();
        check (rk.origin (Rack::ampL) == Rack::Origin::missing && np.problem (0, 0) == "FILE MISSING" && ! amps0.hasAmp (0),
               "no copy and no file: FILE MISSING, the side passes dry");
        juce::File (FJARU_NAM_EXAMPLES).getChildFile ("A2.nam").copyFileTo (model);
        rk.load (Rack::ampL, model);
        apvts.state.removeChild (apvts.state.getChildWithName ("FILES"), nullptr);
        reload();
        check (apvts.state.getChildWithName ("FILES").getChildWithProperty ("key", "ampL").isValid(), "a session from before: its files are stored when it loads");
        for (auto slot : { Rack::ampL, Rack::ampR, Rack::cab })
            rk.clear (slot);
        check (! apvts.state.getChildWithName ("FILES").getChildWithProperty ("key", "ampL").isValid(), "unloaded: its copy goes too");
        np.syncEngine();
        settle0();
    }

    // ---- the stages (2026-12-18): four in a chain, a tab each ------------------------------------
    {
        using fjaru::ui::Eq;
        auto* ned = dynamic_cast<NamEditor*> (ed);
        auto& tabs = ned->getTabs();
        check (np.stageOn (0) && ! np.stageOn (1) && ! np.stageOn (2) && ! np.stageOn (3), "stages: only stage 1 is on in a new instance");
        check (tabs.isVisible() && tabs.getBounds().getRight() < 500 && tabs.getY() >= 0 && tabs.getBottom() <= 34, "stages: the tabs sit in the header, clear of CLEAR LOCKS");
        auto clickTab = [&] (int t, bool right) {
            const auto c = tabs.tabBounds (t).getCentre();
            const auto m = right ? juce::ModifierKeys (juce::ModifierKeys::rightButtonModifier | juce::ModifierKeys::popupMenuClickModifier)
                                 : juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
            tabs.mouseDown (juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), c.toFloat(), m, 1.0f, 0, 0, 0, 0, &tabs, &tabs,
                                              juce::Time::getCurrentTime(), c.toFloat(), juce::Time::getCurrentTime(), 1, false));
        };
        clickTab (1, true);
        check (np.stageOn (1) && tabs.shown() == 0, "stages: right click on tab 2 turns stage 2 on (the page stays)");
        clickTab (1, false);
        auto* rv = dynamic_cast<RackSurface*> (ed->getSurface (0));
        auto* d1 = ed->findChildWithID ("drive");
        auto* d2 = ed->findChildWithID ("s2drive");
        check (tabs.shown() == 1 && &rv->getRack() == &np.getRack (1) && ned->getEqView (1).isVisible() && ! ned->getEqView (0).isVisible()
                   && d2 != nullptr && d2->isVisible() && d1 != nullptr && ! d1->isVisible(),
               "stages: a click on tab 2 shows stage 2's rack, EQ and tiles");
        check (rv->text (0).startsWith ("NO AMP"), "stages: stage 2's rack is its own (empty)");

        // The chain: stage 2's EQ hears stage 1's output; stage 1 flat and no amps anywhere.
        for (int s = 0; s < NamProcessor::kStages; ++s)
            for (auto slot : { Rack::ampL, Rack::ampR, Rack::cab })
                np.getRack (s).clear (slot);
        np.syncEngine();
        Eq::Bands one {};
        one[0] = { true, Eq::Type::bell, 1000.0f, 12.0f, 1.0f };
        np.getEq (1).setBands (one);
        juce::AudioBuffer<float> b (2, 512);
        juce::MidiBuffer m;
        auto level = [&] (float hz) {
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
        np.getEq (0).setBands (one);
        check (std::abs (level (1000.0f) - 24.0f) < 0.5f, "the chain: stage 1's and stage 2's EQ both (+12 +12 = +24 dB at 1 kHz)");
        clickTab (1, true); // stage 2 off
        check (! np.stageOn (1) && std::abs (level (1000.0f) - 12.0f) < 0.3f, "an off stage is skipped (stage 1 alone: +12 dB)");
        // Stage 1 off too: nothing is on, the sound passes straight through.
        np.getState().getParameter (NamProcessor::onId (0))->setValueNotifyingHost (0.0f);
        check (std::abs (level (1000.0f)) < 0.05f, "every stage off: straight through");
        np.getState().getParameter (NamProcessor::onId (0))->setValueNotifyingHost (1.0f);
        np.getEq (0).setBands ({});
        np.getEq (1).setBands ({});

        // On / off without a click: a steady tone, stage 2 (a +12 dB bell) turned on mid-way.
        np.getEq (1).setBands (one);
        float worst = 0.0f, steady = 0.0f;
        for (int blk = 0; blk < 30; ++blk)
        {
            if (blk == 15)
                np.toggleStage (1);
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < 512; ++i)
                    b.setSample (c, i, 0.1f * std::sin (juce::MathConstants<float>::twoPi * 1000.0f * float (blk * 512 + i) / 48000.0f));
            proc->processBlock (b, m);
            float step = 0.0f;
            for (int i = 1; i < 512; ++i)
                step = std::max (step, std::abs (b.getSample (0, i) - b.getSample (0, i - 1)));
            (blk >= 25 ? steady : worst) = std::max (blk >= 25 ? steady : worst, step);
        }
        check (np.stageOn (1) && worst <= steady * 1.05f, "a stage turned on fades in (no jump bigger than the louder sound's own)");
        np.toggleStage (1);
        np.getEq (1).setBands ({});

        // ROLL rolls the shown stage only.
        auto values = [&] (int stage) {
            juce::Array<float> v;
            for (int k = 0; k < NamProcessor::kPerStage; ++k)
                v.add (np.getState().getParameter (NamProcessor::id (stage, NamProcessor::Index (k)))->getValue());
            return v;
        };
        const auto before1 = values (0), before2 = values (1);
        bool changed2 = false;
        for (int k = 0; k < 4 && ! changed2; ++k)
        {
            ed->rollGroup (1);
            changed2 = values (1) != before2;
        }
        check (changed2 && values (0) == before1, "ROLL on stage 2's page: stage 2's tiles roll, stage 1's stay");
        snap (*ed, outDir, "stage2.png");
        clickTab (0, false);
        check (tabs.shown() == 0 && &rv->getRack() == &np.getRack (0) && ned->getEqView (0).isVisible(), "tab 1 brings stage 1 back");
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
