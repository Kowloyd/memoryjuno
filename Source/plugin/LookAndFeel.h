#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace ui
{
namespace col
{
    const juce::Colour back { 0xff06151a }, panel { 0xff0b2127 }, raised { 0xff12313a }, line { 0xff1b434d },
                       text { 0xffd8e7e8 }, dim { 0xff86a5aa }, accent { 0xff35b5b0 }, amber { 0xffe5aa5a };
}
inline juce::Font font (float h, bool bold = false) { return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain)); }

class PetrolLook : public juce::LookAndFeel_V4
{
public:
    PetrolLook()
    {
        using namespace juce;
        setColour (ComboBox::backgroundColourId, col::raised); setColour (ComboBox::textColourId, col::text); setColour (ComboBox::outlineColourId, col::line); setColour (ComboBox::arrowColourId, col::dim);
        setColour (PopupMenu::backgroundColourId, col::panel); setColour (PopupMenu::textColourId, col::text); setColour (PopupMenu::highlightedBackgroundColourId, col::accent.withAlpha (.25f)); setColour (PopupMenu::highlightedTextColourId, col::text); setColour (PopupMenu::headerTextColourId, col::accent);
        setColour (Label::textColourId, col::text); setColour (Slider::rotarySliderFillColourId, col::accent);
        setColour (TextEditor::backgroundColourId, col::raised); setColour (TextEditor::textColourId, col::text); setColour (TextEditor::outlineColourId, col::line); setColour (TextEditor::focusedOutlineColourId, col::accent); setColour (TextEditor::highlightColourId, col::accent.withAlpha (.4f)); setColour (CaretComponent::caretColourId, col::accent);
        setColour (ListBox::backgroundColourId, col::back); setColour (ListBox::textColourId, col::text); setColour (ScrollBar::thumbColourId, col::line);
        setColour (TextButton::buttonColourId, col::raised); setColour (TextButton::buttonOnColourId, col::accent); setColour (TextButton::textColourOffId, col::text); setColour (TextButton::textColourOnId, col::back);
        setColour (TooltipWindow::backgroundColourId, col::raised); setColour (TooltipWindow::textColourId, col::text); setColour (TooltipWindow::outlineColourId, col::line);
    }
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s) override
    {
        const auto b = juce::Rectangle<int> (x, y, w, h).toFloat(); const float d = juce::jmin (b.getWidth(), b.getHeight()) - 4, r = d / 2; const auto c = b.getCentre();
        const float lw = juce::jmax (2.2f, d * .065f), ang = a0 + pos * (a1 - a0), alpha = s.isEnabled() ? 1.f : .3f;
        const auto fill = s.findColour (juce::Slider::rotarySliderFillColourId).withMultipliedAlpha (alpha);
        juce::Path track, arc;
        track.addCentredArc (c.x, c.y, r - lw / 2, r - lw / 2, 0, a0, a1, true); g.setColour (col::line.withMultipliedAlpha (alpha)); g.strokePath (track, { lw, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
        const auto& range = s.getNormalisableRange(); const bool bi = range.start < 0 && range.end > 0;
        const float z = bi ? a0 + (float) s.valueToProportionOfLength (0) * (a1 - a0) : a0;
        if (std::abs (ang - z) > .01f) { arc.addCentredArc (c.x, c.y, r - lw / 2, r - lw / 2, 0, juce::jmin (z, ang), juce::jmax (z, ang), true); g.setColour (fill); g.strokePath (arc, { lw, juce::PathStrokeType::curved, juce::PathStrokeType::rounded }); }
        const float k = r - lw * 2.1f; g.setColour (col::raised.brighter (s.isMouseOverOrDragging() ? .12f : 0.f).withMultipliedAlpha (alpha)); g.fillEllipse (c.x - k, c.y - k, 2 * k, 2 * k);
        g.setColour (col::text.withMultipliedAlpha (alpha)); g.drawLine ({ c.getPointOnCircumference (k * .35f, ang), c.getPointOnCircumference (k * .88f, ang) }, juce::jmax (1.8f, lw * .7f));
    }
    void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle, juce::Slider& s) override
    {
        const float cx = (float) x + (float) w / 2, alpha = s.isEnabled() ? 1.f : .3f, bot = (float) (y + h);
        g.setColour (col::line.withMultipliedAlpha (alpha)); g.fillRoundedRectangle (cx - 2, (float) y, 4, (float) h, 2);
        g.setColour (s.findColour (juce::Slider::rotarySliderFillColourId).withMultipliedAlpha (alpha)); g.fillRoundedRectangle (cx - 2, pos, 4, juce::jmax (0.f, bot - pos), 2);
        g.setColour (col::text.withMultipliedAlpha (alpha)); g.fillRoundedRectangle (cx - 10, pos - 3.5f, 20, 7, 2.5f);
    }
    int getSliderThumbRadius (juce::Slider&) override { return 5; }
    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& b) override
    {
        const auto r = juce::Rectangle<int> (w, h).toFloat().reduced (.5f); const float a = b.isEnabled() ? 1.f : .35f;
        g.setColour (col::raised.withMultipliedAlpha (a)); g.fillRoundedRectangle (r, 4); g.setColour ((b.isMouseOver (true) ? col::accent.withAlpha (.6f) : col::line).withMultipliedAlpha (a)); g.drawRoundedRectangle (r, 4, 1);
        juce::Path p; const float cx = (float) w - 9, cy = (float) h / 2; p.startNewSubPath (cx - 3, cy - 1.5f); p.lineTo (cx, cy + 1.5f); p.lineTo (cx + 3, cy - 1.5f); g.setColour (col::dim.withMultipliedAlpha (a)); g.strokePath (p, juce::PathStrokeType (1.3f));
    }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return font (12); }
    juce::Font getPopupMenuFont() override { return font (14); }
    void positionComboBoxText (juce::ComboBox& b, juce::Label& l) override { l.setBounds (4, 0, b.getWidth() - 16, b.getHeight()); l.setFont (font (12)); l.setMinimumHorizontalScale (.75f); l.setBorderSize ({ 0, 2, 0, 0 }); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return font (12); }
    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
    {
        const auto r = b.getLocalBounds().toFloat().reduced (.5f); const bool on = b.getToggleState();
        g.setColour (on ? b.findColour (juce::TextButton::buttonOnColourId) : col::raised.brighter (down ? .2f : over ? .1f : 0.f)); g.fillRoundedRectangle (r, 4);
        if (! on) { g.setColour (col::line); g.drawRoundedRectangle (r, 4, 1); }
    }
    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool) override
    {
        const bool on = b.getToggleState(); const float a = b.isEnabled() ? 1.f : .35f; const float w = 26, h = 14, x = ((float) b.getWidth() - w) / 2, y = ((float) b.getHeight() - h) / 2;
        const auto c = b.findColour (juce::Slider::rotarySliderFillColourId);
        g.setColour ((on ? c : col::raised.brighter (over ? .1f : 0.f)).withMultipliedAlpha (a)); g.fillRoundedRectangle (x, y, w, h, h / 2);
        if (! on) { g.setColour (col::line.withMultipliedAlpha (a)); g.drawRoundedRectangle (x + .5f, y + .5f, w - 1, h - 1, h / 2, 1); }
        g.setColour ((on ? col::back : col::dim).withMultipliedAlpha (a)); g.fillEllipse (on ? x + w - h + 2 : x + 2, y + 2, h - 4, h - 4);
    }
};
}
