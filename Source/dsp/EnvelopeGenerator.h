// Exponential ADSR. Attack = time from 0 to full level. Decay / Release = time to fall by 60 dB of the distance.
#pragma once
#include "Common.h"

namespace mj
{
class EnvelopeGenerator
{
public:
    void set (double sr, float a, float d, float s, float r)
    {
        if (a != pa || sr != psr) aC = 1.f - (float) std::exp (-std::log (kOver / (kOver - 1.0)) / std::max (1.0, a * sr));
        if (d != pd || sr != psr) dC = 1.f - (float) std::exp (-6.907755 / std::max (1.0, d * sr));
        if (r != pr || sr != psr) rC = 1.f - (float) std::exp (-6.907755 / std::max (1.0, r * sr));
        pa = a; pd = d; pr = r; psr = sr; sus = s;
    }
    void trigger() { stage = Attack; }          // continues from the current level: no click
    void release() { if (stage != Idle) stage = Release; }
    void reset() { stage = Idle; y = 0; }
    bool active() const { return stage != Idle; }
    float value() const { return y; }
    float tick()
    {
        switch (stage)
        {
            case Attack: y += aC * ((float) kOver - y); if (y >= .9999f) { y = 1; stage = Decay; } break;
            case Decay: y += dC * (sus - y); break;
            case Release: y += rC * (0.f - y); if (y < 1e-5f) { y = 0; stage = Idle; } break;
            default: break;
        }
        return y;
    }
private:
    enum Stage { Idle, Attack, Decay, Release };
    static constexpr double kOver = 1.25;
    Stage stage = Idle; float y = 0, aC = 1, dC = 1, rC = 1, sus = 1, pa = -1, pd = -1, pr = -1; double psr = 0;
};
}
