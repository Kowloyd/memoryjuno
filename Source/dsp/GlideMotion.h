// GLIDE MOTION - the signature module. One instance per oscillator per voice.
// "Rate" is the length of the whole movement: 8 stepped levels over 2 bars of 4/4 = one level per quarter note.
#pragma once
#include "Common.h"

namespace mj
{
class GlideMotion
{
public:
    enum Trigger { Note, Bar, Free };

    // Length of one movement in quarters, whatever the rate mode.
    static double lengthQ (const Context& c, int osc)
    {
        const float* q = c.p + P::osc (osc, 0);
        return q[P::gSync] > .5f ? divQuarters ((int) q[P::gDiv] + kGlideDivFirst, c.barQ)
                                 : std::max (.001, (double) q[P::gTime]) * c.bpm / 60.0;
    }
    // Position 0..1 -> pitch offset in semitones, added on top of normal note tracking.
    static float offset (const float* q, double x)
    {
        double t = std::min (1.0, std::max (0.0, x));
        if (q[P::gStepped] > .5f)
        {
            const int n = std::max (1, (int) (q[P::gSteps] + .5f));
            const int k = std::min (n - 1, (int) std::floor (t * n + 1e-6));
            t = n > 1 ? (double) k / (n - 1) : 1.0;
        }
        constexpr double K = 3.5;
        const int curve = (int) q[P::gCurve];
        if (curve == 1) t = std::expm1 (K * t) / std::expm1 (K);
        else if (curve == 2) t = 1.0 - std::expm1 (K * (1.0 - t)) / std::expm1 (K);
        const float range = std::max (0.f, q[P::gRange] + q[P::gFine] * .01f);
        return (float) t * range * (q[P::gDir] > .5f ? -1.f : 1.f);
    }
    static double advance (double x, double dx, bool loop) { x += dx; return loop ? (x >= 1 ? frac (x) : x) : std::min (1.0, x); }

    void noteOn (const Context& c, int osc)
    {
        const float* q = c.p + P::osc (osc, 0);
        x = q[P::gRetrig] > .5f ? q[P::gStart] : c.phraseGlide[osc];
        // Bar trigger, One Shot: wait for the next bar line (a note on the line starts at once).
        const double bars = c.ppq / c.barQ;
        startBar = std::ceil (bars - 1e-4);
    }
    // Returns the offset for the end of a tick of dq quarters.
    float process (const Context& c, int osc, double dq)
    {
        const float* q = c.p + P::osc (osc, 0);
        if (q[P::gOn] < .5f) { pos = 0; return 0; }
        const bool loop = q[P::gLoop] > .5f;
        const double len = lengthQ (c, osc);
        switch ((int) q[P::gTrig])
        {
            case Note: x = advance (x, dq / len, loop); break;
            case Free: x = c.freeGlide[osc]; break;
            default:
            {
                const double now = c.ppq + dq;
                if (loop) { x = frac (now / len + q[P::gStart]); break; }
                double from = startBar * c.barQ;
                if (now < from) { x = q[P::gStart]; break; }
                if (q[P::gRetrig] > .5f)       // re-arm on every bar line that follows a finished movement
                {
                    const double period = std::max (1.0, std::ceil (len / c.barQ - 1e-6)) * c.barQ;
                    from += std::floor ((now - from) / period) * period;
                }
                x = std::min (1.0, q[P::gStart] + (now - from) / len);
            }
        }
        pos = (float) x;
        return offset (q, x);
    }
    float pos = 0;
private:
    double x = 0, startBar = 0;
};
}
