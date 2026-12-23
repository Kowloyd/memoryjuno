#pragma once
#include "Arpeggiator.h"

namespace mj
{
// 16 steps. Each held key plays the pattern transposed, so chords are sequenced polyphonically.
class StepSequencer
{
public:
    enum State { Play, Rest, Tie, Skip };
    KeyList keys; int root = 60; int currentStep = -1;

    void reset() { keys.clear(); clock.restart(); origin = 0; nSounding = 0; currentStep = -1; root = 60; wasRunning = false; }
    void noteOn (const Context& c, int note, float vel, bool playing)
    {
        const bool first = keys.n == 0;
        keys.on (note, vel, false); root = note;
        if (first && (int) c.p[P::seq (P::qTrig)] == 0)
        {
            const bool grid = playing && c.p[P::seq (P::qSync)] > .5f;
            if (! grid) clock.restart();
            else if (clock.pos - std::floor (clock.pos) < .25 && StepClock::at (clock.next - 1, clock.swing) > clock.pos - .25) clock.next -= 1;
            origin = clock.next;
        }
    }
    void noteOff (int note) { keys.off (note, false); }

    void service (const Context& c, VoiceManager& vm, bool playing)
    {
        const float* q = c.p + P::seq (0);
        const int trig = (int) q[P::qTrig];
        const bool run = q[P::qOn] > .5f && (trig == 0 ? keys.n > 0 : trig == 1 ? playing : true);
        const bool rst = q[P::qReset] > .5f;
        if (q[P::qOn] < .5f) keys.clear();
        const bool grid = playing && q[P::qSync] > .5f;
        if (clock.update (c, playing, q[P::qSync] > .5f, (int) q[P::qDiv], q[P::qRate], q[P::qSwing])) stop (c, vm);
        if (run && ! wasRunning && trig != 0) { if (! grid) clock.restart(); origin = grid ? 0 : clock.next; }
        if (rst && ! wasReset) { if (! grid) clock.restart(); origin = clock.next; }
        wasReset = rst; wasRunning = run;
        if (! run) { stop (c, vm); currentStep = -1; }
        if (nSounding && clock.pos >= offAt - 1e-6) stop (c, vm);
        while (clock.due())
        {
            const int64_t k = clock.next++;
            if (run) fire (c, vm, k);
        }
    }
    int samplesToNext() const { int n = clock.samplesToNext(); return nSounding ? std::min (n, clock.samplesTo (offAt)) : n; }
    void advance (int n) { clock.advance (n); }

private:
    // Which step sounds at a given count. Skipped steps are removed from the pattern.
    static int stepAt (const Context& c, int64_t count)
    {
        int act[kSteps], n = 0;
        const int len = (int) c.p[P::seq (P::qLength)];
        for (int i = 0; i < len; ++i) if ((int) c.p[P::step (i, P::tState)] != Skip) act[n++] = i;
        if (n == 0) return -1;
        const int64_t m = ((count % n) + n) % n;
        switch ((int) c.p[P::seq (P::qDir)])
        {
            case 1: return act[n - 1 - m];
            case 2: { const int64_t cyc = std::max (1, 2 * n - 2); int64_t i = ((count % cyc) + cyc) % cyc; return act[i < n ? i : cyc - i]; }
            case 3: return act[(int) ((hashBi (count, 991) * .5f + .5f) * .99999f * (float) n)];
            default: return act[m];
        }
    }
    void fire (const Context& c, VoiceManager& vm, int64_t k)
    {
        const int i = stepAt (c, k - origin), j = stepAt (c, k - origin + 1);
        currentStep = i;
        if (i < 0) { stop (c, vm); return; }
        const float* t = c.p + P::step (i, 0);
        const int state = (int) t[P::tState];
        const float* u = c.p + P::step (j, 0);
        const bool into = (int) u[P::tState] == Tie || ((int) u[P::tState] == Play && u[P::tSlide] > .5f);
        const double t0 = StepClock::at (k, clock.swing), t1 = StepClock::at (k + 1, clock.swing);
        const double end = into ? t1 + 1.0 : t0 + (t1 - t0) * t[P::tGate];
        if (state == Rest) { stop (c, vm); return; }
        if (state == Tie) { offAt = end; return; }
        const bool slide = t[P::tSlide] > .5f && nSounding > 0;
        int old[8]; const int nOld = nSounding; std::copy (sounding, sounding + nOld, old);
        if (! slide) stop (c, vm);
        const float vel = t[P::tAccent] > .5f ? std::min (1.f, t[P::tVel] + .25f) : t[P::tVel];
        nSounding = 0;
        const int n = keys.n ? std::min (keys.n, 8) : 1;
        for (int h = 0; h < n; ++h)
        {
            NoteStart s; s.note = (keys.n ? keys.k[keys.n - n + h].note : root) + (int) t[P::tPitch]; s.vel = vel; s.src = 2;
            if (s.note < 0 || s.note > 127) continue;
            bool same = false; for (int o = 0; o < nOld && slide; ++o) same |= old[o] == s.note;
            if (slide) s.glideFrom = (float) old[std::min (h, nOld - 1)];
            if (! same) vm.noteOn (c, s, slide);
            sounding[nSounding++] = s.note;
        }
        if (slide) for (int o = 0; o < nOld; ++o) { bool keep = false; for (int h = 0; h < nSounding; ++h) keep |= sounding[h] == old[o]; if (! keep) vm.noteOff (c, old[o], 0, 2); }
        offAt = end;
    }
    void stop (const Context& c, VoiceManager& vm) { for (int i = 0; i < nSounding; ++i) vm.noteOff (c, sounding[i], 0, 2); nSounding = 0; }

    StepClock clock; int64_t origin = 0; int sounding[8] = {}, nSounding = 0; double offAt = 0;
    bool wasRunning = false, wasReset = false;
};
}
