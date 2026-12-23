// Note -> voice assignment for Poly, Mono and Unison, with sustain pedal, portamento and stealing.
#pragma once
#include "SynthVoice.h"

namespace mj
{
class VoiceManager
{
public:
    VoiceManager() { for (int i = 0; i < kVoices; ++i) v[i].init (i); }
    SynthVoice v[kVoices];
    int newest = 0;

    void prepare (double osr) { for (auto& x : v) x.prepare (osr); }
    void reset() { for (auto& x : v) x.hardReset(); depth = 0; pedal = false; lastPitch = -1; }
    int active() const { int n = 0; for (auto& x : v) n += x.sounding(); return n; }
    bool anyHeld() const { for (auto& x : v) if (x.sounding() && x.held()) return true; return depth > 0; }

    void noteOn (const Context& c, NoteStart s, bool slide = false)
    {
        const int mode = (int) c.p[P::mode];
        const bool phrase = anyHeld();
        const int pm = (int) c.p[P::portaMode];
        const float from = slide && s.glideFrom >= 0 ? s.glideFrom : mode ? v[0].sounding() ? v[0].pitchNow() : lastPitch : lastPitch;
        if (from >= 0 && (slide || pm == 1 || (pm == 2 && phrase)))
        {
            s.glideFrom = from;
            s.glideTime = slide ? std::max (.03f, c.p[P::portaTime]) : c.p[P::portaTime];
        }
        lastPitch = (float) s.note;
        if (mode == 0) { poly (c, s); return; }
        push (s);
        s.legato = phrase;
        playMono (c, s);
    }
    void noteOff (const Context& c, int note, int chan, int src)
    {
        if ((int) c.p[P::mode] == 0)
        {
            for (auto& x : v) if (x.sounding() && x.keyIsDown (note, chan, src)) x.keyUp (pedal && src == 0);
            return;
        }
        int top = depth - 1, at = -1;
        for (int i = 0; i < depth; ++i) if (stack[i].note == note && stack[i].chan == chan && stack[i].src == src) at = i;
        if (at < 0) return;
        if (pedal && src == 0 && depth == 1) { depth = 0; for (auto& x : v) if (x.sounding()) x.keyUp (true); return; }
        for (int i = at; i < depth - 1; ++i) stack[i] = stack[i + 1];
        --depth;
        if (depth == 0) { for (auto& x : v) if (x.sounding()) x.release(); }
        else if (at == top)
        {
            NoteStart s = stack[depth - 1]; s.legato = true;
            if ((int) c.p[P::portaMode]) { s.glideFrom = v[0].pitchNow(); s.glideTime = c.p[P::portaTime]; }
            lastPitch = (float) s.note;
            playMono (c, s);
        }
    }
    void setPedal (bool down) { pedal = down; if (! down) for (auto& x : v) x.pedalUp(); }
    void polyPressure (int note, float val) { for (auto& x : v) if (x.sounding() && x.note() == note) x.setPressure (val); }
    void releaseAll() { depth = 0; for (auto& x : v) if (x.sounding()) x.release(); }

private:
    void poly (const Context& c, const NoteStart& s)
    {
        int pick = -1;
        for (int i = 0; i < kVoices; ++i)                       // same key again: reuse its voice
            if (v[i].sounding() && v[i].note() == s.note && v[i].chan() == s.chan && v[i].source() == s.src) pick = i;
        for (int k = 1; k <= kVoices && pick < 0; ++k) if (! v[(newest + k) % kVoices].sounding()) pick = (newest + k) % kVoices;
        if (pick < 0)                                           // quietest released voice
        {
            float q = 1e9f;
            for (int i = 0; i < kVoices; ++i) if (! v[i].held() && v[i].level() < q) { q = v[i].level(); pick = i; }
        }
        if (pick < 0)                                           // oldest held voice, but keep the lowest note
        {
            int low = 0; uint64_t best = ~0ull;
            for (int i = 1; i < kVoices; ++i) if (v[i].note() < v[low].note()) low = i;
            for (int i = 0; i < kVoices; ++i) if (i != low && stamp[i] < best) { best = stamp[i]; pick = i; }
        }
        v[pick].monoRetrig = false; v[pick].start (c, s); stamp[pick] = ++clock; newest = pick;
    }
    void playMono (const Context& c, NoteStart s)
    {
        const int count = (int) c.p[P::mode] == 2 ? (int) c.p[P::uniCount] : 1;
        for (int i = 0; i < kVoices; ++i)
        {
            if (i >= count) { if (v[i].sounding()) v[i].release(); continue; }
            s.uniIndex = i; s.uniCount = count; v[i].monoRetrig = true; v[i].start (c, s); stamp[i] = ++clock;
        }
        newest = 0;
    }
    void push (const NoteStart& s)
    {
        for (int i = 0; i < depth; ++i) if (stack[i].note == s.note && stack[i].src == s.src) { for (int k = i; k < depth - 1; ++k) stack[k] = stack[k + 1]; --depth; break; }
        if (depth == kStack) { for (int k = 0; k < kStack - 1; ++k) stack[k] = stack[k + 1]; --depth; }
        stack[depth++] = s;
    }
    static constexpr int kStack = 32;
    NoteStart stack[kStack]; int depth = 0; bool pedal = false; float lastPitch = -1;
    uint64_t stamp[kVoices] = {}, clock = 0;
};
}
