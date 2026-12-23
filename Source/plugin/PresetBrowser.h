#pragma once
#include "Widgets.h"

namespace ui
{
class PresetBrowser : public juce::Component
{
public:
    std::function<void()> onClose;
    explicit PresetBrowser (MemoryJunoProcessor& p) : proc (p), cats (*this, true), items (*this, false)
    {
        for (auto* b : { &save, &saveAs, &rename, &remove, &import, &exportB, &close }) addAndMakeVisible (b);
        search.setTextToShowWhenEmpty ("Search", col::dim); nameBox.setTextToShowWhenEmpty ("Preset name", col::dim);
        for (auto* e : { &search, &nameBox }) { e->setFont (font (14)); e->setIndents (8, 6); addAndMakeVisible (e); }
        for (int i = 0; i < mj::kNumCategories; ++i) category.addItem (mj::kCategories[i], i + 1);
        addAndMakeVisible (category); addAndMakeVisible (catList); addAndMakeVisible (list);
        catList.setModel (&cats); list.setModel (&items); catList.setRowHeight (24); list.setRowHeight (24);
        search.onTextChange = [this] { filter(); };
        close.onClick = [this] { onClose(); };
        save.onClick = [this] { report (proc.presets.save(), "Saved"); };
        saveAs.onClick = [this] { report (proc.presets.saveAs (nameBox.getText(), category.getText(), false), "Saved"); };
        rename.onClick = [this] { report (proc.presets.rename (proc.presets.currentIndex(), nameBox.getText(), category.getText()), "Renamed"); };
        remove.onClick = [this]
        {
            if (! armed && proc.presets.currentIsUser()) { armed = true; remove.setButtonText ("Click again"); say ("Delete \"" + proc.presets.name() + "\"?"); return; }
            report (proc.presets.remove (proc.presets.currentIndex()), "Moved to trash");
        };
        exportB.onClick = [this]
        {
            chooser = std::make_unique<juce::FileChooser> ("Export preset", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (juce::File::createLegalFileName (proc.presets.name()) + ".mjpreset"), "*.mjpreset");
            chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                                  [safe = self()] (const juce::FileChooser& c) { if (safe && c.getResult() != juce::File()) safe->say (safe->proc.presets.exportTo (c.getResult().withFileExtension ("mjpreset")) ? "Exported" : "Could not write the file"); });
        };
        import.onClick = [this]
        {
            chooser = std::make_unique<juce::FileChooser> ("Import preset", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.mjpreset");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [safe = self()] (const juce::FileChooser& c) { if (safe && c.getResult() != juce::File()) safe->report (safe->proc.presets.importFrom (c.getResult()), "Imported"); });
        };
    }
    void open() { proc.presets.rescan(); say ({}); sync(); filter(); catList.selectRow (catRow, true, true); setVisible (true); toFront (true); }
    void sync() { nameBox.setText (proc.presets.name(), false); category.setText (proc.presets.category(), juce::dontSendNotification); disarm(); }
    void paint (juce::Graphics& g) override
    {
        g.fillAll (col::back); auto r = getLocalBounds().toFloat().reduced (.5f); g.setColour (col::panel); g.fillRoundedRectangle (r, 6);
        g.setColour (col::accent); g.setFont (font (11.5f, true)); g.drawText ("PRESETS", 14, 12, 100, 14, juce::Justification::centredLeft);
        g.setColour (col::dim); g.setFont (font (12)); g.drawFittedText (message, getWidth() - 254, 312, 240, 40, juce::Justification::topLeft, 2);
        g.drawFittedText ("Import adds a file to your presets.\nExport writes the current sound.", getWidth() - 254, getHeight() - 92, 240, 34, juce::Justification::bottomLeft, 2);
    }
    void resized() override
    {
        search.setBounds (220, 8, getWidth() - 220 - 270, 28); close.setBounds (getWidth() - 94, 8, 80, 28);
        catList.setBounds (14, 44, 196, getHeight() - 58); list.setBounds (220, 44, getWidth() - 220 - 270, getHeight() - 58);
        const int x = getWidth() - 254; nameBox.setBounds (x, 56, 240, 30); category.setBounds (x, 94, 240, 28);
        saveAs.setBounds (x, 132, 240, 32); save.setBounds (x, 170, 240, 32); rename.setBounds (x, 208, 240, 32); remove.setBounds (x, 246, 240, 32);
        import.setBounds (x, getHeight() - 46, 116, 32); exportB.setBounds (x + 124, getHeight() - 46, 116, 32);
    }
private:
    juce::Component::SafePointer<PresetBrowser> self() { return juce::Component::SafePointer<PresetBrowser> (this); }   // MSVC rejects `this` in a nested init-capture
    struct Model : juce::ListBoxModel
    {
        Model (PresetBrowser& b, bool c) : owner (b), isCat (c) {}
        int getNumRows() override { return isCat ? mj::kNumCategories + 2 : (int) owner.shown.size(); }
        void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool) override
        {
            if (isCat)
            {
                if (row == owner.catRow) { g.setColour (col::accent.withAlpha (.22f)); g.fillRoundedRectangle (1, 1, (float) w - 2, (float) h - 2, 3); }
                g.setColour (row == owner.catRow ? col::text : col::dim); g.setFont (font (13)); g.drawText (row == 0 ? "All" : row == 1 ? "User" : mj::kCategories[row - 2], 10, 0, w - 12, h, juce::Justification::centredLeft); return;
            }
            if (! juce::isPositiveAndBelow (row, (int) owner.shown.size())) return;
            const auto& e = owner.proc.presets.list()[(size_t) owner.shown[(size_t) row]]; const bool cur = e.name == owner.proc.presets.name();
            if (cur) { g.setColour (col::accent.withAlpha (.22f)); g.fillRoundedRectangle (1, 1, (float) w - 2, (float) h - 2, 3); }
            g.setColour (col::text); g.setFont (font (13)); g.drawText (e.name, 10, 0, w / 2, h, juce::Justification::centredLeft);
            g.setColour (col::dim); g.setFont (font (12)); g.drawText (e.category + (e.factory < 0 ? "  (user)" : ""), w / 2, 0, w / 2 - 12, h, juce::Justification::centredRight);
        }
        void listBoxItemClicked (int row, const juce::MouseEvent&) override
        {
            if (isCat) { owner.catRow = row; owner.catList.repaint(); owner.filter(); return; }
            if (juce::isPositiveAndBelow (row, (int) owner.shown.size())) { owner.proc.presets.load (owner.shown[(size_t) row]); owner.sync(); owner.say ({}); owner.list.repaint(); }
        }
        void listBoxItemDoubleClicked (int, const juce::MouseEvent&) override { if (! isCat) owner.onClose(); }
        PresetBrowser& owner; bool isCat;
    };
    void filter()
    {
        shown.clear(); const auto q = search.getText().trim(); const auto& l = proc.presets.list();
        for (int i = 0; i < (int) l.size(); ++i)
        {
            const auto& e = l[(size_t) i];
            if (catRow == 1 && e.factory >= 0) continue;
            if (catRow > 1 && e.category != mj::kCategories[catRow - 2]) continue;
            if (q.isNotEmpty() && ! (e.name + " " + e.category).containsIgnoreCase (q)) continue;
            shown.push_back (i);
        }
        list.updateContent(); list.repaint();
    }
    void disarm() { armed = false; remove.setButtonText ("Delete"); }
    void say (const juce::String& s) { message = s; repaint(); }
    void report (const juce::String& error, const juce::String& ok) { say (error.isEmpty() ? ok : error); sync(); filter(); }

    MemoryJunoProcessor& proc; Model cats, items; std::vector<int> shown; int catRow = 0; bool armed = false; juce::String message;
    juce::TextEditor search, nameBox; juce::ComboBox category; juce::ListBox catList, list;
    juce::TextButton save { "Save" }, saveAs { "Save As" }, rename { "Rename" }, remove { "Delete" }, import { "Import" }, exportB { "Export" }, close { "Close" };
    std::unique_ptr<juce::FileChooser> chooser;
};
}
