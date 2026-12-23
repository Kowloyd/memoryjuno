// Top level of the DSP. No allocation, no locks and no system calls after prepare().
#pragma once
#include "Decimator.h"
#include "Effects.h"
#include "StepSequencer.h"
#include <atomic>

namespace mj
{
struct MidiEvent { int sample = 0; uint8_t a = 0, b = 0, c = 0; };   // raw status + data bytes

struct Transport { bool playing = false; double bpm = 120, ppq = 0; int num = 4, den = 4; double barStart = 0; };

class SynthEngine
{
public:
    SynthEngine()
    {
        for (int i = 0; i < P::COUNT; ++i) { target[i] = value[i] = params()[(size_t) i].def; discrete[i] = params()[(size_t) i].kind != Kind::Float; }
        ctx.p = value;
    }
    // The caller writes plain parameter values here before each block.
    float target[P::COUNT];

    void prepare (double sampleRate)
    {
        ctx.sr = sampleRate; quality = -1;
        chorus.prepare (sampleRate); phaser.prepare (sampleRate); delay.prepare (sampleRate); reverb.prepare (sampleRate);
        smooth16 = (float) (1 - std::exp (-kTick / (.008 * sampleRate)));
        setQuality(); reset();
    }
    void reset()
    {
        std::copy (target, target + P::COUNT, value);
        vm.reset(); arp.reset(); seq.reset(); chorus.reset(); phaser.reset(); delay.reset(); reverb.reset();
        for (auto& d : dec) d.reset();
        for (int i = 0; i < 17; ++i) ctx.bend[i] = ctx.pressure[i] = ctx.slide[i] = 0;
        ctx.wheel = 0; ctx.expression = exprTarget = 1; ctx.ppq = 0; lastMode = -1; mpeWas = false;
        for (int o = 0; o < kOscs; ++o) ctx.freeGlide[o] = ctx.phraseGlide[o] = 0;
    }

    void process (float* l, float* r, int n, const MidiEvent* ev, int nEv, const Transport& t)
    {
        setQuality();
        ctx.bpm = clampf ((float) t.bpm, 10, 999);
        ctx.barQ = std::max (1, t.num) * 4.0 / std::max (1, t.den);
        if (t.playing)      // align so that position / bar length counts whole bars
            ctx.ppq = t.ppq - (t.barStart - std::floor (t.barStart / ctx.barQ + 1e-6) * ctx.barQ);
        int e = 0;
        for (int s = 0; s < n;)
        {
            while (e < nEv && ev[e].sample <= s) midi (ev[e++], t.playing);
            arp.service (ctx, vm, t.playing); seq.service (ctx, vm, t.playing);
            int len = std::min ({ kTick, n - s, arp.samplesToNext(), seq.samplesToNext() });
            if (e < nEv) len = std::min (len, ev[e].sample - s);
            tick (l + s, r + s, len);
            s += len;
        }
        while (e < nEv) midi (ev[e++], t.playing);
        float pk = 0; for (int i = 0; i < n; ++i) pk = std::max (pk, std::max (std::abs (l[i]), std::abs (r[i])));
        peak.store (std::max (pk, peak.load (std::memory_order_relaxed) * .9f), std::memory_order_relaxed);
        voices.store (vm.active(), std::memory_order_relaxed);
        arpStep.store (arp.currentStep, std::memory_order_relaxed); seqStep.store (seq.currentStep, std::memory_order_relaxed);
        for (int o = 0; o < kOscs; ++o) glide[o].store (vm.v[vm.newest].sounding() ? vm.v[vm.newest].glidePos (o) : -1.f, std::memory_order_relaxed);
    }

    // Read by the editor for display only.
    std::atomic<float> peak { 0 }, glide[kOscs] = {}; std::atomic<int> voices { 0 }, arpStep { -1 }, seqStep { -1 };
    const SynthVoice& voice (int i) const { return vm.v[i]; }
    int oversampling() const { return ctx.os; }

private:
    void setQuality()
    {
        const int q = (int) target[P::quality];
        if (q == quality) return;
        quality = q;
        int os = 1 << q; if (ctx.sr > 70000) os /= 2; if (ctx.sr > 140000) os /= 2;     // 96 kHz at "2x" already runs that fast
        ctx.os = std::max (1, os); ctx.osr = ctx.sr * ctx.os;
        vm.prepare (ctx.osr); for (auto& d : dec) d.reset();
    }
    bool memberChannel (int ch) const { return value[P::mpe] > .5f && ch > 1; }

    void midi (const MidiEvent& m, bool playing)
    {
        const int type = m.a & 0xF0, ch = (m.a & 0x0F) + 1, slotCh = memberChannel (ch) ? ch : 0;
        switch (type)
        {
            case 0x90: if (m.c > 0) { noteOn (m.b, m.c / 127.f, slotCh, playing); break; } [[fallthrough]];
            case 0x80:
                arp.noteOff (ctx, m.b); seq.noteOff (m.b); vm.noteOff (ctx, m.b, slotCh, 0);
                break;
            case 0xA0: vm.polyPressure (m.b, m.c / 127.f); break;
            case 0xD0: ctx.pressure[slotCh] = m.b / 127.f; break;
            case 0xE0: { const int v = (m.b | (m.c << 7)) - 8192; ctx.bend[slotCh] = v < 0 ? v / 8192.f : v / 8191.f; break; }
            case 0xB0:
                if (m.b == 1) ctx.wheel = m.c / 127.f;
                else if (m.b == 11) exprTarget = m.c / 127.f;
                else if (m.b == 64) vm.setPedal (m.c >= 64);
                else if (m.b == 74) ctx.slide[slotCh] = m.c / 127.f;
                else if (m.b == 120) { vm.reset(); arp.reset(); seq.reset(); }
                else if (m.b == 121) { ctx.wheel = 0; exprTarget = 1; for (auto& b : ctx.bend) b = 0; for (auto& b : ctx.pressure) b = 0; vm.setPedal (false); }
                else if (m.b == 123) { vm.setPedal (false); vm.releaseAll(); arp.keys.clear(); seq.keys.clear(); }
                break;
            default: break;
        }
    }
    void noteOn (int note, float vel, int ch, bool playing)
    {
        const bool a = value[P::arp (P::aOn)] > .5f, q = value[P::seq (P::qOn)] > .5f;
        if (a) arp.noteOn (ctx, note, vel, playing);
        if (q) seq.noteOn (ctx, note, vel, playing);
        if (! vm.anyHeld())          // a new phrase restarts the shared Glide positions
            for (int o = 0; o < kOscs; ++o)
            {
                const float* g = value + P::osc (o, 0);
                ctx.phraseGlide[o] = g[P::gStart];
                if (g[P::gRetrig] > .5f && g[P::gLoop] < .5f && ctx.freeGlide[o] >= 1) ctx.freeGlide[o] = g[P::gStart];
            }
        if (a || q) return;
        NoteStart s; s.note = note; s.vel = vel; s.chan = ch;
        vm.noteOn (ctx, s);
    }
    void smoothParams (int len)
    {
        const float a = len == kTick ? smooth16 : 1 - std::pow (1 - smooth16, (float) len / kTick);
        for (int i = 0; i < P::COUNT; ++i)
        {
            const float d = target[i] - value[i];
            value[i] = discrete[i] || std::abs (d) < 1e-6f ? target[i] : value[i] + a * d;
        }
    }
    void tick (float* l, float* r, int len)
    {
        smoothParams (len);
        ctx.expression += (exprTarget - ctx.expression) * std::min (1.f, smooth16 * (float) len / kTick);
        const bool mpe = value[P::mpe] > .5f;
        if ((int) value[P::mode] != lastMode || mpe != mpeWas) { if (lastMode >= 0) vm.releaseAll(); lastMode = (int) value[P::mode]; mpeWas = mpe; }

        const int N = len * ctx.os;
        F4 bus[kTick * kMaxOS]; for (int i = 0; i < N; ++i) bus[i] = F4::all (0);
        for (auto& v : vm.v) if (v.sounding()) v.render (ctx, len, bus);
        if (ctx.os == 4) { dec[0].process (bus, bus, len * 2); dec[1].process (bus, bus, len); }
        else if (ctx.os == 2) dec[1].process (bus, bus, len);

        const float* m = vm.v[vm.newest].modulation();
        float dl[kTick], dr[kTick];
        for (int i = 0; i < len; ++i) { l[i] = bus[i].v[0]; r[i] = bus[i].v[1]; dl[i] = bus[i].v[2]; dr[i] = bus[i].v[3]; }
        chorus.process (value, m, l, r, len); phaser.process (ctx, m, l, r, len);
        delay.process (ctx, m, l, r, len); reverb.process (value, m, l, r, len);

        const float gain = value[P::volume] <= -59.9f ? 0.f : std::pow (10.f, value[P::volume] * .05f) * .9f;
        const float dg = (gain - master) / (float) len;
        for (int i = 0; i < len; ++i) { master += dg; l[i] = knee ((l[i] + dl[i]) * master); r[i] = knee ((r[i] + dr[i]) * master); }

        // clocks for the next tick
        const double sec = len / ctx.sr, dq = sec * ctx.bpm / 60;
        for (int k = 0; k < 2; ++k)
        {
            const float* q = value + P::lfo (k, 0);
            ctx.lfoPhase[k] += (q[P::lSync] > .5f ? dq / divQuarters ((int) q[P::lDiv], ctx.barQ) : sec * q[P::lRate]) * std::exp2 (3 * m[DLfo1Rate + k]);
        }
        for (int o = 0; o < kOscs; ++o)
        {
            const float* g = value + P::osc (o, 0);
            const double dx = dq / GlideMotion::lengthQ (ctx, o); const bool loop = g[P::gLoop] > .5f;
            if (g[P::gOn] < .5f) { ctx.freeGlide[o] = g[P::gStart]; continue; }
            ctx.freeGlide[o] = (float) GlideMotion::advance (ctx.freeGlide[o], dx, loop);
            ctx.phraseGlide[o] = (float) GlideMotion::advance (ctx.phraseGlide[o], dx, loop);
        }
        ctx.ppq += dq; arp.advance (len); seq.advance (len);
    }
    // Transparent up to about -1.5 dBFS, then rounds off: a safety net, not a colour.
    static float knee (float x)
    {
        const float a = std::abs (x); if (a <= .84f) return x;
        const float y = .84f + .15f * std::tanh ((a - .84f) / .15f); return x < 0 ? -y : y;
    }

    float value[P::COUNT]; bool discrete[P::COUNT];
    Context ctx; VoiceManager vm; Arpeggiator arp; StepSequencer seq;
    Chorus chorus; Phaser phaser; Delay delay; Reverb reverb; Decimator dec[2];
    float smooth16 = .05f, exprTarget = 1, master = 0; int quality = -1, lastMode = -1; bool mpeWas = false;
};
}
