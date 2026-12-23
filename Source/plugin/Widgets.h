// Small reusable parts: a labelled parameter control, a titled panel and the curve displays.
#pragma once
#include "LookAndFeel.h"
#include "PluginProcessor.h"

namespace ui
{
enum class Style { Knob, Fader, Combo, Toggle, Segments, Momentary };

class Segments : public juce::Component
{
public:
    explicit Segments (juce::RangedAudioParameter& p) : names (p.getAllValueStrings()), att (p, [this] (float v) { index = (int) std::lround (v); repaint(); }) { att.sendInitialUpdate(); }
    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (.5f); const float w = r.getWidth() / (float) names.size();
        g.setColour (col::raised); g.fillRoundedRectangle (r, 4);
        g.setColour (col::accent); g.fillRoundedRectangle (r.getX() + w * (float) index, r.getY(), w, r.getHeight(), 4);
        g.setColour (col::line); g.drawRoundedRectangle (r, 4, 1); g.setFont (font (12));
        for (int i = 0; i < names.size(); ++i) { g.setColour (i == index ? col::back : col::dim); g.drawText (names[i], juce::Rectangle<float> (r.getX() + w * (float) i, r.getY(), w, r.getHeight()), juce::Justification::centred); }
    }
    void mouseDown (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) att.setValueAsCompleteGesture ((float) juce::jlimit (0, names.size() - 1, e.x * names.size() / juce::jmax (1, getWidth()))); }
private:
    juce::StringArray names; int index = 0; juce::ParameterAttachment att;
};

class Control : public juce::Component
{
public:
    std::function<bool()> enabledWhen;
    const int param;

    Control (MemoryJunoProcessor& p, const char* id, Style s, juce::Colour c = col::accent) : param (mj::paramIndex (id)), proc (p), style (s)
    {
        jassert (param >= 0);
        const auto& d = def(); auto& par = *p.apvts.getParameter (id);
        caption = d.label;
        if (s == Style::Knob || s == Style::Fader)
        {
            auto w = std::make_unique<Slide>(); slider = w.get();
            slider->setSliderStyle (s == Style::Fader ? juce::Slider::LinearVertical : juce::Slider::RotaryHorizontalVerticalDrag);
            slider->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0); slider->setColour (juce::Slider::rotarySliderFillColourId, c);
            slider->setMouseDragSensitivity (180); w->menu = [this] { showMenu(); }; w->hover = [this] { repaint(); };
            sAtt = std::make_unique<juce::SliderParameterAttachment> (par, *slider); slider->setDoubleClickReturnValue (true, d.def);
            widget = std::move (w);
        }
        else if (s == Style::Combo)
        {
            auto w = std::make_unique<juce::ComboBox>(); w->addItemList (par.getAllValueStrings(), 1);
            cAtt = std::make_unique<juce::ComboBoxParameterAttachment> (par, *w); widget = std::move (w);
        }
        else if (s == Style::Toggle)
        {
            auto w = std::make_unique<juce::ToggleButton>(); w->setColour (juce::Slider::rotarySliderFillColourId, c);
            bAtt = std::make_unique<juce::ButtonParameterAttachment> (par, *w); widget = std::move (w);
        }
        else if (s == Style::Segments) widget = std::make_unique<Segments> (par);
        else
        {
            auto w = std::make_unique<juce::TextButton> (juce::String (d.label)); auto* b = w.get(); caption = {};
            w->onStateChange = [b, &par, last = false] () mutable { if (b->isDown() != last) { last = b->isDown(); par.setValueNotifyingHost (last ? 1.f : 0.f); } };
            widget = std::move (w);
        }
        widget->setTitle (d.name);
        addAndMakeVisible (*widget);
    }
    void setCaption (const juce::String& s) { caption = s; resized(); repaint(); }
    void refresh()
    {
        const bool on = enabledWhen == nullptr || enabledWhen(); if (widget->isEnabled() != on) { widget->setEnabled (on); repaint(); }
        const bool l = proc.learningParam() == param; if (l != learning) { learning = l; repaint(); }
    }
    void resized() override
    {
        auto r = getLocalBounds();
        if (caption.isNotEmpty() && (style == Style::Knob || style == Style::Fader)) r.removeFromBottom (13);
        else if (caption.isNotEmpty()) { r.removeFromTop (13); r = r.withSizeKeepingCentre (r.getWidth(), juce::jmin (22, r.getHeight())).withY (13); }
        widget->setBounds (r);
    }
    void paint (juce::Graphics& g) override
    {
        if (caption.isEmpty()) return;
        const bool slide = slider != nullptr, show = slide && slider->isMouseOverOrDragging() && slider->isEnabled();
        const auto r = slide ? getLocalBounds().removeFromBottom (13) : getLocalBounds().removeFromTop (13);
        g.setColour (learning ? col::amber : show ? col::text : col::dim.withMultipliedAlpha (widget->isEnabled() ? 1.f : .4f)); g.setFont (font (10.5f));
        g.drawFittedText (learning ? "MOVE A CC" : show ? mj::formatValue (def(), (float) slider->getValue()) : caption, r, juce::Justification::centred, 1, .7f);
    }
private:
    struct Slide : juce::Slider
    {
        std::function<void()> menu, hover;
        void mouseDown (const juce::MouseEvent& e) override { if (e.mods.isPopupMenu()) menu(); else juce::Slider::mouseDown (e); }
        void mouseDrag (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) juce::Slider::mouseDrag (e); }
        void mouseUp (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) juce::Slider::mouseUp (e); hover(); }
        void mouseEnter (const juce::MouseEvent& e) override { juce::Slider::mouseEnter (e); hover(); repaint(); }
        void mouseExit (const juce::MouseEvent& e) override { juce::Slider::mouseExit (e); hover(); repaint(); }
        void valueChanged() override { hover(); }
    };
    const mj::ParamDef& def() const { return mj::params()[(size_t) param]; }
    void showMenu()
    {
        juce::PopupMenu m; const int cc = proc.ccFor (param);
        m.addSectionHeader (juce::String (def().name) + (cc >= 0 ? "  (CC " + juce::String (cc) + ")" : juce::String()));
        m.addItem (1, "MIDI Learn"); m.addItem (2, "Remove MIDI CC", cc >= 0 || proc.learningParam() == param); m.addItem (3, "Reset to default");
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe = juce::Component::SafePointer<Control> (this)] (int r)
        {
            if (safe == nullptr) return;
            if (r == 1) safe->proc.startLearn (safe->param);
            if (r == 2) safe->proc.clearCC (safe->param);
            if (r == 3) safe->slider->setValue (safe->def().def, juce::sendNotificationSync);
        });
    }
    MemoryJunoProcessor& proc; Style style; juce::String caption; bool learning = false;
    juce::Slider* slider = nullptr; std::unique_ptr<juce::Component> widget;
    std::unique_ptr<juce::SliderParameterAttachment> sAtt; std::unique_ptr<juce::ComboBoxParameterAttachment> cAtt; std::unique_ptr<juce::ButtonParameterAttachment> bAtt;
};

// A titled box that owns its controls.
class Panel : public juce::Component
{
public:
    Panel (MemoryJunoProcessor& p, juce::String t, juce::Colour c = col::accent) : proc (p), title (std::move (t)), colour (c) {}
    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (.5f); g.setColour (col::panel); g.fillRoundedRectangle (r, 6);
        g.setColour (colour); g.setFont (font (11.5f, true)); g.drawText (title, 10, 6, getWidth() - 20, 14, juce::Justification::centredLeft);
    }
    // Places controls side by side in equal cells.
    void row (Style s, std::initializer_list<const char*> ids, juce::Rectangle<int> area, int gap = 4)
    {
        const int n = (int) ids.size(); int i = 0;
        for (auto* id : ids)
        {
            const int x0 = area.getX() + (area.getWidth() + gap) * i / n, x1 = area.getX() + (area.getWidth() + gap) * (i + 1) / n - gap; ++i;
            if (*id) put (s, id, { x0, area.getY(), x1 - x0, area.getHeight() });
        }
    }
    Control& put (Style s, const char* id, juce::Rectangle<int> b) { auto* c = controls.add (new Control (proc, id, s, colour)); addAndMakeVisible (c); c->setBounds (b); return *c; }
    Control* find (const char* id) { const int i = mj::paramIndex (id); for (auto* c : controls) if (c->param == i) return c; return nullptr; }
    void when (std::initializer_list<const char*> ids, std::function<bool()> f) { for (auto* id : ids) if (auto* c = find (id)) c->enabledWhen = f; }
    void refresh() { for (auto* c : controls) c->refresh(); }
    float val (const char* id) const { return proc.raw (mj::paramIndex (id)); }
    juce::OwnedArray<Control> controls;
protected:
    MemoryJunoProcessor& proc; juce::String title; juce::Colour colour;
};

class EnvView : public juce::Component
{
public:
    EnvView (MemoryJunoProcessor& p, int i) : proc (p), index (i) { setInterceptsMouseClicks (false, false); }
    void refresh() { float s = 0; for (int k = 0; k < 4; ++k) s = s * 31 + proc.raw (mj::P::env (index, k)); if (s != last) { last = s; repaint(); } }
    void paint (juce::Graphics& g) override
    {
        auto v = [this] (int k) { return proc.raw (mj::P::env (index, k)); };
        const auto r = getLocalBounds().toFloat().reduced (2); auto w = [&] (float t) { return r.getWidth() * .27f * std::pow (t / 15.f, .28f); };
        const float a = w (v (0)), d = w (v (1)), rel = w (v (3)), s = v (2), sus = r.getWidth() * .16f; juce::Path p; p.startNewSubPath (r.getX(), r.getBottom());
        auto pt = [&] (float x, float y) { p.lineTo (r.getX() + x, r.getBottom() - y * r.getHeight()); };
        for (int i = 1; i <= 16; ++i) { const float t = (float) i / 16; pt (a * t, 1.25f * (1 - std::pow (.2f, t))); }
        for (int i = 1; i <= 16; ++i) { const float t = (float) i / 16; pt (a + d * t, s + (1 - s) * std::exp (-5 * t)); }
        pt (a + d + sus, s); for (int i = 1; i <= 16; ++i) { const float t = (float) i / 16; pt (a + d + sus + rel * t, s * std::exp (-5 * t)); }
        g.setColour (col::accent); g.strokePath (p, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved)); p.lineTo (r.getX() + a + d + sus + rel, r.getBottom()); p.closeSubPath(); g.setColour (col::accent.withAlpha (.12f)); g.fillPath (p);
    }
private:
    MemoryJunoProcessor& proc; int index; float last = -1;
};

// Shows the pitch path of one oscillator and where the newest voice is on it.
class GlideView : public juce::Component
{
public:
    GlideView (MemoryJunoProcessor& p, int i) : proc (p), index (i) { setInterceptsMouseClicks (false, false); }
    void refresh() { float s = proc.engine.glide[index].load(); for (int k = mj::P::gOn; k <= mj::P::gStart; ++k) s = s * 1.7f + proc.raw (mj::P::osc (index, k)); if (s != last) { last = s; repaint(); } }
    void paint (juce::Graphics& g) override
    {
        float q[mj::P::kOscN]; for (int k = 0; k < mj::P::kOscN; ++k) q[k] = proc.raw (mj::P::osc (index, k));
        const bool on = q[mj::P::gOn] > .5f; const auto c = on ? col::amber : col::dim.withAlpha (.5f);
        const auto r = getLocalBounds().toFloat(); g.setColour (col::back); g.fillRoundedRectangle (r, 4); const auto in = r.reduced (8, 7);
        const bool down = q[mj::P::gDir] > .5f; auto y = [&] (float st) { return (down ? in.getY() : in.getBottom()) - st / 13.f * in.getHeight(); };
        g.setColour (col::line); g.drawHorizontalLine ((int) y (0), in.getX(), in.getRight());
        juce::Path p; for (int i = 0; i <= 200; ++i) { const double x = juce::jmin (.9999, i / 200.0); const float px = in.getX() + in.getWidth() * (float) i / 200, py = y (mj::GlideMotion::offset (q, x)); if (i == 0) p.startNewSubPath (px, py); else p.lineTo (px, py); }
        g.setColour (c); g.strokePath (p, juce::PathStrokeType (1.8f));
        g.setColour (c.withMultipliedAlpha (.5f)); g.drawVerticalLine ((int) (in.getX() + in.getWidth() * q[mj::P::gStart]), in.getY(), in.getBottom());
        const float pos = proc.engine.glide[index].load(); if (on && pos >= 0) { g.setColour (col::text); g.fillEllipse (juce::Rectangle<float> (7, 7).withCentre ({ in.getX() + in.getWidth() * pos, y (mj::GlideMotion::offset (q, pos)) })); }
    }
private:
    MemoryJunoProcessor& proc; int index; float last = -999;
};
}
