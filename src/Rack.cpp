#include "Rack.h"

namespace
{
const juce::Identifier rackId { "RACK" };
}

Rack::Rack (juce::AudioProcessorValueTreeState& s) : apvts (s) {}

juce::Identifier Rack::key (Slot s)
{
    static const juce::Identifier keys[] { "ampL", "ampR", "cab" };
    return keys[s];
}

juce::File Rack::file (Slot s) const
{
    const auto path = apvts.state.getChildWithName (rackId).getProperty (key (s)).toString();
    return juce::File::isAbsolutePath (path) ? juce::File (path) : juce::File();
}

void Rack::set (Slot s, const juce::File& f)
{
    auto node = apvts.state.getOrCreateChildWithName (rackId, nullptr);
    if (f == juce::File())
        node.removeProperty (key (s), nullptr);
    else
        node.setProperty (key (s), f.getFullPathName(), nullptr);
    sendChangeMessage();
}

bool Rack::accepts (Slot s, const juce::File& f)
{
    return f.hasFileExtension (s == cab ? "wav" : "nam");
}

void Rack::load (Slot s, const juce::File& f)
{
    if (accepts (s, f))
        set (s, f);
}

juce::Array<juce::File> Rack::siblings (Slot s) const
{
    const auto f = playing (s);
    juce::Array<juce::File> out;
    if (f == juce::File())
        return out;
    out = f.getParentDirectory().findChildFiles (juce::File::findFiles, false, s == cab ? "*.wav" : "*.nam");
    struct ByName
    {
        static int compareElements (const juce::File& a, const juce::File& b) { return a.getFileName().compareNatural (b.getFileName()); }
    } byName;
    out.sort (byName);
    return out;
}

bool Rack::step (Slot s, int dir)
{
    const auto all = siblings (s);
    if (all.size() < 2)
        return false;
    const int at = std::max (0, all.indexOf (playing (s)));
    set (s, all[(at + dir % all.size() + all.size()) % all.size()]);
    return true;
}

void Rack::clear (Slot s) { set (s, {}); }

juce::var Rack::save() const { return file (ampL).getFullPathName(); }

void Rack::restore (const juce::var& v)
{
    if (v.isString())
        set (ampL, juce::File::isAbsolutePath (v.toString()) ? juce::File (v.toString()) : juce::File());
}

void Rack::roll (juce::Random& random)
{
    const auto all = siblings (ampL);
    if (all.size() < 2)
        return;
    const int at = all.indexOf (file (ampL));
    int pick = random.nextInt (all.size() - 1);
    if (at >= 0 && pick >= at)
        ++pick; // never the one already there
    set (ampL, all[pick]);
}
