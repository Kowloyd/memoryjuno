// Shared maths and per-tick context. Standard C++17 only.
#pragma once
#include "../Params.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace mj
{
constexpr double kPi = 3.14159265358979323846;
constexpr int kTick = 16;      // longest control interval, in host samples
constexpr int kMaxOS = 4;

inline float clampf (float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
inline float lerp (float a, float b, float t) { return a + (b - a) * t; }
inline float sat (float x) { x = clampf (x, -3.f, 3.f); const float q = x * x; return x * (27.f + q) / (27.f + 9.f * q); }
inline double frac (double x) { return x - std::floor (x); }

struct Rng
{
    uint32_t s = 0x9E3779B9u;
    explicit Rng (uint32_t seed = 1) : s (seed * 2654435761u + 0x1234567u) { if (! s) s = 1; }
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float bi() { return (float) (int32_t) next() * (1.f / 2147483648.f); }
    float uni() { return (float) (next() >> 8) * (1.f / 16777216.f); }
};
inline float hashBi (int64_t n, uint32_t seed)
{
    uint64_t x = (uint64_t) n * 0x9E3779B97F4A7C15ull + seed * 0xD1B54A32D192ED03ull;
    x ^= x >> 31; x *= 0xBF58476D1CE4E5B9ull; x ^= x >> 29; x *= 0x94D049BB133111EBull; x ^= x >> 32;
    return (float) ((double) (x >> 11) * (2.0 / 9007199254740992.0) - 1.0);
}

// Four audio lanes: 0/1 = L/R into the effects, 2/3 = L/R around the effects.
struct alignas (16) F4
{
    float v[4];
    static F4 all (float x) { return { { x, x, x, x } }; }
};
#define MJ_F4OP(op) \
    inline F4 operator op (F4 a, F4 b) { F4 r; for (int i = 0; i < 4; ++i) r.v[i] = a.v[i] op b.v[i]; return r; } \
    inline F4 operator op (F4 a, float b) { F4 r; for (int i = 0; i < 4; ++i) r.v[i] = a.v[i] op b; return r; }
MJ_F4OP (+) MJ_F4OP (-) MJ_F4OP (*)
#undef MJ_F4OP
inline F4& operator+= (F4& a, F4 b) { a = a + b; return a; }
inline F4 sat (F4 x)
{
    F4 r;
    for (int i = 0; i < 4; ++i)
    {
        float a = x.v[i]; a = a < -3.f ? -3.f : a; a = a > 3.f ? 3.f : a;
        const float q = a * a; r.v[i] = a * (27.f + q) / (27.f + 9.f * q);
    }
    return r;
}

// Everything a voice needs to know about the outside world during one tick.
struct Context
{
    const float* p = nullptr;       // smoothed parameter values
    double sr = 48000, osr = 96000; // host rate, oversampled rate
    int os = 2;
    double bpm = 120, barQ = 4;     // tempo, quarters per bar
    double ppq = 0;                 // position in quarters, bar-aligned
    double lfoPhase[2] = {};        // free-running global LFO phases (cycles)
    float freeGlide[kOscs] = {};    // shared Glide position for the Free trigger
    float phraseGlide[kOscs] = {};  // shared Glide position for Note trigger without Retrigger
    float bend[17] = {}, pressure[17] = {}, slide[17] = {};
    float wheel = 0, expression = 1;
};

// 0 sine, 1 triangle, 2 square, 3 saw, 4 random (sample & hold, repeatable from phase alone)
inline float lfoShape (int shape, double phase, uint32_t seed)
{
    const float x = (float) frac (phase);
    switch (shape)
    {
        case 0: return (float) std::sin (2.0 * kPi * x);
        case 1: return x < .25f ? 4 * x : x < .75f ? 2 - 4 * x : 4 * x - 4;
        case 2: return x < .5f ? 1.f : -1.f;
        case 3: return 2 * x - 1;
        default: return hashBi ((int64_t) std::floor (phase), seed);
    }
}
}
