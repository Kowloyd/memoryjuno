// Band-limited oscillator. Steps and corners are corrected with 4-point (cubic B-spline)
// BLEP / BLAMP residuals, so sync resets, PWM and every waveform share one mechanism.
#pragma once
#include "Common.h"

namespace mj
{
class Oscillator
{
public:
    void reset (double phase) { ph = frac (phase); b[0] = b[1] = b[2] = b[3] = 0; up = ph < .5; }

    // Phase is kept when the shape changes, only the edge state is refreshed.
    void setShape (int w) { if (w != wave) { wave = w; up = isPulse() ? ph < pw : ph < .5; } }

    // syncT: time in samples since the master wrapped (0..1), or < 0 when it did not.
    float tick (float increment, float width, float syncT = -1.f, float syncAmount = 0.f)
    {
        b[0] = b[1]; b[1] = b[2]; b[2] = b[3]; b[3] = 0;
        inc = increment; pw = width; wrapT = -1.f;
        if (syncT >= 0.f)
        {
            run (1.f - syncT, syncT);
            const float v0 = value(), s0 = slope();
            ph *= 1.0 - (double) syncAmount;
            up = isPulse() ? ph < pw : ph < .5;
            step (value() - v0, syncT); corner (slope() - s0, syncT);
            run (syncT, 0.f);
        }
        else run (1.f, 0.f);
        b[2] += value();
        return b[0];
    }
    float wrapT = -1.f;

private:
    bool isPulse() const { return wave == Square || wave == Pulse || wave == Pwm; }
    float value() const
    {
        switch (wave)
        {
            case Saw:      return (float) (2.0 * ph - 1.0);
            case Triangle: return (float) (up ? 4.0 * ph - 1.0 : 3.0 - 4.0 * ph);
            case Sine:     return (float) std::sin (2.0 * kPi * ph);
            default:       return (up ? 1.f : -1.f) - (2.f * pw - 1.f);   // DC removed for any width
        }
    }
    float slope() const
    {
        switch (wave)
        {
            case Saw:      return 2.f * inc;
            case Triangle: return up ? 4.f * inc : -4.f * inc;
            case Sine:     return (float) (2.0 * kPi * std::cos (2.0 * kPi * ph)) * inc;
            default:       return 0.f;
        }
    }
    void run (float len, float tEnd)
    {
        double end = ph + (double) inc * len;
        for (int guard = 0; guard < 8; ++guard)
        {
            double next = 1.0;
            if (isPulse() && up) next = std::max (ph, (double) pw);
            else if (wave == Triangle && up) next = .5;
            if (next > end || (next >= 1.0 && end < 1.0)) break;
            const float t = clampf (tEnd + (inc > 0 ? (float) ((end - next) / inc) : 0.f), 0.f, 1.f);
            if (next < 1.0)
            {
                up = false; ph = next;
                if (isPulse()) step (-2.f, t); else corner (-8.f * inc, t);
            }
            else
            {
                if (wave == Saw) step (-2.f, t);
                else if (wave == Triangle) corner (8.f * inc, t);
                else if (isPulse() && ! up) step (2.f, t);
                up = true; ph = 0; end -= 1.0; wrapT = t;
            }
        }
        ph = end;
    }
    static float s2 (float x) { return 1.f / 24 + x * (1.f + x * (1.5f + x * (1.f - .75f * x))) / 6; }
    static float r2 (float x) { return 1.f / 120 + x / 24 + x * x * (.5f + x * (.5f + x * (.25f - .15f * x))) / 6; }
    void step (float h, float t)
    {
        const float u = 1 - t, t4 = t * t * t * t, u4 = u * u * u * u;
        b[0] += h * t4 / 24; b[1] += h * s2 (t); b[2] -= h * s2 (u); b[3] -= h * u4 / 24;
    }
    void corner (float d, float t)
    {
        const float u = 1 - t, t4 = t * t * t * t, u4 = u * u * u * u;
        b[0] += d * t4 * t / 120; b[1] += d * r2 (t); b[2] += d * r2 (u); b[3] += d * u4 * u / 120;
    }
    double ph = 0; float inc = 0, pw = .5f; int wave = Saw; bool up = true;
    float b[4] = {};
};
}
