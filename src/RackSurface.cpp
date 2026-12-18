#include "RackSurface.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include "fjaru_ui/PixelFont.h"
#include "fjaru_ui/Placeholder.h"
#include "fjaru_ui/Style.h"
#include "fjaru_ui/Texture.h"

namespace st = fjaru::ui::style;
namespace tx = fjaru::ui::texture;

namespace
{
const char* tags[] { "A", "B", "CAB" };

juce::Colour stripColour (int strip)
{
    return strip == 0 ? st::scheme().main : strip == 1 ? st::scheme().second : st::textDim;
}
} // namespace

RackSurface::RackSurface (Rack& r) : rack (&r)
{
    rack->addChangeListener (this);
    pickFile = [this] (int strip) { openPicker (strip); };
}

RackSurface::~RackSurface() { rack->removeChangeListener (this); }

void RackSurface::setRack (Rack& r)
{
    if (&r == rack)
        return;
    rack->removeChangeListener (this);
    rack = &r;
    rack->addChangeListener (this);
    shownProblems = {};
    hover (hovered);
    repaint();
}

juce::Rectangle<int> RackSurface::stripBounds (int strip) const
{
    return { 0, strip * kStripBlocks * tx::step, getWidth(), kStripBlocks * tx::step - tx::gutter };
}

int RackSurface::stripAt (juce::Point<int> p) const
{
    for (int s = 0; s < Rack::numSlots; ++s)
        if (stripBounds (s).contains (p))
            return s;
    return -1;
}

const RackSurface::Info& RackSurface::info (const juce::File& f)
{
    const auto path = f.getFullPathName();
    if (auto it = infos.find (path); it != infos.end())
        return it->second;
    Info i;
    i.name = f.getFileNameWithoutExtension();
    if (f.hasFileExtension ("nam"))
    {
        const auto json = juce::JSON::parse (f);
        const auto meta = json["metadata"];
        if (meta["name"].toString().isNotEmpty())
            i.name = meta["name"].toString();
        const auto make = meta["gear_make"].toString(), model = meta["gear_model"].toString();
        const auto gear = model.containsIgnoreCase (make) ? model : (make + " " + model).trim();
        const auto arch = json["architecture"].toString();
        const auto kind = arch == "SlimmableContainer" ? juce::String ("A2") : arch.isEmpty() ? juce::String ("?") : "A1";
        const auto crackles = meta["fjaru_crackle"].isObject() ? juce::String ("  CRACKLE") : juce::String(); // (Crackle.h)
        i.detail = gear.isEmpty() ? kind + crackles : kind + crackles + "  " + gear;
        if (json.isVoid())
            i.detail = "NOT A NAM FILE";
    }
    else
    {
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        if (std::unique_ptr<juce::AudioFormatReader> r { formats.createReaderFor (f) })
            i.detail = "IR  " + juce::String (r->numChannels == 1 ? "MONO" : "STEREO") + "  "
                     + juce::String (1000.0 * double (r->lengthInSamples) / r->sampleRate, 0) + " MS";
        else
            i.detail = "NOT A WAV FILE";
    }
    return infos[path] = i;
}

juce::String RackSurface::text (int strip)
{
    const auto s = Rack::Slot (strip);
    if (s == Rack::ampR && rack->linked())
        return "NO MODEL\nBLEND A SECOND IN";
    const auto f = rack->file (s);
    if (f == juce::File())
        return s == Rack::cab ? "NO CAB" : "NO AMP";
    // The file that plays (moved: found by name; gone: the stored copy), named as the saved one.
    const auto played = rack->resolved (s);
    if (played == juce::File())
        return f.getFileNameWithoutExtension() + "\n";
    const auto& i = info (played);
    return i.name + "\n" + (rack->origin (s) == Rack::Origin::stored ? "STORED  " : "") + i.detail;
}

void RackSurface::paint (juce::Graphics& g)
{
    const auto off = tx::editorOffset (*this);
    const int col0 = (off.x - tx::originX) / tx::step, row0 = (off.y - tx::originY) / tx::step;
    const int stripRows = Rack::numSlots * kStripBlocks;

    // Below the strips: the calm empty grid.
    tx::paintEmpty (g, *this, getLocalBounds().withTrimmedTop (stripRows * tx::step));

    // The strips light the texture under them: the tag in its colour, the name's blocks quieter.
    tx::paintBlocks (g, *this, getLocalBounds().withHeight (stripRows * tx::step - tx::gutter), [&] (int col, int row) {
        const int strip = (row - row0) / kStripBlocks;
        if (strip < 0 || strip >= Rack::numSlots)
            return std::optional<tx::Block>();
        const bool filled = rack->file (Rack::Slot (strip)) != juce::File();
        auto b = tx::backdrop (col, row, 0);
        b.colour = stripColour (strip);
        if (col - col0 < 2)
            b.level = std::max (b.level, filled ? 0.55f : 0.2f);
        else
            b.alpha *= filled ? 0.7f : 0.35f;
        return std::optional<tx::Block> (b);
    });

    for (int s = 0; s < Rack::numSlots; ++s)
    {
        const auto r = stripBounds (s);
        const auto colour = stripColour (s);
        const bool filled = rack->file (Rack::Slot (s)) != juce::File();
        auto tag = r.withWidth (kStripBlocks * tx::step - tx::gutter);
        g.setColour (colour.withAlpha (filled ? 0.30f : 0.12f));
        g.fillRect (tag);
        g.setColour (st::dim (colour, filled ? 0.8f : 0.4f));
        g.drawRect (r, 1);
        g.setColour (filled ? st::light : st::textDim);
        fjaru::ui::pixel::draw (g, tags[s], tag, juce::Justification::centred, 2);

        auto body = r.withTrimmedLeft (tag.getWidth() + 10).withTrimmedRight (6);
        const auto lines = juce::StringArray::fromLines (text (s));
        const auto trouble = problemOf != nullptr ? problemOf (s) : juce::String();
        if (lines.size() == 1)
        {
            g.setColour (st::textDim);
            fjaru::ui::pixel::draw (g, lines[0], body, juce::Justification::centredLeft, 2);
        }
        else
        {
            g.setColour (st::light);
            g.setFont (juce::Font (st::ui (19.0f)));
            g.drawText (lines[0], body.withTrimmedTop (8).withHeight (22), juce::Justification::centredLeft, false);
            g.setColour (trouble.isEmpty() ? st::textDim : st::signalRed);
            g.setFont (juce::Font (st::ui (14.0f)));
            g.drawText (trouble.isEmpty() ? lines[1] : trouble, body.withTrimmedTop (32).withHeight (18), juce::Justification::centredLeft, false);
        }
        if (s == hovered)
        {
            g.setColour (st::ionCyan);
            g.drawRect (r, 1);
        }
    }
}

juce::String RackSurface::hint (int strip) const
{
    static const juce::String hints[] {
        "A: the amp model (a .nam), one copy per side (a stereo sound stays stereo). Click: pick a file.\n"
        "Wheel: the next / previous model in its folder. Right click: unload. The dice picks a random model from this folder.",
        "B: a second model, mixed with A by BLEND (up / down), or one per side by BLEND's SPLIT (across).\n"
        "Click: pick a file. Wheel: step through its folder (A's when empty). Right click: unload.",
        "CAB: a speaker cabinet, an impulse response (.wav) after both amps (a mono IR on each side, a stereo IR L / R).\n"
        "Click: pick a file. Wheel: the next / previous IR in its folder. Right click: off. Drop a .wav anywhere on the rack.",
    };
    return strip < 0 ? juce::String() : fjaru::ui::placeholderHint (*this, hints[strip]);
}

void RackSurface::frame (const fjaru::ui::Frame&)
{
    // Problems arrive when a load finishes (the engine's thread): redraw when they change.
    juce::String now;
    for (int s = 0; s < Rack::numSlots && problemOf != nullptr; ++s)
        now << problemOf (s) << "|";
    if (now != shownProblems)
    {
        shownProblems = now;
        repaint();
    }
}

void RackSurface::hover (int strip)
{
    if (strip != hovered)
    {
        hovered = strip;
        setTooltip (hint (strip));
        repaint();
    }
}

void RackSurface::mouseMove (const juce::MouseEvent& e) { hover (stripAt (e.getPosition())); }
void RackSurface::mouseExit (const juce::MouseEvent&) { hover (-1); }

void RackSurface::mouseDown (const juce::MouseEvent& e)
{
    const int s = stripAt (e.getPosition());
    if (s < 0)
        return;
    if (e.mods.isPopupMenu())
        rack->clear (Rack::Slot (s));
    else if (e.mods.isLeftButtonDown() && pickFile)
        pickFile (s);
}

void RackSurface::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const int s = stripAt (e.getPosition());
    if (s < 0)
        return;
    // One notch (0.25 on most mice) is one file; smooth wheels add up to a step.
    wheelRest += w.deltaY * (w.isReversed ? -1.0f : 1.0f) / 0.25f;
    const int steps = int (wheelRest);
    wheelRest -= float (steps);
    if (steps != 0)
        rack->step (Rack::Slot (s), -steps); // wheel down (negative) = next
}

bool RackSurface::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (const auto& f : files)
        if (juce::File (f).hasFileExtension ("nam;wav"))
            return true;
    return false;
}

void RackSurface::filesDropped (const juce::StringArray& files, int x, int y)
{
    const int at = std::max (0, stripAt ({ x, y }));
    for (const auto& path : files)
    {
        const juce::File f (path);
        if (f.hasFileExtension ("wav"))
            rack->load (Rack::cab, f);
        else if (f.hasFileExtension ("nam"))
            rack->load (at == Rack::cab ? Rack::ampL : Rack::Slot (at), f);
    }
}

void RackSurface::openPicker (int strip)
{
    const auto s = Rack::Slot (strip);
    const auto now = rack->playing (s);
    chooser = std::make_unique<juce::FileChooser> (s == Rack::cab ? "Cab impulse response" : juce::String ("Amp model (") + tags[strip] + ")",
                                                   now == juce::File() ? juce::File() : now.getParentDirectory(),
                                                   s == Rack::cab ? "*.wav" : "*.nam");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this, s] (const juce::FileChooser& fc) {
                              if (fc.getResult() != juce::File())
                                  rack->load (s, fc.getResult());
                          });
}
