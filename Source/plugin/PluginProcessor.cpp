#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace mj;

MemoryJunoProcessor::MemoryJunoProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout()), presets (apvts)
{
    for (int i = 0; i < P::COUNT; ++i) rawValue[i] = apvts.getRawParameterValue (params()[(size_t) i].id);
    for (auto& c : ccMap) c = -1;
    presets.loadFactory (1);
    startTimerHz (60);
}
MemoryJunoProcessor::~MemoryJunoProcessor() { stopTimer(); }

void MemoryJunoProcessor::prepareToPlay (double sr, int)
{
    readParameters();
    engine.prepare (sr);
}

void MemoryJunoProcessor::readParameters()
{
    for (int i = 0; i < P::COUNT; ++i) engine.target[i] = raw (i);
    if (! anyHeld) return;
    for (int i = 0; i < P::COUNT; ++i)
    {
        if (! isHeld[i]) continue;
        const float r = raw (i);
        if (r != seen[i] && std::abs (r - pushed[i].load()) > 1e-4f * (params()[(size_t) i].max - params()[(size_t) i].min)) isHeld[i] = false;   // moved by hand, automation or preset
        else engine.target[i] = held[i];
        seen[i] = r;
    }
}

void MemoryJunoProcessor::processBlock (juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = audio.getNumSamples();
    keyboard.processNextMidiBuffer (midi, 0, n, true);

    int count = 0;
    for (const auto m : midi)
    {
        if (m.numBytes < 2 || m.numBytes > 3 || count >= (int) std::size (events)) continue;
        const uint8_t a = m.data[0], b = m.data[1], c = m.numBytes > 2 ? m.data[2] : (uint8_t) 0;
        if ((a & 0xF0) == 0xB0 && b != 1 && b != 11 && b != 64 && b < 120)
        {
            const int l = learning.load();
            if (l >= 0) { for (auto& x : ccMap) if (x == l) x = -1; ccMap[b] = l; learning = -1; }
            const int target = ccMap[b].load();
            if (target >= 0)
            {
                const auto* par = apvts.getParameter (params()[(size_t) target].id);
                const float v = par->convertFrom0to1 (c / 127.f);
                held[target] = v; seen[target] = raw (target); isHeld[target] = anyHeld = true;
                toPush[target] = c / 127.f; dirty[target] = true;
                continue;
            }
        }
        events[count++] = { juce::jlimit (0, juce::jmax (0, n - 1), m.samplePosition), a, b, c };
    }
    midi.clear();
    if (n == 0) return;
    if (resetPending.exchange (false)) engine.reset();
    readParameters();

    Transport t;
    if (auto* head = getPlayHead())
        if (auto pos = head->getPosition())
        {
            t.playing = pos->getIsPlaying() && pos->getPpqPosition().hasValue();
            t.bpm = pos->getBpm().orFallback (120.0);
            t.ppq = pos->getPpqPosition().orFallback (0.0);
            if (auto sig = pos->getTimeSignature()) { t.num = sig->numerator; t.den = sig->denominator; }
            t.barStart = pos->getPpqPositionOfLastBarStart().orFallback (0.0);
        }
    for (int c = 2; c < audio.getNumChannels(); ++c) audio.clear (c, 0, n);
    engine.process (audio.getWritePointer (0), audio.getWritePointer (1), n, events, count, t);
}

void MemoryJunoProcessor::timerCallback()
{
    for (int i = 0; i < P::COUNT; ++i)
        if (dirty[i].exchange (false))
        {
            auto* p = apvts.getParameter (params()[(size_t) i].id); const float v = toPush[i];
            pushed[i] = p->convertFrom0to1 (v); p->setValueNotifyingHost (v);
        }
}

void MemoryJunoProcessor::getStateInformation (juce::MemoryBlock& block)
{
    auto xml = presets.toXml();
    xml->setAttribute ("editorWidth", editorWidth.load());
    for (int c = 0; c < 128; ++c)
        if (const int p = ccMap[c]; p >= 0) { auto* e = xml->createNewChildElement ("CC"); e->setAttribute ("n", c); e->setAttribute ("id", juce::String (params()[(size_t) p].id)); }
    copyXmlToBinary (*xml, block);
}
void MemoryJunoProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! presets.fromXml (*xml)) return;
    editorWidth = xml->getIntAttribute ("editorWidth", 0);
    for (auto& c : ccMap) c = -1;
    for (auto* e : xml->getChildWithTagNameIterator ("CC"))
        if (const int n = e->getIntAttribute ("n", -1); juce::isPositiveAndBelow (n, 128)) ccMap[n] = paramIndex (e->getStringAttribute ("id").toStdString());
}

juce::AudioProcessorEditor* MemoryJunoProcessor::createEditor() { return new MemoryJunoEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MemoryJunoProcessor(); }
