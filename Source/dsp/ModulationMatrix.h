// Eight routes: source x via x amount -> destination.
#pragma once
#include "Common.h"

namespace mj
{
struct ModulationMatrix
{
    static void run (const float* p, const float* src, float* dst)
    {
        for (int i = 0; i < kDests; ++i) dst[i] = 0;
        for (int i = 0; i < kSlots; ++i)
        {
            const int s = (int) p[P::slot (i, P::xSrc)], d = (int) p[P::slot (i, P::xDst)], v = (int) p[P::slot (i, P::xVia)];
            if (s == SOff || d == DOff) continue;
            float a = p[P::slot (i, P::xAmt)];
            if ((d >= DPitchAll && d <= DPitch3) || d == DSubPitch) a = a * std::abs (a) * 24.f;   // fine near zero, +-2 oct at full
            dst[d] += src[s] * a * (v == SOff ? 1.f : src[v]);
        }
    }
};
}
