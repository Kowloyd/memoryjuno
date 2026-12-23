// Checks around the DSP: state, presets, MIDI learn. With a folder argument it also saves pictures of the interface.
#include "../Source/plugin/PluginEditor.h"
#include <cstdio>
static int bad = 0; static void check (bool ok, const char* s) { std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", s); bad += ! ok; }
static juce::AudioProcessor* make() { return createPluginFilter(); }
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui; using namespace mj;
    std::unique_ptr<MemoryJunoProcessor> a (dynamic_cast<MemoryJunoProcessor*> (make())), b (dynamic_cast<MemoryJunoProcessor*> (make()));
    juce::Random rnd (5);
    for (auto* p : a->getParameters()) p->setValueNotifyingHost (rnd.nextFloat());
    juce::MemoryBlock m; a->getStateInformation (m); b->setStateInformation (m.getData(), (int) m.getSize());
    double e = 0; for (int i = 0; i < P::COUNT; ++i) e = juce::jmax (e, (double) std::abs (a->raw (i) - b->raw (i)) / (params()[(size_t) i].max - params()[(size_t) i].min));
    check (e < 1e-6, "all parameters survive a project save / load"); std::printf ("      largest error %.2g of %d parameters\n", e, P::COUNT);
    b->setStateInformation ("garbage", 7); check (std::abs (a->raw (5) - b->raw (5)) < 1e-6, "damaged state is ignored");
    int wrong = 0; for (int f = 0; f < kNumFactory; ++f) { float v[P::COUNT]; applyFactory (kFactory[f], v); a->presets.loadFactory (f); for (int i = 0; i < P::COUNT; ++i) wrong += std::abs (a->raw (i) - v[i]) > 1e-3f * (params()[(size_t) i].max - params()[(size_t) i].min); wrong += a->presets.modified(); }
    check (wrong == 0, "factory presets load exactly");
    const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("mjtest"); dir.createDirectory();
    a->presets.loadFactory (10); auto* cut = a->apvts.getParameter ("flt_cutoff"); cut->setValueNotifyingHost (.77f); check (a->presets.modified(), "editing marks the preset as changed");
    const auto cat = juce::String ("Pads"); auto r = a->presets.saveAs ("MJ Check A", cat, true); check (r.isEmpty() && ! a->presets.modified(), "Save As");
    check (a->presets.saveAs ("MJ Check A", cat, false).isNotEmpty() && a->presets.saveAs ("Init", cat, false).isNotEmpty(), "no silent overwrite, factory names protected");
    a->presets.loadFactory (0); int at = -1; for (int i = 0; i < (int) a->presets.list().size(); ++i) if (a->presets.list()[(size_t) i].name == "MJ Check A") at = i;
    a->presets.load (at); check (std::abs (cut->getValue() - .77f) < 1e-3f, "user preset loads back");
    check (a->presets.rename (at, "MJ Check B", "Bass").isEmpty() && a->presets.name() == "MJ Check B", "Rename");
    const auto f = dir.getChildFile ("x.mjpreset"); a->presets.exportTo (f); a->presets.remove (a->presets.currentIndex()); check (a->presets.currentIndex() < 0, "Delete");
    check (a->presets.importFrom (f).isEmpty() && a->presets.name() == "MJ Check B", "Export and import"); a->presets.remove (a->presets.currentIndex());
    // MIDI learn
    a->presets.loadFactory (0); a->prepareToPlay (48000, 256); const int c = paramIndex ("flt_cutoff"); a->startLearn (c); juce::AudioBuffer<float> buf (2, 256);
    auto cc = [&] (int v) { juce::MidiBuffer mb; mb.addEvent (juce::MidiMessage::controllerEvent (1, 20, v), 0); a->processBlock (buf, mb); };
    cc (64); check (a->ccFor (c) == 20, "MIDI Learn maps the CC"); cc (127); check (std::abs (a->engine.target[c] - 20000) < 1, "CC acts in the same audio block");
    juce::MessageManager::getInstance()->runDispatchLoopUntil (200); check (std::abs (a->raw (c) - 20000) < 1, "host parameter follows"); 
    cut->setValueNotifyingHost (.3f); juce::MidiBuffer none; a->processBlock (buf, none); check (std::abs (a->engine.target[c] - a->raw (c)) < 1, "moving the knob takes control back");
    if (argc > 1)
    {
        const juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argv[1])); out.createDirectory();
        for (int i = 0; i < kNumFactory; ++i) if (juce::String (kFactory[i].name) == "Three Way Drift") a->presets.loadFactory (i);
        juce::MidiBuffer on; for (int n : { 48, 55, 60 }) on.addEvent (juce::MidiMessage::noteOn (1, n, .8f), 0); for (int i = 0; i < 140; ++i) { a->processBlock (buf, on); on.clear(); }
        std::unique_ptr<juce::AudioProcessorEditor> ed (a->createEditor()); auto* mj = dynamic_cast<MemoryJunoEditor*> (ed.get()); ed->setSize (MemoryJunoEditor::kW, MemoryJunoEditor::kH);
        auto shot = [&] (const juce::String& n) { juce::MessageManager::getInstance()->runDispatchLoopUntil (400); auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.5f); juce::FileOutputStream o (out.getChildFile (n + ".png")); o.setPosition (0); o.truncate(); juce::PNGImageFormat().writeImageToStream (img, o); };
        for (int t = 0; t < 8; ++t) { mj->showTab (t); if (t == 6) for (int i = 0; i < kNumFactory; ++i) if (juce::String (kFactory[i].name) == "Acid Petrol") a->presets.loadFactory (i); shot ("tab" + juce::String (t)); }
        mj->openBrowser(); shot ("browser");
    }
    std::printf (bad ? "%d FAILED\n" : "plug-in check ok\n", bad); return bad;
}
