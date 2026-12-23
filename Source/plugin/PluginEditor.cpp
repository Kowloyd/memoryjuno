#include "PluginEditor.h"
using namespace ui;
using R = juce::Rectangle<int>;

MemoryJunoEditor::MemoryJunoEditor (MemoryJunoProcessor& p)
    : AudioProcessorEditor (p), proc (p), grid (p), browser (p), keys (p.keyboard, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    setLookAndFeel (&look); addAndMakeVisible (content); content.addAndMakeVisible (header);
    buildMain(); buildTabs();
    keys.setAvailableRange (24, 108); keys.setKeyWidth ((float) (kW - 16) / 50.f); keys.setLowestVisibleKey (24); keys.setScrollButtonsVisible (false);
    keys.setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colour (0xffc4d3d4)); keys.setColour (juce::MidiKeyboardComponent::blackNoteColourId, juce::Colour (0xff0b1f25));
    keys.setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, col::back); keys.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, col::accent.withAlpha (.8f)); keys.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, col::accent.withAlpha (.35f));
    keys.setColour (juce::MidiKeyboardComponent::shadowColourId, juce::Colours::transparentBlack);
    keys.setBounds (8, 702, kW - 16, 56); content.addAndMakeVisible (keys);
    content.addChildComponent (browser); browser.setBounds (8, 52, kW - 16, 642); browser.onClose = [this] { browser.setVisible (false); };
    showTab (0);
    const int w = proc.editorWidth.load();      // read first: the calls below already trigger resized()
    setResizable (true, true); getConstrainer()->setFixedAspectRatio ((double) kW / kH); setResizeLimits (kW * 6 / 10, kH * 6 / 10, kW * 2, kH * 2);
    const int use = w >= kW * 6 / 10 && w <= kW * 2 ? w : kW; setSize (use, juce::roundToInt (use * (double) kH / kW));
    startTimerHz (24); timerCallback();
}
MemoryJunoEditor::~MemoryJunoEditor() { stopTimer(); setLookAndFeel (nullptr); }

void MemoryJunoEditor::resized()
{
    content.setBounds (0, 0, kW, kH); content.setTransform (juce::AffineTransform::scale ((float) getWidth() / kW)); header.setBounds (0, 0, kW, 46);
    if (getWidth() > 0) proc.editorWidth = getWidth();
}

Panel& MemoryJunoEditor::panel (juce::Component& parent, const juce::String& t, R b, juce::Colour c)
{
    auto* p = panels.add (new Panel (proc, t, c)); parent.addAndMakeVisible (p); p->setBounds (b); return *p;
}

void MemoryJunoEditor::Header::paint (juce::Graphics& g)
{
    g.setColour (col::text); g.setFont (font (18, true)); g.drawText ("MEMORY JUNO", 14, 0, 160, 46, juce::Justification::centredLeft);
    const R m (952, 20, 110, 6); g.setColour (col::raised); g.fillRoundedRectangle (m.toFloat(), 3);
    const float db = juce::Decibels::gainToDecibels (e.meter, -60.f), x = juce::jlimit (0.f, 1.f, (db + 60) / 60);
    g.setColour (db > -1.5f ? col::amber : col::accent); g.fillRoundedRectangle (m.toFloat().withWidth (m.getWidth() * x), 3);
    g.setColour (col::dim); g.setFont (font (10.5f)); g.drawText ("VOICES " + juce::String (juce::jmax (0, e.voices)), 952, 28, 110, 14, juce::Justification::centredLeft);
}

void MemoryJunoEditor::buildMain()
{
    // header
    prev.setBounds (196, 9, 28, 28); name.setBounds (228, 9, 330, 28); next.setBounds (562, 9, 28, 28); saveB.setBounds (598, 9, 62, 28);
    for (auto* b : { &prev, &next, &name, &saveB }) content.addAndMakeVisible (b);
    prev.onClick = [this] { proc.presets.step (-1); browser.sync(); }; next.onClick = [this] { proc.presets.step (1); browser.sync(); };
    name.onClick = [this] { if (browser.isVisible()) browser.setVisible (false); else browser.open(); };
    saveB.onClick = [this] { if (proc.presets.save().isNotEmpty()) browser.open(); };
    mode = std::make_unique<Control> (proc, "mode", Style::Segments); mode->setCaption ({}); mode->setBounds (690, 11, 228, 24); content.addAndMakeVisible (*mode);
    volume = std::make_unique<Control> (proc, "volume", Style::Knob); volume->setBounds (1096, 1, 66, 45); content.addAndMakeVisible (*volume);

    // oscillators
    for (int i = 0; i < 3; ++i)
    {
        const auto n = juce::String (i + 1); auto& p = panel (content, "OSC " + n, { 8 + i * 208, 52, 202, 190 });
        const auto id = [&] (const char* s) { return ("o" + n + "_" + s).toStdString(); };
        const auto wave = id ("wave"), co = id ("coarse"), fi = id ("fine"), pw = id ("pw"), pd = id ("pwm_depth"), pr = id ("pwm_rate"), ph = id ("phase");
        p.put (Style::Combo, wave.c_str(), { 72, 4, 120, 22 }).setCaption ({});
        p.row (Style::Knob, { co.c_str(), fi.c_str(), ph.c_str() }, { 10, 36, 182, 70 }); p.row (Style::Knob, { pw.c_str(), pd.c_str(), pr.c_str() }, { 10, 112, 182, 70 });
        p.when ({ pw.c_str() }, [&p, wave] { const int w = (int) p.val (wave.c_str()); return w == mj::Pulse || w == mj::Pwm; });
        p.when ({ pd.c_str(), pr.c_str() }, [&p, wave] { return (int) p.val (wave.c_str()) == mj::Pwm; });
    }
    {
        auto& p = panel (content, "CHARACTER", { 632, 52, 124, 190 });
        p.put (Style::Segments, "character", { 10, 26, 104, 22 }).setCaption ({});
        p.put (Style::Knob, "drift", { 32, 52, 60, 62 }); p.put (Style::Toggle, "sync", { 6, 122, 54, 40 }); p.put (Style::Knob, "sync_amt", { 62, 118, 56, 64 });
        p.when ({ "sync_amt" }, [&p] { return p.val ("sync") > .5f; });
    }
    {
        auto& p = panel (content, "FILTER", { 762, 52, 410, 190 });
        p.put (Style::Segments, "flt_mode", { 74, 5, 160, 21 }).setCaption ({});
        p.put (Style::Combo, "flt_routing", { 242, 5, 82, 21 }).setCaption ({}); p.put (Style::Knob, "flt_balance", { 336, 2, 62, 50 });
        p.put (Style::Knob, "flt_cutoff", { 8, 46, 112, 118 }); p.put (Style::Knob, "flt_res", { 122, 46, 112, 118 });
        p.row (Style::Knob, { "flt_env", "flt_key", "flt_drive" }, { 238, 58, 162, 62 });
        p.row (Style::Knob, { "flt_hpf", "flt_mod_amt", "flt_mod_rate" }, { 238, 124, 162, 60 });
        p.when ({ "flt_routing", "flt_balance" }, [&p] { return (int) p.val ("flt_mode") == 2; });
    }
    // mixer
    {
        auto& p = panel (content, "MIXER", { 8, 248, 410, 200 });
        const char* lev[] = { "o1_level", "o2_level", "o3_level", "sub_level", "noise_level" }; const char* send[] = { "o1_send", "o2_send", "o3_send", "sub_send", "noise_send" };
        const char* route[] = { "o1_route", "o2_route", "o3_route", "sub_route", "noise_route" }; const char* cap[] = { "OSC 1", "OSC 2", "OSC 3", "SUB", "NOISE" };
        for (int i = 0; i < 5; ++i)
        {
            const int x = 10 + i * 66; p.put (Style::Fader, lev[i], { x, 24, 60, 88 }).setCaption (cap[i]); p.put (Style::Knob, send[i], { x, 114, 60, 50 }); p.put (Style::Combo, route[i], { x, 170, 60, 21 }).setCaption ({});
        }
        p.put (Style::Fader, "ring", { 340, 24, 60, 88 });
    }
    // envelopes
    const char* titles[] = { "AMP ENVELOPE", "FILTER ENVELOPE", "MOD ENVELOPE" }; const char* pre[] = { "amp_", "fenv_", "menv_" };
    for (int i = 0; i < 3; ++i)
    {
        auto& p = panel (content, titles[i], { 424 + i * 251, 248, 246, 200 }); const std::string s = pre[i];
        auto* v = envs.add (new EnvView (proc, i)); p.addAndMakeVisible (v); v->setBounds (10, 24, 226, 44);
        const auto a = s + "a", d = s + "d", u = s + "s", r = s + "r", vel = s + "vel", key = s + "key", re = s + "retrig";
        p.row (Style::Knob, { a.c_str(), d.c_str(), u.c_str(), r.c_str() }, { 8, 72, 230, 62 });
        p.put (Style::Knob, key.c_str(), { 8, 140, 54, 54 }); p.put (Style::Combo, re.c_str(), { 160, 144, 78, 40 });
        p.put (Style::Knob, vel.c_str(), { 67, 140, 54, 54 });
        if (i == 2) { p.controls.getLast()->setBounds (56, 140, 52, 54); p.find (key.c_str())->setBounds (4, 140, 52, 54); p.put (Style::Knob, "modenv_amt", { 108, 140, 52, 54 }); }
    }
}

void MemoryJunoEditor::buildTabs()
{
    static const char* names[] = { "Glide Motion", "Osc Modulation", "Sub + Noise", "LFO + Matrix", "Effects", "Arpeggiator", "Sequencer", "Voice + MIDI" };
    for (int i = 0; i < 8; ++i)
    {
        auto* b = tabs.add (new juce::TextButton (names[i])); b->setBounds (8 + i * 146, 454, 142, 26); b->onClick = [this, i] { showTab (i); }; content.addAndMakeVisible (b);
        if (i == 0) b->setColour (juce::TextButton::buttonOnColourId, col::amber);
        auto* c = pages.add (new juce::Component()); c->setBounds (8, 486, kW - 16, 210); content.addChildComponent (c);
    }
    const int W = kW - 16;
    for (int i = 0; i < 3; ++i)
    {
        const auto n = juce::String (i + 1); const std::string o = ("o" + n + "_").toStdString(); auto id = [&] (const char* s) { return o + s; };
        const R box (i * (W + 6) / 3, 0, (W + 6) / 3 - 6, 210);
        {
            auto& p = panel (*pages[0], "GLIDE MOTION  OSC " + n, box, col::amber);
            const auto on = id ("gl_on"), dir = id ("gl_dir"), mot = id ("gl_stepped"), play = id ("gl_loop"), trig = id ("gl_trig"), cur = id ("gl_curve"), sy = id ("gl_sync"), dv = id ("gl_div"), tm = id ("gl_time"), st = id ("gl_steps"), rg = id ("gl_range"), fn = id ("gl_fine"), sp = id ("gl_start"), rt = id ("gl_retrig");
            p.put (Style::Toggle, on.c_str(), { box.getWidth() - 46, 4, 38, 18 }).setCaption ({});
            auto* v = glides.add (new GlideView (proc, i)); p.addAndMakeVisible (v); v->setBounds (10, 26, box.getWidth() - 20, 50);
            p.row (Style::Combo, { dir.c_str(), mot.c_str(), play.c_str(), cur.c_str() }, { 10, 80, box.getWidth() - 20, 36 });
            p.row (Style::Combo, { trig.c_str(), sy.c_str(), dv.c_str() }, { 10, 118, 272, 36 }); p.put (Style::Toggle, rt.c_str(), { 300, 118, 70, 36 });
            p.row (Style::Knob, { rg.c_str(), fn.c_str(), st.c_str(), sp.c_str(), tm.c_str() }, { 10, 156, box.getWidth() - 20, 50 });
            const auto active = [&p, on] { return p.val (on.c_str()) > .5f; };
            for (auto* c : p.controls) if (c->param != mj::paramIndex (on)) c->enabledWhen = active;
            p.when ({ st.c_str() }, [&p, active, mot] { return active() && p.val (mot.c_str()) > .5f; }); p.when ({ dv.c_str() }, [&p, active, sy] { return active() && p.val (sy.c_str()) > .5f; }); p.when ({ tm.c_str() }, [&p, active, sy] { return active() && p.val (sy.c_str()) < .5f; });
        }
        {
            auto& p = panel (*pages[1], "MODULATION  OSC " + n, box);
            const auto on = id ("mod_on"), am = id ("mod_amt"), ra = id ("mod_rate"), wv = id ("mod_wave"), ph = id ("mod_phase"), sy = id ("mod_sync"), dv = id ("mod_div"), ds = id ("mod_dest");
            p.put (Style::Toggle, on.c_str(), { box.getWidth() - 46, 4, 38, 18 }).setCaption ({});
            p.row (Style::Knob, { am.c_str(), ra.c_str(), ph.c_str() }, { 20, 36, box.getWidth() - 40, 80 }, 10); p.row (Style::Combo, { ds.c_str(), wv.c_str() }, { 10, 134, 190, 40 }); p.put (Style::Toggle, sy.c_str(), { 208, 134, 60, 40 }); p.put (Style::Combo, dv.c_str(), { 276, 134, box.getWidth() - 286, 40 });
            const auto active = [&p, on] { return p.val (on.c_str()) > .5f; }; for (auto* c : p.controls) if (c->param != mj::paramIndex (on)) c->enabledWhen = active;
            p.when ({ ra.c_str() }, [&p, active, sy] { return active() && p.val (sy.c_str()) < .5f; }); p.when ({ dv.c_str() }, [&p, active, sy] { return active() && p.val (sy.c_str()) > .5f; });
        }
    }
    {
        auto& p = panel (*pages[2], "SUB OSCILLATOR", { 0, 0, 664, 210 });
        p.row (Style::Combo, { "sub_wave", "sub_oct", "sub_mode" }, { 10, 32, 330, 40 }, 8);
        p.row (Style::Knob, { "sub_fine", "sub_phase", "sub_pan", "sub_drive" }, { 10, 100, 330, 80 }, 8); p.row (Style::Knob, { "sub_mod_amt", "sub_mod_rate", "sub_semi", "sub_track" }, { 356, 100, 298, 80 }, 8);
        p.when ({ "sub_semi", "sub_track" }, [&p] { return (int) p.val ("sub_mode") == 1; });
        auto& n = panel (*pages[2], "NOISE", { 670, 0, W - 670, 210 }); n.put (Style::Combo, "noise_type", { 10, 32, 150, 40 });
        n.row (Style::Knob, { "noise_colour", "noise_width", "noise_reso", "noise_mod_amt", "noise_mod_rate" }, { 10, 100, W - 690, 80 }, 8);
    }
    for (int i = 0; i < 2; ++i)
    {
        const std::string o = "lfo" + std::to_string (i + 1) + "_"; auto& p = panel (*pages[3], "LFO " + juce::String (i + 1), { i * 232, 0, 226, 210 }); auto id = [&] (const char* s) { return o + s; };
        const auto a = id ("rate"), b = id ("amt"), c = id ("phase"), d = id ("fade"), w = id ("wave"), s = id ("sync"), v = id ("div"), r = id ("retrig");
        p.row (Style::Knob, { a.c_str(), b.c_str(), c.c_str(), d.c_str() }, { 8, 28, 210, 66 }); p.put (Style::Combo, w.c_str(), { 10, 108, 118, 38 }); p.put (Style::Toggle, r.c_str(), { 140, 108, 76, 38 }); p.put (Style::Combo, v.c_str(), { 10, 156, 118, 38 }); p.put (Style::Toggle, s.c_str(), { 140, 156, 76, 38 });
        p.when ({ a.c_str() }, [&p, s] { return p.val (s.c_str()) < .5f; }); p.when ({ v.c_str() }, [&p, s] { return p.val (s.c_str()) > .5f; });
    }
    {
        auto& p = panel (*pages[3], "MODULATION MATRIX     source  x  via  >  target", { 464, 0, W - 464, 210 });
        for (int i = 0; i < 8; ++i)
        {
            const std::string o = "mx" + std::to_string (i + 1) + "_"; const int x = 10 + (i / 4) * 346, y = 28 + (i % 4) * 45; const auto s = o + "src", v = o + "via", d = o + "dst", a = o + "amt";
            p.put (Style::Combo, s.c_str(), { x, y + 9, 94, 24 }).setCaption ({}); p.put (Style::Combo, v.c_str(), { x + 98, y + 9, 86, 24 }).setCaption ({}); p.put (Style::Combo, d.c_str(), { x + 188, y + 9, 98, 24 }).setCaption ({}); p.put (Style::Knob, a.c_str(), { x + 288, y, 50, 44 });
            p.when ({ a.c_str(), v.c_str() }, [&p, s, d] { return p.val (s.c_str()) > 0 && p.val (d.c_str()) > 0; });
        }
    }
    {
        struct Fx { const char* title; const char* on; int x, w; }; const Fx f[] = { { "CHORUS", "cho_on", 0, 236 }, { "PHASER", "pha_on", 242, 330 }, { "DELAY", "dly_on", 578, 330 }, { "REVERB", "rev_on", 914, W - 914 } }; Panel* q[4];
        for (int i = 0; i < 4; ++i) { q[i] = &panel (*pages[4], f[i].title, { f[i].x, 0, f[i].w, 210 }); q[i]->put (Style::Toggle, f[i].on, { f[i].w - 46, 4, 38, 18 }).setCaption ({}); }
        q[0]->put (Style::Segments, "cho_mode", { 10, 48, 216, 24 }).setCaption ({}); q[0]->row (Style::Knob, { "cho_rate", "cho_depth", "cho_width", "cho_mix" }, { 8, 110, 220, 72 });
        q[1]->put (Style::Combo, "pha_stages", { 10, 32, 90, 40 }); q[1]->put (Style::Toggle, "pha_sync", { 116, 32, 70, 40 }); q[1]->put (Style::Combo, "pha_div", { 204, 32, 116, 40 }); q[1]->row (Style::Knob, { "pha_rate", "pha_depth", "pha_fb", "pha_width", "pha_mix" }, { 8, 110, 314, 72 });
        q[2]->put (Style::Combo, "dly_ping", { 10, 32, 100, 40 }); q[2]->put (Style::Toggle, "dly_sync", { 120, 32, 70, 40 }); q[2]->put (Style::Combo, "dly_div", { 204, 32, 116, 40 }); q[2]->row (Style::Knob, { "dly_time", "dly_fb", "dly_filter", "dly_mix" }, { 20, 110, 290, 72 }, 10);
        q[3]->put (Style::Segments, "rev_mode", { 10, 48, W - 934, 24 }).setCaption ({}); q[3]->row (Style::Knob, { "rev_size", "rev_decay", "rev_damp", "rev_mix" }, { 8, 110, W - 930, 72 });
        for (int i = 0; i < 4; ++i) { auto* pp = q[i]; const char* on = f[i].on; for (auto* c : pp->controls) if (c->param != mj::paramIndex (on)) c->enabledWhen = [pp, on] { return pp->val (on) > .5f; }; }
        for (auto [k, s, a, b] : { std::tuple { 1, "pha_sync", "pha_rate", "pha_div" }, std::tuple { 2, "dly_sync", "dly_time", "dly_div" } })
        { auto* pp = q[k]; const char* on = f[k].on; const char* sy = s; pp->when ({ a }, [=] { return pp->val (on) > .5f && pp->val (sy) < .5f; }); pp->when ({ b }, [=] { return pp->val (on) > .5f && pp->val (sy) > .5f; }); }
    }
    {
        auto& p = panel (*pages[5], "ARPEGGIATOR", { 0, 0, W, 210 }); p.put (Style::Toggle, "arp_on", { 110, 4, 38, 18 }).setCaption ({});
        p.put (Style::Combo, "arp_mode", { 20, 36, 180, 40 }); p.put (Style::Combo, "arp_div", { 220, 36, 140, 40 }); p.put (Style::Toggle, "arp_sync", { 380, 36, 90, 40 }); p.put (Style::Toggle, "arp_latch", { 480, 36, 90, 40 }); p.put (Style::Toggle, "arp_retrig", { 580, 36, 90, 40 });
        p.row (Style::Knob, { "arp_rate", "arp_oct", "arp_gate", "arp_swing", "arp_accent", "arp_length" }, { 20, 100, 650, 86 }, 20);
        for (auto* c : p.controls) if (c->param != mj::paramIndex ("arp_on")) c->enabledWhen = [&p] { return p.val ("arp_on") > .5f; };
        p.when ({ "arp_rate" }, [&p] { return p.val ("arp_on") > .5f && p.val ("arp_sync") < .5f; }); p.when ({ "arp_div" }, [&p] { return p.val ("arp_on") > .5f && p.val ("arp_sync") > .5f; });
        auto* t = new juce::Label ({}, "Step Length restarts the pattern after 1-16 steps and puts the accent there (0 = off).\n\nLatch keeps the chord after you let go; a new chord replaces it.\n\nThe arpeggiator and the sequencer are independent and can run together.");
        t->setFont (font (13)); t->setColour (juce::Label::textColourId, col::dim); t->setJustificationType (juce::Justification::topLeft); t->setBounds (740, 36, 400, 150); pages[5]->addAndMakeVisible (pages.add (t)); 
    }
    {
        auto& p = panel (*pages[6], "SEQUENCER", { 0, 0, W, 210 }); p.put (Style::Toggle, "seq_on", { 92, 4, 38, 18 }).setCaption ({}); p.put (Style::Momentary, "seq_reset", { 186, 4, 64, 20 });
        p.row (Style::Combo, { "seq_trig", "seq_dir" }, { 10, 30, 240, 38 }, 6); p.put (Style::Combo, "seq_div", { 10, 74, 117, 38 }); p.put (Style::Toggle, "seq_sync", { 140, 74, 100, 38 });
        p.row (Style::Knob, { "seq_length", "seq_swing", "seq_rate" }, { 10, 126, 240, 72 });
        p.when ({ "seq_rate" }, [&p] { return p.val ("seq_sync") < .5f; }); p.when ({ "seq_div" }, [&p] { return p.val ("seq_sync") > .5f; });
        p.addAndMakeVisible (grid); grid.setBounds (258, 10, W - 268, 190);
    }
    {
        auto& p = panel (*pages[7], "VOICE", { 0, 0, 760, 210 });
        p.put (Style::Combo, "porta_mode", { 10, 32, 116, 40 }); p.put (Style::Combo, "quality", { 142, 32, 116, 40 }); p.put (Style::Toggle, "mpe", { 274, 32, 70, 40 });
        p.row (Style::Knob, { "porta_time", "bend_range", "transpose", "tune", "uni_count", "uni_detune", "uni_spread", "voice_pan" }, { 10, 104, 740, 80 }, 10);
        p.when ({ "porta_time" }, [&p] { return p.val ("porta_mode") > .5f; }); p.when ({ "uni_count", "uni_detune", "uni_spread" }, [&p] { return (int) p.val ("mode") == 2; });
        panel (*pages[7], "MIDI", { 766, 0, W - 766, 210 });
        auto* t = new juce::Label ({}, "Right-click any knob for MIDI Learn, then move a controller.\n\nAlways active: pitch bend, mod wheel (CC 1), expression (CC 11), sustain (CC 64), channel and poly aftertouch.\n\nMPE uses channel 1 as master and 2-16 for notes, with a 48 semitone bend range and CC 74 as Slide.");
        t->setFont (font (13)); t->setColour (juce::Label::textColourId, col::dim); t->setJustificationType (juce::Justification::topLeft); t->setBounds (774, 30, W - 786, 170); pages[7]->addAndMakeVisible (pages.add (t));
    }
}

void MemoryJunoEditor::showTab (int i) { for (int k = 0; k < tabs.size(); ++k) { tabs[k]->setToggleState (k == i, juce::dontSendNotification); pages[k]->setVisible (k == i); } }

void MemoryJunoEditor::timerCallback()
{
    for (auto* p : panels) if (p->isShowing() || frame == 0) p->refresh();
    for (auto* v : envs) v->refresh();
    for (auto* v : glides) v->refresh();
    grid.refresh();
    volume->refresh(); mode->refresh();
    const float pk = proc.engine.peak.load(); const int v = proc.engine.voices.load();
    if (std::abs (pk - meter) > .0005f || v != voices) { meter = pk; voices = v; header.repaint (940, 0, 140, 46); }
    if (frame++ % 6 == 0) name.setButtonText (proc.presets.name() + (proc.presets.modified() ? " *" : "") + "   |   " + proc.presets.category());
}
