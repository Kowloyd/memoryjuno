// Loads the finished VST3 through a real host interface: scan, play, state, sample rates, editor.
#include <juce_audio_processors/juce_audio_processors.h>
#include <cstdio>
struct Head : juce::AudioPlayHead { double ppq = 0; juce::Optional<PositionInfo> getPosition() const override { PositionInfo p; p.setIsPlaying (true); p.setBpm (128.0); p.setPpqPosition (ppq); p.setTimeSignature (TimeSignature { 4, 4 }); p.setPpqPositionOfLastBarStart (std::floor (ppq / 4) * 4); return p; } };
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui; if (argc < 2) return 2;
    juce::VST3PluginFormat fmt; juce::OwnedArray<juce::PluginDescription> d; fmt.findAllTypesForFile (d, argv[1]);
    std::printf ("types found: %d\n", d.size()); if (d.isEmpty()) return 1;
    std::printf ("%s | %s | instrument %d\n", d[0]->name.toRawUTF8(), d[0]->category.toRawUTF8(), (int) d[0]->isInstrument);
    juce::String err; auto p = fmt.createInstanceFromDescription (*d[0], 48000, 256, err); if (! p) { std::printf ("%s\n", err.toRawUTF8()); return 1; }
    Head head; p->setPlayHead (&head); int bad = 0;
    for (double sr : { 44100., 48000., 88200., 96000., 192000. }) for (int blk : { 32, 256, 2048 })
    {
        p->releaseResources(); p->setRateAndBufferSizeDetails (sr, blk); p->prepareToPlay (sr, blk); float pk = 0; bool fin = true; head.ppq = 0; int done = 0;
        while (done < sr) { juce::AudioBuffer<float> b (juce::jmax (2, p->getTotalNumOutputChannels()), blk); b.clear(); juce::MidiBuffer m; if (done == 0) for (int n : { 48, 55, 64 }) m.addEvent (juce::MidiMessage::noteOn (1, n, .8f), 0); p->processBlock (b, m); done += blk; head.ppq += blk / sr * 128 / 60; pk = juce::jmax (pk, b.getMagnitude (0, blk)); for (int i = 0; i < blk; ++i) fin &= std::isfinite (b.getSample (0, i)); }
        bad += ! fin || pk < .01f || pk > 1; std::printf ("%6.0f Hz / %4d  peak %.3f\n", sr, blk, pk);
    }
    auto run = [&] { juce::AudioBuffer<float> b (2, 2048); juce::MidiBuffer m; p->processBlock (b, m); };   // a VST3 host delivers parameter changes with the audio
    auto* par = p->getParameters()[0]; par->setValue (.33f); run(); juce::MemoryBlock st; p->getStateInformation (st); par->setValue (.9f); run(); p->setStateInformation (st.getData(), (int) st.getSize()); run();
    std::printf ("parameters %d, state %d bytes, restored %.3f\n", p->getParameters().size(), (int) st.getSize(), par->getValue()); bad += std::abs (par->getValue() - .33f) > .01f;
    if (std::unique_ptr<juce::AudioProcessorEditor> ed { p->createEditorIfNeeded() }) std::printf ("editor %d x %d\n", ed->getWidth(), ed->getHeight()); else ++bad;
    std::printf (bad ? "FAILED\n" : "host check ok\n"); return bad;
}
