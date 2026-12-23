// Shared stereo effects: chorus -> phaser -> delay -> reverb. All buffers are allocated in prepare().
#pragma once
#include "Common.h"

namespace mj
{
class DelayLine
{
public:
    void prepare (int maxSamples) { int n = 1; while (n < maxSamples + 8) n <<= 1; d.assign ((size_t) n, 0.f); mask = n - 1; w = 0; }
    void clear() { std::fill (d.begin(), d.end(), 0.f); }
    void push (float x) { w = (w + 1) & mask; d[(size_t) w] = x; }
    float at (int n) const { return d[(size_t) ((w - n) & mask)]; }
    float read (float delay) const                      // 4-point Hermite, delay >= 1
    {
        const int i = (int) delay; const float f = delay - (float) i;
        const float a = at (i - 1), b = at (i), c = at (i + 1), e = at (i + 2);
        const float c1 = .5f * (c - a), c2 = a - 2.5f * b + 2 * c - .5f * e, c3 = .5f * (e - a) + 1.5f * (b - c);
        return ((c3 * f + c2) * f + c1) * f + b;
    }
    int size() const { return mask + 1; }
private:
    std::vector<float> d; int mask = 0, w = 0;
};

// Fades an effect in and out so switching never clicks; lets idle effects be skipped.
struct Fade
{
    float g = 0, coef = .001f;
    void prepare (double sr) { coef = (float) (1.0 - std::exp (-1.0 / (.01 * sr))); }
    float tick (bool on) { g += coef * ((on ? 1.f : 0.f) - g); return g; }
    bool idle (bool on) const { return ! on && g < 1e-4f; }
};

class Chorus
{
public:
    void prepare (double rate) { sr = rate; for (auto& l : line) l.prepare ((int) (.02 * sr)); fade.prepare (sr); lpC = (float) (1 - std::exp (-2 * kPi * std::min (9500.0, sr * .4) / sr)); reset(); }
    void reset() { for (auto& l : line) l.clear(); for (auto& z : lp) z = 0; }
    void process (const float* p, const float* m, float* l, float* r, int n)
    {
        const float* q = p + P::cho (0); const bool on = q[P::cOn] > .5f;
        if (fade.idle (on)) { if (! clean) { reset(); clean = true; } return; }
        clean = false;
        const int mode = (int) q[P::cMode];
        const float hz = (mode == 0 ? .513f : mode == 1 ? .863f : 9.75f) * q[P::cRate] * std::exp2 (2 * m[DChoRate]);
        const float dep = clampf (q[P::cDepth] + m[DChoDepth], 0, 1);
        const float centre = 3.5e-3f, swing = (mode == 0 ? 1.7e-3f : mode == 1 ? 1.85e-3f : .22e-3f) * dep;
        const float mix = clampf (q[P::cMix] + m[DChoMix], 0, 1), width = q[P::cWidth];
        for (int i = 0; i < n; ++i)
        {
            ph = frac (ph + hz / sr);
            const float t = lfoShape (1, ph, 0);
            const float in = .5f * (l[i] + r[i]);
            for (int c = 0; c < 2; ++c) { lp[c] += lpC * ((c ? r[i] : l[i]) * .5f + in * .5f - lp[c]); line[c].push (lp[c]); }
            // the two lines move in opposite directions: that is the Juno-style ensemble
            const float a = line[0].read ((float) ((centre + swing * t) * sr)), b = line[1].read ((float) ((centre - swing * t) * sr));
            const float mid = .5f * (a + b), side = .5f * (a - b) * width, g = fade.tick (on);
            const float wet = mix * g * 1.1f, dry = 1 - mix * g * .7f;
            l[i] = l[i] * dry + (mid + side) * wet; r[i] = r[i] * dry + (mid - side) * wet;
        }
    }
private:
    double sr = 48000, ph = 0; DelayLine line[2]; Fade fade; float lp[2] = {}, lpC = 1; bool clean = true;
};

class Phaser
{
public:
    void prepare (double rate) { sr = rate; fade.prepare (sr); reset(); }
    void reset() { for (auto& c : z) for (auto& s : c) s = 0; fb[0] = fb[1] = 0; }
    void process (const Context& ctx, const float* m, float* l, float* r, int n)
    {
        const float* q = ctx.p + P::pha (0); const bool on = q[P::pOn] > .5f;
        if (fade.idle (on)) { if (! clean) { reset(); clean = true; } return; }
        clean = false;
        static constexpr int counts[] = { 4, 6, 8, 12 };
        const int stages = counts[(int) q[P::pStages]];
        const double inc = (q[P::pSync] > .5f ? ctx.bpm / 60.0 / divQuarters ((int) q[P::pDiv], ctx.barQ) : q[P::pRate] * std::exp2 (3 * m[DPhaRate])) / sr;
        const float dep = clampf (q[P::pDepth] + m[DPhaDepth], 0, 1), mix = clampf (q[P::pMix] + m[DPhaMix], 0, 1) * .5f;
        const float feedback = clampf (q[P::pFb] + m[DPhaFb], 0, .95f);
        float a[2], da[2];
        for (int c = 0; c < 2; ++c) { a[c] = coef (ph + c * .5 * q[P::pWidth], dep); da[c] = (coef (ph + inc * n + c * .5 * q[P::pWidth], dep) - a[c]) / (float) n; }
        ph = frac (ph + inc * n);
        for (int i = 0; i < n; ++i)
        {
            const float g = fade.tick (on) * mix;
            for (int c = 0; c < 2; ++c)
            {
                float& io = c ? r[i] : l[i]; a[c] += da[c];
                float x = io + sat (fb[c] * feedback);
                for (int s = 0; s < stages; ++s) { const float y = a[c] * x + z[c][s]; z[c][s] = x - a[c] * y; x = y; }
                fb[c] = x;
                io = io * (1 - g) + x * g;
            }
        }
    }
private:
    float coef (double phase, float dep) const
    {
        const double f = std::min (900.0 * std::exp2 (2.6 * dep * lfoShape (0, phase, 0)), sr * .4);
        const double t = std::tan (kPi * f / sr); return (float) ((t - 1) / (t + 1));
    }
    double sr = 48000, ph = 0; Fade fade; float z[2][12] = {}, fb[2] = {}; bool clean = true;
};

class Delay
{
public:
    void prepare (double rate) { sr = rate; for (auto& l : line) l.prepare ((int) (4.05 * sr)); fade.prepare (sr); slew = (float) (1 - std::exp (-1 / (.12 * sr))); reset(); }
    void reset() { for (auto& l : line) l.clear(); lp[0] = lp[1] = hp[0] = hp[1] = 0; time = -1; }
    void process (const Context& ctx, const float* m, float* l, float* r, int n)
    {
        const float* q = ctx.p + P::dly (0); const bool on = q[P::dOn] > .5f;
        if (fade.idle (on)) { if (! clean) { reset(); clean = true; } return; }
        clean = false;
        double sec = q[P::dSync] > .5f ? divQuarters ((int) q[P::dDiv], ctx.barQ) * 60.0 / ctx.bpm : q[P::dTime];
        while (sec > 4.0) sec *= .5;                 // very long synced times fold down by octaves, staying in the groove
        const float target = (float) (sec * sr); if (time < 0) time = target;
        const float f = q[P::dFilter], fbk = clampf (q[P::dFb] + m[DDlyFb], 0, .97f), mix = clampf (q[P::dMix] + m[DDlyMix], 0, 1);
        const float lc = coef (f < 0 ? 16000 * std::exp2 (5.5f * f) : 16000), hc = coef (f > 0 ? 30 * std::exp2 (6 * f) : 30);
        const bool ping = q[P::dPing] > .5f;
        for (int i = 0; i < n; ++i)
        {
            time += slew * (target - time);
            const float g = fade.tick (on);
            float a = line[0].read (std::max (2.f, time)), b = line[1].read (std::max (2.f, time));
            float w[2] = { a, b };
            for (int c = 0; c < 2; ++c) { lp[c] += lc * (w[c] - lp[c]); hp[c] += hc * (lp[c] - hp[c]); w[c] = sat ((lp[c] - hp[c]) * fbk); }
            if (ping) { line[0].push (.7f * (l[i] + r[i]) * g + w[1]); line[1].push (w[0]); }
            else { line[0].push (l[i] * g + w[0]); line[1].push (r[i] * g + w[1]); }
            l[i] += a * mix * g; r[i] += b * mix * g;
        }
    }
private:
    float coef (float hz) const { return (float) (1 - std::exp (-2 * kPi * std::min ((double) hz, sr * .45) / sr)); }
    double sr = 48000; DelayLine line[2]; Fade fade; float lp[2] = {}, hp[2] = {}, time = -1, slew = .001f; bool clean = true;
};

// 8-line feedback delay network with input diffusion and slow modulation.
class Reverb
{
public:
    void prepare (double rate)
    {
        sr = rate; fade.prepare (sr);
        for (auto& l : line) l.prepare ((int) (.26 * sr));
        for (auto& c : diff) for (auto& l : c) l.prepare ((int) (.03 * sr));
        for (auto& l : pre) l.prepare ((int) (.08 * sr));
        reset();
    }
    void reset()
    {
        for (auto& l : line) l.clear();
        for (auto& c : diff) for (auto& l : c) l.clear();
        for (auto& l : pre) l.clear();
        for (auto& x : lp) x = 0;
        scale = -1; lowcut[0] = lowcut[1] = 0;
    }
    void process (const float* p, const float* m, float* l, float* r, int n)
    {
        const float* q = p + P::rev (0); const bool on = q[P::rOn] > .5f;
        if (fade.idle (on)) { if (! clean) { reset(); clean = true; } return; }
        clean = false;
        static constexpr float base[8] = { 29.7f, 34.3f, 37.9f, 41.3f, 46.7f, 52.1f, 57.7f, 63.1f };       // ms
        static constexpr float dms[2][4] = { { 4.77f, 3.59f, 12.7f, 9.31f }, { 5.03f, 3.83f, 12.1f, 9.67f } };
        const int mode = (int) q[P::rMode];
        const float target = (mode == 0 ? .28f : mode == 1 ? .75f : 1.35f) * (.5f + 1.3f * q[P::rSize]);
        if (scale < 0) scale = target;
        const float df = mode == 0 ? .6f : mode == 1 ? .7f : .75f, preMs = mode == 0 ? 2.f : mode == 1 ? 18.f : 40.f;
        const float damp = (float) (1 - std::exp (-2 * kPi * std::min (18000 * std::pow (.06f, q[P::rDamp]), (float) (sr * .45)) / sr));
        const float modMs = mode == 0 ? .08f : mode == 1 ? .25f : .7f, mix = clampf (q[P::rMix] + m[DRevMix], 0, 1);
        scale += (target - scale) * .02f;
        float len[8], g[8], dl[8];
        for (int k = 0; k < 8; ++k)
        {
            const float ms = base[k] * scale;
            const double t0 = lph + k * .125;
            len[k] = (float) ((ms + modMs * lfoShape (0, t0, 0)) * .001 * sr);
            const float last = lastLen[k] > 0 ? lastLen[k] : len[k];
            dl[k] = (len[k] - last) / (float) n; len[k] = last; lastLen[k] = last + dl[k] * (float) n;
            g[k] = std::pow (.001f, ms * .001f / q[P::rDecay]) * .35355339f;
        }
        lph += n * .17 / sr;
        const float lowC = (float) (1 - std::exp (-2 * kPi * 90 / sr));
        for (int i = 0; i < n; ++i)
        {
            float x[2] = { l[i], r[i] };
            for (int c = 0; c < 2; ++c)
            {
                lowcut[c] += lowC * (x[c] - lowcut[c]);
                pre[c].push (x[c] - lowcut[c]); x[c] = pre[c].at ((int) (preMs * .001 * sr));
                for (int k = 0; k < 4; ++k)
                {
                    const float d = diff[c][k].at ((int) (dms[c][k] * .001 * sr)), v = x[c] - df * d;
                    diff[c][k].push (v); x[c] = d + df * v;
                }
            }
            float s[8];
            for (int k = 0; k < 8; ++k) { len[k] += dl[k]; lp[k] += damp * (line[k].read (len[k]) - lp[k]); s[k] = lp[k]; }
            const float wl = s[0] - s[2] + s[4] - s[6] + .5f * (s[1] - s[5]), wr = s[1] - s[3] + s[5] - s[7] + .5f * (s[2] - s[6]);
            for (int h = 1; h < 8; h <<= 1) for (int k = 0; k < 8; ++k) if (! (k & h)) { const float a = s[k], b = s[k | h]; s[k] = a + b; s[k | h] = a - b; }
            for (int k = 0; k < 8; ++k) line[k].push (s[k] * g[k] + x[k & 1] * (k & 2 ? -.35f : .35f));
            const float w = mix * fade.tick (on);
            l[i] = l[i] * (1 - .5f * w) + wl * w; r[i] = r[i] * (1 - .5f * w) + wr * w;
        }
    }
private:
    double sr = 48000, lph = 0; DelayLine line[8], diff[2][4], pre[2]; Fade fade;
    float lp[8] = {}, lastLen[8] = {}, scale = -1, lowcut[2] = {}; bool clean = true;
};
}
