#pragma once
#include "Widgets.h"

namespace ui
{
// 16 columns: pitch, velocity and gate by dragging; state, accent and slide by clicking.
class SequencerGrid : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit SequencerGrid (MemoryJunoProcessor& p) : proc (p) { setTooltip ("Drag pitch, velocity and gate. Click the bottom rows. Double-click a pitch to reset it."); }
    void refresh()
    {
        float s = (float) proc.engine.seqStep.load() + proc.raw (mj::P::seq (mj::P::qLength)) * 3;
        for (int i = mj::P::step (0, 0); i < mj::P::COUNT; ++i) s = std::fmod (s * 1.31f + proc.raw (i), 1.0e5f);
        if (s != last) { last = s; repaint(); }
    }
    void paint (juce::Graphics& g) override
    {
        const int len = (int) proc.raw (mj::P::seq (mj::P::qLength)), now = proc.engine.seqStep.load();
        static const char* labels[] = { "PITCH", "VELOCITY", "GATE", "STEP", "ACCENT", "SLIDE" };
        g.setFont (font (10)); for (int r = 0; r < kRows; ++r) { g.setColour (col::dim); g.drawText (labels[r], 0, y (r), kLab - 6, h (r), juce::Justification::centredRight); }
        for (int i = 0; i < mj::kSteps; ++i)
        {
            const float a = i < len ? 1.f : .3f; const int state = (int) v (i, mj::P::tState); const bool plays = state == 0;
            if (i == now) { g.setColour (col::accent.withAlpha (.16f)); g.fillRoundedRectangle (cell (i, 0).getUnion (cell (i, kRows - 1)).toFloat().expanded (1.5f), 4); }
            for (int r = 0; r < kRows; ++r)
            {
                const auto c = cell (i, r).toFloat(); g.setColour ((i % 4 == 0 ? col::raised.brighter (.06f) : col::raised).withMultipliedAlpha (a)); g.fillRoundedRectangle (c, 3);
                const float ink = a * (plays ? 1.f : .25f);
                if (r == 0)
                {
                    const float p = v (i, mj::P::tPitch), mid = c.getCentreY(), hh = c.getHeight() / 2 - 3, top = mid - p / 24 * hh;
                    g.setColour (col::line.withMultipliedAlpha (a)); g.fillRect (c.getX() + 3, mid - .5f, c.getWidth() - 6, 1.f);
                    g.setColour (col::accent.withMultipliedAlpha (ink)); g.fillRect (juce::Rectangle<float>::leftTopRightBottom (c.getX() + 4, juce::jmin (top, mid) - 1, c.getRight() - 4, juce::jmax (top, mid) + 1));
                    g.setColour (col::text.withMultipliedAlpha (ink)); g.setFont (font (11, true)); g.drawText ((p > 0 ? "+" : "") + juce::String ((int) p), p > 12 ? c.withTop (mid) : c.withHeight (16), juce::Justification::centred);
                }
                else if (r < 3) { g.setColour (col::accent.withMultipliedAlpha (ink * (r == 1 ? .8f : .5f))); g.fillRoundedRectangle (c.reduced (2).withWidth ((c.getWidth() - 4) * v (i, r == 1 ? mj::P::tVel : mj::P::tGate)), 2); }
                else if (r == 3) { g.setColour ((plays ? col::text : state == 2 ? col::accent : col::dim).withMultipliedAlpha (a)); g.setFont (font (10.5f)); g.drawText (mj::params()[(size_t) mj::P::step (i, mj::P::tState)].choices[(size_t) state], c, juce::Justification::centred); }
                else if (v (i, r == 4 ? mj::P::tAccent : mj::P::tSlide) > .5f) { g.setColour (col::accent.withMultipliedAlpha (ink)); g.fillRoundedRectangle (c.reduced (2), 2); }
            }
        }
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        active = nullptr; const int i = (e.x - kLab) * mj::kSteps / juce::jmax (1, getWidth() - kLab); if (e.x < kLab || i >= mj::kSteps) return;
        for (int r = 0; r < kRows; ++r) if (e.y >= y (r) && e.y < y (r) + h (r) + 2)
        {
            row = r; column = i; static constexpr int k[] = { mj::P::tPitch, mj::P::tVel, mj::P::tGate, mj::P::tState, mj::P::tAccent, mj::P::tSlide };
            active = proc.apvts.getParameter (mj::params()[(size_t) mj::P::step (i, k[r])].id); active->beginChangeGesture(); start = active->convertFrom0to1 (active->getValue());
            if (r == 3) set ((float) (((int) start + (e.mods.isPopupMenu() ? 3 : 1)) % 4)); else if (r > 3) set (start > .5f ? 0.f : 1.f); else mouseDrag (e);
            return;
        }
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (active == nullptr || row > 2) return;
        if (row == 0) set (juce::jlimit (-24.f, 24.f, std::round (start - (float) e.getDistanceFromDragStartY() / 4)));
        else { const auto c = cell (column, row); set (juce::jlimit (.05f, 1.f, (float) (e.x - c.getX()) / (float) c.getWidth())); }
    }
    void mouseUp (const juce::MouseEvent&) override { if (active) active->endChangeGesture(); active = nullptr; }
    void mouseDoubleClick (const juce::MouseEvent& e) override { mouseDown (e); if (active && row == 0) set (0); mouseUp (e); }
private:
    static constexpr int kRows = 6, kLab = 62;
    int h (int r) const { static constexpr int s[] = { 0, 16, 16, 20, 14, 14 }; return r ? s[r] : getHeight() - 90; }
    int y (int r) const { int t = 0; for (int i = 0; i < r; ++i) t += h (i) + 2; return t; }
    juce::Rectangle<int> cell (int i, int r) const { const int w = getWidth() - kLab, a = kLab + w * i / mj::kSteps, b = kLab + w * (i + 1) / mj::kSteps; return { a + 2, y (r), b - a - 4, h (r) }; }
    float v (int i, int k) const { return proc.raw (mj::P::step (i, k)); }
    void set (float x) { active->setValueNotifyingHost (active->convertTo0to1 (x)); repaint(); }
    MemoryJunoProcessor& proc; juce::RangedAudioParameter* active = nullptr; int row = 0, column = 0; float start = 0, last = -1;
};
}
