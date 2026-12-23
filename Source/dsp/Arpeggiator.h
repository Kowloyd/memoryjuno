#pragma once
#include "StepClock.h"
#include "VoiceManager.h"

namespace mj
{
struct HeldKey { int note = 0; float vel = 0; bool down = false; };

// Keys in playing order. With latch, released keys stay until a new chord starts.
struct KeyList
{
    static constexpr int kMax = 32;
    HeldKey k[kMax]; int n = 0;
    int physical() const { int c = 0; for (int i = 0; i < n; ++i) c += k[i].down; return c; }
    void on (int note, float vel, bool latch)
    {
        if (latch && physical() == 0) n = 0;
        remove (note);
        if (n == kMax) { for (int i = 1; i < n; ++i) k[i - 1] = k[i]; --n; }
        k[n++] = { note, vel, true };
    }
    void off (int note, bool latch) { for (int i = 0; i < n; ++i) if (k[i].note == note) { if (latch) k[i].down = false; else remove (note); return; } }
    void dropReleased() { for (int i = 0; i < n;) if (! k[i].down) { for (int j = i; j < n - 1; ++j) k[j] = k[j + 1]; --n; } else ++i; }
    void clear() { n = 0; }
private:
    void remove (int note) { for (int i = 0; i < n; ++i) if (k[i].note == note) { for (int j = i; j < n - 1; ++j) k[j] = k[j + 1]; --n; return; } }
};

class Arpeggiator
{
public:
    KeyList keys;
    int currentStep = -1;

    void reset() { keys.clear(); count = 0; sounding = -1; clock.restart(); }
    void noteOn (const Context& c, int note, float vel, bool playing)
    {
        const bool first = keys.n == 0 || (c.p[P::arp (P::aLatch)] > .5f && keys.physical() == 0);
        keys.on (note, vel, c.p[P::arp (P::aLatch)] > .5f);
        if (first || c.p[P::arp (P::aRetrig)] > .5f) count = first || ! chordWindow (c) ? 0 : count;
        if (first)
        {
            if (! (playing && c.p[P::arp (P::aSync)] > .5f)) clock.restart();
            else if (sounding < 0 && clock.pos - std::floor (clock.pos) < .25 && StepClock::at (clock.next - 1, clock.swing) > clock.pos - .25)
                clock.next -= 1;         // slightly late chord still plays on this step
        }
        sinceKey = 0;
    }
    void noteOff (const Context& c, int note) { keys.off (note, c.p[P::arp (P::aLatch)] > .5f); }

    void service (const Context& c, VoiceManager& vm, bool playing)
    {
        const float* q = c.p + P::arp (0);
        const bool on = q[P::aOn] > .5f, latch = q[P::aLatch] > .5f;
        if (! latch) keys.dropReleased();
        if (clock.update (c, playing, q[P::aSync] > .5f, (int) q[P::aDiv], q[P::aRate], q[P::aSwing])) stop (c, vm);
        if (! on) { stop (c, vm); keys.clear(); while (clock.due()) ++clock.next; currentStep = -1; return; }
        if (sounding >= 0 && (clock.pos >= offAt - 1e-6 || keys.n == 0)) stop (c, vm);
        while (clock.due())
        {
            const int64_t k = clock.next++;
            if (keys.n == 0) { currentStep = -1; continue; }
            stop (c, vm);
            const int len = (int) q[P::aLength];
            if (len > 0 && count >= len) count = 0;
            float vel; const int note = pick (q, vel);
            const float acc = q[P::aAccent];
            vel = count % (len > 0 ? len : 4) == 0 ? vel + (1 - vel) * acc : vel * (1 - .4f * acc);
            currentStep = (int) (count++ % 16);
            if (note < 0 || note > 127) continue;
            NoteStart s; s.note = note; s.vel = vel; s.src = 1;
            vm.noteOn (c, s); sounding = note;
            offAt = StepClock::at (k, clock.swing) + (StepClock::at (k + 1, clock.swing) - StepClock::at (k, clock.swing)) * q[P::aGate];
        }
    }
    int samplesToNext() const { int n = clock.samplesToNext(); return sounding >= 0 ? std::min (n, clock.samplesTo (offAt)) : n; }
    void advance (int n) { clock.advance (n); sinceKey += n; }

private:
    bool chordWindow (const Context& c) const { return sinceKey < (int) (.03 * c.sr); }   // keys of one chord do not restart it
    void stop (const Context& c, VoiceManager& vm) { if (sounding >= 0) { vm.noteOff (c, sounding, 0, 1); sounding = -1; } }
    int pick (const float* q, float& vel)
    {
        HeldKey s[KeyList::kMax]; const int n = keys.n; std::copy (keys.k, keys.k + n, s);
        const int mode = (int) q[P::aMode];
        if (mode != 5) for (int i = 1; i < n; ++i) for (int j = i; j > 0 && s[j].note < s[j - 1].note; --j) std::swap (s[j], s[j - 1]);
        const int total = n * (int) q[P::aOct];
        int i = 0;
        const int cycle = std::max (1, 2 * total - 2);
        switch (mode)
        {
            case 1: i = total - 1 - (int) (count % total); break;
            case 2: i = (int) (count % cycle); if (i >= total) i = cycle - i; break;
            case 3: i = (int) (count % cycle); if (i >= total) i = cycle - i; i = total - 1 - i; break;
            case 4: i = (int) (rng.next() >> 4) % total; if (total > 1 && i == lastRandom) i = (i + 1) % total; lastRandom = i; break;
            default: i = (int) (count % total); break;
        }
        vel = s[i % n].vel;
        return s[i % n].note + 12 * (i / n);
    }
    StepClock clock; Rng rng { 77 };
    int64_t count = 0; int sounding = -1, lastRandom = -1, sinceKey = 0; double offAt = 0;
};
}
