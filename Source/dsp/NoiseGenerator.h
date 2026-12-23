// Stereo noise: white, pink, brown and clocked 1-bit digital, defined in Hz so it sounds alike at any rate.
#pragma once
#include "Common.h"

namespace mj
{
class NoiseGenerator
{
public:
    explicit NoiseGenerator (uint32_t seed = 1) : rng (seed) {}
    void prepare (double rate)
    {
        gain = (float) std::sqrt (rate / 48000.0);
        for (int k = 0; k < 6; ++k)
        {
            const double f = 16.0 * std::pow (4.0, k);
            a[k] = (float) (1.0 - std::exp (-2.0 * kPi * std::min (f, rate * .45) / rate));
            w[k] = (float) (2.2 * std::sqrt (16.0 / f) * 8.0);
        }
        brownA = (float) (1.0 - std::exp (-2.0 * kPi * 30.0 / rate));
        sr = rate;
    }
    // colour: -1 dark ... +1 bright (sets the clock for Digital). reso: band-pass emphasis at the filter cutoff.
    void setTick (int type_, float colour, float width_, float reso_, float cutoff)
    {
        type = type_; width = width_; reso = reso_;
        clock = (float) (1000.0 * std::pow (24.0, (colour + 1) * .5) / sr);
        lp = colour < 0 ? coef (20000.f * std::pow (.012f, -colour)) : 1.f;
        hp = colour > 0 ? coef (20.f * std::pow (250.f, colour)) : 0.f;
        g = (float) std::tan (kPi * std::min ((double) cutoff, sr * .45) / sr);
        const float d = 1.f / (1.f + g * (g + .18f)); a1 = d; a2 = g * d;
    }
    void tick (float& l, float& r)
    {
        float x[2]; raw (x);
        const float mid = .5f * (x[0] + x[1]) * lerp (1.414f, 1.f, width);
        const float side = .5f * (x[0] - x[1]) * width;
        l = shape (0, mid + side); r = shape (1, mid - side);
    }
private:
    float coef (float hz) const { return (float) (1.0 - std::exp (-2.0 * kPi * std::min ((double) hz, sr * .49) / sr)); }
    void raw (float* x)
    {
        if (type == 3)
        {
            for (int c = 0; c < 2; ++c) { clk[c] += clock * (c ? 1.037f : 1.f); if (clk[c] >= 1) { clk[c] -= 1; held[c] = (rng.next() & 0x100) ? .6f : -.6f; } x[c] = held[c]; }
            return;
        }
        for (int c = 0; c < 2; ++c)
        {
            const float n = rng.bi() * gain;
            if (type == 0) x[c] = n * .7f;
            else if (type == 1) { float s = 0; for (int k = 0; k < 6; ++k) { pk[c][k] += a[k] * (n - pk[c][k]); s += pk[c][k] * w[k]; } x[c] = s * .32f; }
            else { br[c] += brownA * (n - br[c]); x[c] = br[c] * 16.f; }
        }
    }
    float shape (int c, float x)
    {
        if (type != 3) { z1[c] += lp * (x - z1[c]); x = z1[c]; z2[c] += hp * (x - z2[c]); x -= z2[c]; }
        if (reso > 0)
        {
            const float v3 = x - ic2[c], v1 = a1 * ic1[c] + a2 * v3, v2 = ic2[c] + g * v1;
            ic1[c] = 2 * v1 - ic1[c]; ic2[c] = 2 * v2 - ic2[c];
            x = x * (1 - .7f * reso) + v1 * reso * .9f;
        }
        return x;
    }
    Rng rng; double sr = 96000; int type = 0;
    float gain = 1, a[6] = {}, w[6] = {}, brownA = 0, clock = .1f, width = 0, reso = 0, lp = 1, hp = 0, g = 0, a1 = 1, a2 = 0;
    float pk[2][6] = {}, br[2] = {}, clk[2] = {}, held[2] = {}, z1[2] = {}, z2[2] = {}, ic1[2] = {}, ic2[2] = {};
};
}
