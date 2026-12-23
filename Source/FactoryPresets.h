// Original factory sounds. Anything not listed is at its default value.
#pragma once
#include "Params.h"
#include <sstream>

namespace mj
{
struct FactoryPreset { const char* name; const char* category; const char* data; };

inline const char* const kCategories[] = { "Classic Analog", "Memorymoog Inspired", "Juno Inspired", "Bass", "Leads", "Pads", "Strings",
                                           "Brass", "Keys", "Experimental", "Sound Design" };
constexpr int kNumCategories = 11;

// Choice values are list positions, times are seconds, levels are 0..1.
inline const FactoryPreset kFactory[] = {
#include "FactoryPresets.inc"
};
constexpr int kNumFactory = (int) (sizeof (kFactory) / sizeof (kFactory[0]));

// Fills out[P::COUNT]. Returns the number of ids that were not recognised (0 in a healthy build, checked by the tests).
inline int applyFactory (const FactoryPreset& f, float* out)
{
    for (int i = 0; i < P::COUNT; ++i) out[i] = params()[(size_t) i].def;
    int bad = 0;
    std::istringstream in (f.data); std::string tok;
    while (in >> tok)
    {
        const auto eq = tok.find ('=');
        const int i = eq == std::string::npos ? -1 : paramIndex (tok.substr (0, eq));
        if (i < 0) { ++bad; continue; }
        std::istringstream num (tok.substr (eq + 1)); num.imbue (std::locale::classic());
        float v = 0; num >> v;
        const auto& d = params()[(size_t) i];
        if (v != d.clamp (v)) ++bad;
        out[i] = d.clamp (v);
    }
    return bad;
}
}
