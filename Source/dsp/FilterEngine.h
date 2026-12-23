// Two zero-delay-feedback 4-pole low-pass filters with different non-linear behaviour, plus a high-pass.
// These are musical models "inspired by" the ladder and the OTA cascade, not circuit simulations.
#pragma once
#include "Common.h"

namespace mj
{
class FourPole
{
public:
    void reset() { for (auto& x : s) x = F4::all (0); }

    // Ladder flavour: the whole loop input saturates (slightly asymmetric), so resonance thins the bass and growls.
    F4 ladder (F4 x, float g, float res)
    {
        const float k = 4.6f * res;
        const F4 u = solve (x * (1.f + .25f * k), g, k);
        F4 y = sat (u + .06f) - .05993f;
        y = pole (0, y); y = sat (y * 1.15f) * .8696f;
        y = pole (1, y); y = pole (2, y);
        return pole (3, y);
    }
    // OTA flavour: high headroom, most of the pass-band level is restored as resonance rises.
    F4 ota (F4 x, float g, float res)
    {
        const float k = 4.3f * res;
        const F4 u = solve (x * (1.f + .6f * k), g, k);
        F4 y = sat (u * .5f) * 2.f;
        y = pole (0, y); y = pole (1, y); y = pole (2, y);
        return pole (3, y);
    }
private:
    F4 solve (F4 x, float g, float k)
    {
        const float d = 1.f / (1.f + g); G = g * d;
        const F4 S = (((s[0] * G + s[1]) * G + s[2]) * G + s[3]) * d;
        return (x - S * k) * (1.f / (1.f + k * G * G * G * G));
    }
    F4 pole (int i, F4 x) { const F4 v = (x - s[i]) * G, y = v + s[i]; s[i] = y + v; return y; }
    F4 s[4] = {}; float G = 0;
};

class FilterEngine
{
public:
    void reset() { moog.reset(); juno.reset(); hz = F4::all (0); hz2 = F4::all (0); first = true; }

    void setTick (const Context& c, float cutoff, float resonance, float hpf, float drive, int samples)
    {
        mode = (int) c.p[P::filt (P::fMode)]; serial = (int) c.p[P::filt (P::fRouting)] == 0;
        const float fc = clampf (cutoff, 16.f, (float) std::min (20000.0, c.osr * .45));
        const float tg = (float) std::tan (kPi * fc / c.osr);
        if (first) { g = tg; res = resonance; bal = c.p[P::filt (P::fBalance)]; pre = 1 + drive * 7; first = false; }
        const float r = 1.f / (float) samples;
        dg = (tg - g) * r; dres = (resonance - res) * r;
        dbal = (c.p[P::filt (P::fBalance)] - bal) * r; dpre = (1 + drive * 7 - pre) * r;
        ha = hpf < 5 ? 0.f : (float) (1.0 - std::exp (-2.0 * kPi * std::min ((double) hpf, c.osr * .4) / c.osr));
    }
    // a/b: what feeds the Moog / Juno path. In the single modes only `a` is used.
    F4 tick (F4 a, F4 b)
    {
        g += dg; res += dres; bal += dbal; pre += dpre;
        const float post = 1.f / (1.f + (pre - 1.f) * .45f);
        a = highpass (hz, a) * pre;
        if (mode == 0) return moog.ladder (a, g, res) * post;
        if (mode == 1) return juno.ota (a, g, res) * post;
        b = highpass (hz2, b) * pre;
        const F4 y = moog.ladder (a, g, res);
        const F4 z = juno.ota (serial ? y + b : b, g, res);
        return (y * (1 - bal) + z * bal) * post;
    }
private:
    F4 highpass (F4& z, F4 x) { if (ha <= 0) return x; z += (x - z) * ha; return x - z; }
    FourPole moog, juno; F4 hz = {}, hz2 = {};
    int mode = 0; bool serial = false, first = true;
    float g = 0, dg = 0, res = 0, dres = 0, bal = 0, dbal = 0, pre = 1, dpre = 0, ha = 0;
};
}
