#pragma once
#include "../dsp/SynthEngine.h"
#include "ParameterManager.h"
#include "PresetManager.h"
#include <juce_audio_utils/juce_audio_utils.h>

class MemoryJunoProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    MemoryJunoProcessor();
    ~MemoryJunoProcessor() override;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    void reset() override { resetPending = true; }
    bool isBusesLayoutSupported (const BusesLayout& l) const override { return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo(); }
    using juce::AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "MEMORY JUNO"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool supportsMPE() const override { return true; }
    double getTailLengthSeconds() const override { return 20.0; }
    int getNumPrograms() override { return 1; }               // presets are managed by the plug-in itself
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    float raw (int i) const { return rawValue[i]->load (std::memory_order_relaxed); }

    // MIDI learn
    void startLearn (int param) { learning = param; }
    int learningParam() const { return learning; }
    int ccFor (int param) const { for (int c = 0; c < 128; ++c) if (ccMap[c] == param) return c; return -1; }
    void clearCC (int param) { for (auto& m : ccMap) if (m == param) m = -1; if (learning == param) learning = -1; }

    juce::AudioProcessorValueTreeState apvts;
    mj::PresetManager presets;
    mj::SynthEngine engine;
    juce::MidiKeyboardState keyboard;
    std::atomic<int> editorWidth { 0 };

private:
    void timerCallback() override;
    void readParameters();

    std::atomic<float>* rawValue[mj::P::COUNT] = {};
    mj::MidiEvent events[2048];
    std::atomic<bool> resetPending { false };

    std::atomic<int> ccMap[128], learning { -1 };
    // A mapped CC acts on the audio thread at once; the host parameter follows from the message thread.
    float held[mj::P::COUNT] = {}, seen[mj::P::COUNT] = {}; bool isHeld[mj::P::COUNT] = {}; bool anyHeld = false;
    std::atomic<float> toPush[mj::P::COUNT] = {}, pushed[mj::P::COUNT] = {}; std::atomic<bool> dirty[mj::P::COUNT] = {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MemoryJunoProcessor)
};
