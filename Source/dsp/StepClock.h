// Sample-accurate step clock used separately by the arpeggiator and the sequencer.
// Position is counted in steps. Odd steps are delayed by swing (100 % = half a step).
#pragma once
#include "Common.h"

namespace mj
{
struct StepClock
{
    double pos = 0, inc = 0; int64_t next = 0; float swing = 0;

    static double at (int64_t k, float sw) { return (double) k + ((k & 1) ? .5 * sw : 0.0); }
    void restart() { pos = 0; next = 0; }

    // Returns true when the transport jumped and sounding notes must be dropped.
    bool update (const Context& c, bool playing, bool sync, int div, float hz, float sw)
    {
        swing = sw;
        const double q = divQuarters (div, c.barQ);
        inc = sync ? c.bpm / 60.0 / c.sr / q : hz / c.sr;
        if (! (sync && playing)) return false;
        const double want = c.ppq / q;
        const bool jump = std::abs (want - pos) > .05;
        pos = want;
        if (jump) { next = (int64_t) std::floor (pos) - 1; while (at (next, swing) < pos - 1e-4) ++next; }
        return jump;
    }
    bool due() const { return pos >= at (next, swing) - 1e-6; }
    int samplesTo (double target) const { const double n = std::ceil ((target - pos) / inc - 1e-6); return n < 1 ? 1 : n > 1e6 ? 1000000 : (int) n; }
    int samplesToNext() const { return samplesTo (at (next, swing)); }
    void advance (int n) { pos += inc * n; }
};
}
