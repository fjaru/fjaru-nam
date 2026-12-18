#include "Rack.h"

namespace
{
const juce::Identifier rackId { "RACK" }, filesId { "FILES" }, fileId { "F" }, keyId { "key" }, nameId { "name" },
    dataId { "data" }, sizeId { "size" };

juce::StringArray readLibrary()
{
    juce::StringArray dirs;
    dirs.addLines (Rack::libraryFile().loadFileAsString());
    dirs.removeEmptyStrings();
    return dirs;
}

void addToLibrary (const juce::File& dir)
{
    auto dirs = readLibrary();
    if (dirs.contains (dir.getFullPathName()))
        return;
    dirs.add (dir.getFullPathName());
    while (dirs.size() > 64)
        dirs.remove (0);
    Rack::libraryFile().getParentDirectory().createDirectory();
    Rack::libraryFile().replaceWithText (dirs.joinIntoString ("\n"));
}
} // namespace

juce::File& Rack::libraryFile()
{
    static juce::File f = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                              .getChildFile ("fjaru")
                              .getChildFile ("fjaru-nam")
                              .getChildFile ("folders.txt");
    return f;
}

juce::File& Rack::cacheFolder()
{
    static juce::File f = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                              .getChildFile ("fjaru")
                              .getChildFile ("fjaru-nam")
                              .getChildFile ("stored");
    return f;
}

Rack::Rack (juce::AudioProcessorValueTreeState& s, int stage)
    : apvts (s), stageIndex (stage), prefix (stage == 0 ? juce::String() : "s" + juce::String (stage + 1))
{
}

juce::Identifier Rack::key (Slot s) const
{
    static const char* names[] { "ampL", "ampR", "cab" };
    return prefix + names[s];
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
    store (s, f);
    if (f.existsAsFile())
        addToLibrary (f.getParentDirectory());
    refresh (s);
    sendChangeMessage();
}

void Rack::store (Slot s, const juce::File& f)
{
    auto files = apvts.state.getOrCreateChildWithName (filesId, nullptr);
    auto old = files.getChildWithProperty (keyId, key (s).toString());
    if (old.isValid() && f != juce::File() && ! f.existsAsFile() && old.getProperty (nameId).toString() == f.getFileName())
        return; // the same file again, gone from its folder (a like, back): its copy stays
    if (old.isValid())
        files.removeChild (old, nullptr);
    if (! f.existsAsFile() || f.getSize() > kMaxStored)
        return;
    juce::MemoryBlock packed;
    {
        juce::MemoryOutputStream out (packed, false);
        juce::GZIPCompressorOutputStream zip (out, 9);
        juce::FileInputStream in (f);
        if (! in.openedOk())
            return;
        zip.writeFromInputStream (in, -1);
    }
    juce::ValueTree node (fileId);
    node.setProperty (keyId, key (s).toString(), nullptr);
    node.setProperty (nameId, f.getFileName(), nullptr);
    node.setProperty (sizeId, juce::String (f.getSize()), nullptr);
    node.setProperty (dataId, packed.toBase64Encoding(), nullptr);
    files.appendChild (node, nullptr);
}

void Rack::stateLoaded()
{
    for (int s = 0; s < numSlots; ++s)
    {
        refresh (Slot (s));
        // A session from before the stored copies: store the files it has now.
        const auto stored = apvts.state.getChildWithName (filesId).getChildWithProperty (keyId, key (Slot (s)).toString());
        if (! stored.isValid() && resolvedFiles[size_t (s)].existsAsFile() && origins[size_t (s)] != Origin::stored)
            store (Slot (s), resolvedFiles[size_t (s)]);
    }
    sendChangeMessage();
}

void Rack::refresh (Slot s)
{
    const auto f = file (s);
    auto& out = resolvedFiles[size_t (s)];
    auto& how = origins[size_t (s)];
    if (f == juce::File())
    {
        out = juce::File();
        how = Origin::none;
    }
    else if (f.existsAsFile())
    {
        out = f;
        how = Origin::file;
    }
    else if (const auto found = findByName (s, f); found != juce::File())
    {
        // Moved: the new place becomes the path (the stored copy stays, it is the same file).
        apvts.state.getOrCreateChildWithName (rackId, nullptr).setProperty (key (s), found.getFullPathName(), nullptr);
        out = found;
        how = Origin::found;
    }
    else if (const auto copy = writeStored (s); copy != juce::File())
    {
        out = copy;
        how = Origin::stored;
    }
    else
    {
        out = juce::File();
        how = Origin::missing;
    }
}

juce::File Rack::findByName (Slot s, const juce::File& missing) const
{
    const auto name = missing.getFileName();
    juce::Array<juce::File> dirs;
    auto add = [&] (const juce::File& d) {
        if (d.isDirectory() && ! dirs.contains (d))
            dirs.add (d);
    };
    // Its old folder, the folder above it (a renamed folder sits beside the old one).
    add (missing.getParentDirectory());
    add (missing.getParentDirectory().getParentDirectory());
    // The other strips' folders (this plugin's racks: every RACK property is a path).
    const auto rack = apvts.state.getChildWithName (rackId);
    for (int i = 0; i < rack.getNumProperties(); ++i)
        if (const auto p = rack.getProperty (rack.getPropertyName (i)).toString(); juce::File::isAbsolutePath (p))
            add (juce::File (p).getParentDirectory());
    for (const auto& d : readLibrary())
        if (juce::File::isAbsolutePath (d))
            add (juce::File (d));
    // Each folder and the folders in it (one level down).
    for (const auto& d : dirs)
    {
        if (const auto here = d.getChildFile (name); here.existsAsFile() && accepts (s, here))
            return here;
        for (const auto& sub : d.findChildFiles (juce::File::findDirectories, false))
            if (const auto there = sub.getChildFile (name); there.existsAsFile() && accepts (s, there))
                return there;
    }
    return {};
}

juce::File Rack::writeStored (Slot s) const
{
    const auto node = apvts.state.getChildWithName (filesId).getChildWithProperty (keyId, key (s).toString());
    if (! node.isValid())
        return {};
    const auto data = node.getProperty (dataId).toString();
    // One folder per content, so equal copies share it and different ones never clash.
    const auto dir = cacheFolder().getChildFile (juce::String::toHexString (data.hashCode64()));
    const auto out = dir.getChildFile (juce::File::createLegalFileName (node.getProperty (nameId).toString()));
    if (out.existsAsFile() && out.getSize() == node.getProperty (sizeId).toString().getLargeIntValue())
        return out;
    juce::MemoryBlock packed;
    if (! packed.fromBase64Encoding (data))
        return {};
    juce::MemoryInputStream in (packed, false);
    juce::GZIPDecompressorInputStream unzip (in);
    juce::MemoryBlock plain;
    unzip.readIntoMemoryBlock (plain);
    if (plain.isEmpty() || ! dir.createDirectory())
        return {};
    return out.replaceWithData (plain.getData(), plain.getSize()) ? out : juce::File();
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
