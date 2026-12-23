// Half-band FIR decimator (47 taps, Kaiser window, > 70 dB stop band) working on four lanes at once.
#pragma once
#include "Common.h"

namespace mj
{
class Decimator
{
public:
    Decimator()
    {
        auto bessel = [] (double x) { double s = 1, t = 1; for (int k = 1; k < 25; ++k) { t *= x / (2 * k); s += t * t; } return s; };
        double sum = .5;
        for (int i = 0; i < kPairs; ++i)
        {
            const double n = 2 * i + 1, win = bessel (7.0 * std::sqrt (1 - (n / 24.0) * (n / 24.0))) / bessel (7.0);
            const double c = std::sin (kPi * n / 2) / (kPi * n) * win; h[i] = (float) c; sum += 2 * c;
        }
        for (auto& c : h) c = (float) (c / sum);
        mid = (float) (.5 / sum);
    }
    void reset() { for (auto& x : z) x = F4::all (0); w = 0; }
    void process (const F4* in, F4* out, int nOut)
    {
        for (int i = 0; i < nOut; ++i)
        {
            push (in[2 * i]); push (in[2 * i + 1]);
            const F4* d = z + w;                     // d[0] oldest ... d[46] newest
            F4 y = d[23] * mid;
            for (int k = 0; k < kPairs; ++k) y += (d[23 - (2 * k + 1)] + d[23 + (2 * k + 1)]) * h[k];
            out[i] = y;
        }
    }
private:
    static constexpr int kPairs = 12, kTaps = 47;
    void push (F4 x) { z[w] = x; z[w + kTaps] = x; w = w + 1 == kTaps ? 0 : w + 1; }
    float h[kPairs] = {}, mid = .5f; F4 z[2 * kTaps] = {}; int w = 0;
};
}
