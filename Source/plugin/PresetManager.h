// Factory + user presets. A preset, an exported file and the host project state share one XML format.
#pragma once
#include "../FactoryPresets.h"
#include <juce_audio_processors/juce_audio_processors.h>

namespace mj
{
class PresetManager
{
public:
    struct Entry { juce::String name, category; int factory = -1; juce::File file; };

    explicit PresetManager (juce::AudioProcessorValueTreeState& s) : apvts (s)
    {
        for (int i = 0; i < P::COUNT; ++i) { par[i] = apvts.getParameter (params()[(size_t) i].id); snapshot[(size_t) i] = params()[(size_t) i].def; }
        rescan();
    }
    static juce::File folder()
    {
        auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
       #if JUCE_MAC
        base = base.getChildFile ("Application Support");
       #endif
        return base.getChildFile ("MEMORY JUNO").getChildFile ("Presets");
    }
    void rescan()
    {
        entries.clear();
        for (int i = 0; i < kNumFactory; ++i) entries.push_back ({ kFactory[i].name, kFactory[i].category, i, {} });
        auto files = folder().findChildFiles (juce::File::findFiles, false, "*.mjpreset"); files.sort();
        for (auto& f : files)
            if (auto x = juce::parseXML (f); x != nullptr && x->hasTagName (tag))
                entries.push_back ({ x->getStringAttribute ("name", f.getFileNameWithoutExtension()), x->getStringAttribute ("category", "Sound Design"), -1, f });
    }
    const std::vector<Entry>& list() const { return entries; }
    juce::String name() const { const juce::ScopedLock l (lock); return current; }
    juce::String category() const { const juce::ScopedLock l (lock); return currentCategory; }
    int currentIndex() const { const auto n = name(); for (size_t i = 0; i < entries.size(); ++i) if (entries[i].name == n) return (int) i; return -1; }
    bool currentIsUser() const { const int i = currentIndex(); return i >= 0 && entries[(size_t) i].factory < 0; }
    bool modified() const { for (int i = 0; i < P::COUNT; ++i) if (i != P::seq (P::qReset) && std::abs (par[i]->getValue() - par[i]->convertTo0to1 (snapshot[(size_t) i])) > 1e-4f) return true; return false; }

    void loadFactory (int i) { float v[P::COUNT]; applyFactory (kFactory[i], v); apply (v); setCurrent (kFactory[i].name, kFactory[i].category); }
    void load (int i)
    {
        if (! juce::isPositiveAndBelow (i, (int) entries.size())) return;
        const auto e = entries[(size_t) i];
        if (e.factory >= 0) loadFactory (e.factory); else loadFile (e.file);
    }
    void step (int d) { const int n = (int) entries.size(); load ((juce::jmax (0, currentIndex()) + d + n) % n); }

    // An empty return value means success, otherwise it is the message to show.
    juce::String saveAs (const juce::String& wanted, const juce::String& cat, bool overwrite)
    {
        const auto n = wanted.trim(); if (n.isEmpty()) return "Type a name first";
        for (auto& e : entries) if (e.factory >= 0 && e.name.equalsIgnoreCase (n)) return "Factory name: choose another";
        const auto f = fileFor (n); if (f.existsAsFile() && ! overwrite) return "Name already exists";
        const auto oldN = name(), oldC = category(); setCurrent (n, cat);
        if (! folder().createDirectory() || ! toXml()->writeTo (f)) { setCurrent (oldN, oldC); return "Could not write the file"; }
        takeSnapshot(); rescan(); return {};
    }
    juce::String save() { return currentIsUser() ? saveAs (name(), category(), true) : juce::String ("Factory preset: use Save As"); }
    juce::String rename (int i, const juce::String& wanted, const juce::String& cat)
    {
        const auto n = wanted.trim();
        if (! isUser (i)) return "Only user presets can be renamed";
        if (n.isEmpty()) return "Type a name first";
        const auto e = entries[(size_t) i]; const auto f = fileFor (n);
        for (auto& o : entries) if (o.factory >= 0 && o.name.equalsIgnoreCase (n)) return "Factory name: choose another";
        if (f != e.file && f.existsAsFile()) return "Name already exists";
        auto x = juce::parseXML (e.file); if (x == nullptr) return "Could not read the file";
        x->setAttribute ("name", n); x->setAttribute ("category", cat);
        if (! x->writeTo (f)) return "Could not write the file";
        if (f != e.file) e.file.deleteFile();
        if (name() == e.name) setCurrent (n, cat);
        rescan(); return {};
    }
    juce::String remove (int i) { if (! isUser (i)) return "Only user presets can be deleted"; if (! entries[(size_t) i].file.moveToTrash()) entries[(size_t) i].file.deleteFile(); rescan(); return {}; }
    bool isUser (int i) const { return juce::isPositiveAndBelow (i, (int) entries.size()) && entries[(size_t) i].factory < 0; }
    bool exportTo (const juce::File& f) const { return toXml()->writeTo (f); }
    juce::String importFrom (const juce::File& f) { if (! loadFile (f)) return "Not a MEMORY JUNO preset"; return saveAs (name(), category(), false); }

    std::unique_ptr<juce::XmlElement> toXml() const
    {
        auto x = std::make_unique<juce::XmlElement> (tag);
        x->setAttribute ("version", 1); x->setAttribute ("name", name()); x->setAttribute ("category", category());
        for (int i = 0; i < P::COUNT; ++i)
        {
            auto* e = x->createNewChildElement ("P");
            e->setAttribute ("id", juce::String (params()[(size_t) i].id)); e->setAttribute ("v", (double) par[i]->convertFrom0to1 (par[i]->getValue()));
        }
        return x;
    }
    bool fromXml (const juce::XmlElement& x)
    {
        if (! x.hasTagName (tag)) return false;
        float v[P::COUNT]; for (int i = 0; i < P::COUNT; ++i) v[i] = params()[(size_t) i].def;      // older files: new parameters get defaults
        for (auto* e : x.getChildWithTagNameIterator ("P"))
            if (const int i = paramIndex (e->getStringAttribute ("id").toStdString()); i >= 0)
            {
                const auto& d = params()[(size_t) i]; const double r = e->getDoubleAttribute ("v", d.def);
                v[i] = std::isfinite (r) ? d.clamp ((float) r) : d.def;
            }
        apply (v); setCurrent (x.getStringAttribute ("name", "Untitled"), x.getStringAttribute ("category", "Sound Design")); return true;
    }
private:
    static constexpr const char* tag = "MEMORYJUNO";
    bool loadFile (const juce::File& f) { auto x = juce::parseXML (f); return x != nullptr && fromXml (*x); }
    static juce::File fileFor (const juce::String& n) { return folder().getChildFile (juce::File::createLegalFileName (n) + ".mjpreset"); }
    void setCurrent (const juce::String& n, const juce::String& c) { const juce::ScopedLock l (lock); current = n; currentCategory = c; }
    void takeSnapshot() { for (int i = 0; i < P::COUNT; ++i) snapshot[(size_t) i] = par[i]->convertFrom0to1 (par[i]->getValue()); }
    void apply (const float* v) { for (int i = 0; i < P::COUNT; ++i) { const float n = par[i]->convertTo0to1 (v[i]); if (n != par[i]->getValue()) par[i]->setValueNotifyingHost (n); } takeSnapshot(); }

    juce::AudioProcessorValueTreeState& apvts; juce::RangedAudioParameter* par[P::COUNT] = {};
    std::vector<Entry> entries; std::array<float, (size_t) P::COUNT> snapshot {};
    juce::CriticalSection lock; juce::String current, currentCategory;     // never touched by the audio thread
};
}
