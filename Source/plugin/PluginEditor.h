#pragma once
#include "PresetBrowser.h"
#include "SequencerGrid.h"

class MemoryJunoEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    static constexpr int kW = 1180, kH = 764;
    explicit MemoryJunoEditor (MemoryJunoProcessor&);
    ~MemoryJunoEditor() override;
    void paint (juce::Graphics& g) override { g.fillAll (ui::col::back); }
    void resized() override;
    void showTab (int);
    void openBrowser() { browser.open(); }
private:
    struct Header : juce::Component { MemoryJunoEditor& e; explicit Header (MemoryJunoEditor& x) : e (x) {} void paint (juce::Graphics&) override; };
    void timerCallback() override;
    ui::Panel& panel (juce::Component& parent, const juce::String& title, juce::Rectangle<int>, juce::Colour = ui::col::accent);
    void buildMain(); void buildTabs();

    MemoryJunoProcessor& proc; ui::PetrolLook look; juce::Component content; Header header { *this };
    juce::OwnedArray<ui::Panel> panels; juce::OwnedArray<ui::EnvView> envs; juce::OwnedArray<ui::GlideView> glides;
    juce::OwnedArray<juce::Component> pages; juce::OwnedArray<juce::TextButton> tabs;
    juce::TextButton prev { "<" }, next { ">" }, name, saveB { "Save" };
    std::unique_ptr<ui::Control> volume, mode; ui::SequencerGrid grid; ui::PresetBrowser browser; juce::MidiKeyboardComponent keys;
    juce::TooltipWindow tips { this, 700 };
    float meter = 0; int voices = -1, frame = 0;
};
