// One complete voice: 3 oscillators + sub + noise + ring, three ADSRs, Glide Motion, oscillator modulation, filter, VCA.
#pragma once
#include "EnvelopeGenerator.h"
#include "FilterEngine.h"
#include "GlideMotion.h"
#include "ModulationMatrix.h"
#include "NoiseGenerator.h"
#include "Oscillator.h"

namespace mj
{
struct NoteStart
{
    int note = 60, chan = 0, src = 0;   // chan 0 = global controllers, 2..16 = MPE member. src 0 keys, 1 arp, 2 sequencer
    float vel = .8f;
    float glideFrom = -1;               // start pitch for portamento, < 0 = none
    float glideTime = 0;
    bool legato = false;                // continue the running phrase (mono / slide)
    int uniIndex = 0, uniCount = 1;
};

class SynthVoice
{
public:
    SynthVoice() : rng (1), noise (1) {}
    void init (int i)
    {
        index = i; rng = Rng ((uint32_t) i * 7919u + 17u); noise = NoiseGenerator ((uint32_t) i * 104729u + 3u);
        for (int k = 0; k < 4; ++k) detune[k] = rng.bi();
        cutVar = rng.bi(); timeVar = rng.bi();
    }
    void prepare (double osr) { noise.prepare (osr); }
    void hardReset() { amp.reset(); fenv.reset(); menv.reset(); filter.reset(); pending = false; steal = 1; running = false; keyDown = sustained = false; }

    bool sounding() const { return running || pending; }
    bool held() const { return keyDown || sustained; }
    bool keyIsDown (int note_, int chan_, int src_) const { const auto& s = cur(); return keyDown && s.note == note_ && s.chan == chan_ && s.src == src_; }
    int note() const { return cur().note; }
    int chan() const { return cur().chan; }
    int source() const { return cur().src; }
    float level() const { return amp.value(); }
    float pitchNow() const { return glide; }

    void start (const Context& c, const NoteStart& s)
    {
        const bool other = running && ! s.legato && (s.note != n.note || s.src != n.src);
        keyDown = true; sustained = false; pressure = 0;
        if (other && amp.value() > .001f && ! monoRetrig) { queued = s; if (! pending) steal = 1; pending = true; stealStep = (float) (1.0 / (.003 * c.sr)); }
        else { n = s; begin (c); }
    }
    bool monoRetrig = false;       // mono / unison re-trigger in place instead of fading out first
    void release() { keyDown = false; sustained = false; if (! pending) { amp.release(); fenv.release(); menv.release(); } }
    void keyUp (bool pedal) { if (pedal) { keyDown = false; sustained = true; } else release(); }
    void pedalUp() { if (sustained) release(); }
    void setPressure (float v) { pressure = v; }

    // Global effect destinations use the values of the newest voice.
    const float* modulation() const { return mod; }
    float glidePos (int o) const { return motion[o].pos; }
    float glideSemis (int o) const { return gsemi[o]; }

    void render (const Context& c, int len, F4* out)
    {
        const float* p = c.p; const int os = c.os, N = len * os;
        const double sec = len / c.sr, dq = sec * c.bpm / 60.0;
        const bool vco = p[P::character] < .5f;
        const float driftAmt = p[P::drift] * (vco ? 1.f : .03f);

        // --- envelopes
        setEnv (amp, p, 0, c.sr, driftAmt); setEnv (fenv, p, 1, c.sr, driftAmt); setEnv (menv, p, 2, c.sr, driftAmt);
        float gain[kTick];
        for (int i = 0; i < len; ++i)
        {
            gain[i] = amp.tick(); fenv.tick(); menv.tick();
            if (pending) { steal = std::max (0.f, steal - stealStep); gain[i] *= steal; }
        }
        auto velScale = [&] (int e) { const float s = p[P::env (e, P::eVel)]; return 1 - s + s * n.vel; };
        const float ampVel = velScale (0), fe = fenv.value() * velScale (1), me = menv.value() * velScale (2) * p[P::modEnvAmt];

        // --- Glide Motion, LFOs, matrix
        age += sec;
        for (int o = 0; o < kOscs; ++o) gsemi[o] = motion[o].process (c, o, dq);
        const float bendN = n.chan ? clampf (c.bend[n.chan] + c.bend[0], -1, 1) : c.bend[0];
        const float bendSemi = c.bend[0] * p[P::bendRange] + (n.chan ? c.bend[n.chan] * 48.f : 0.f);
        const float key = (glide - 60) / 12.f;
        float src[kSrcs] = {};
        for (int l = 0; l < 2; ++l)
        {
            const float* q = p + P::lfo (l, 0);
            const double base = q[P::lRetrig] > .5f ? c.lfoPhase[l] - lfoStart[l] : c.lfoPhase[l];
            const float fade = q[P::lFade] > .001f ? std::min (1.f, (float) (age / q[P::lFade])) : 1.f;
            src[SLfo1 + l] = lfoShape ((int) q[P::lWave], base + q[P::lPhase] / 360.0, 11u + (uint32_t) l) * q[P::lAmt] * fade;
        }
        src[SModEnv] = me; src[SFiltEnv] = fe; src[SAmpEnv] = amp.value(); src[SVel] = n.vel;
        src[SAfter] = std::max (pressure, std::max (c.pressure[0], c.pressure[n.chan]));
        src[SWheel] = c.wheel; src[SExpr] = c.expression; src[SKey] = key / 3; src[SRand] = random;
        for (int o = 0; o < kOscs; ++o) src[SGlide1 + o] = gsemi[o] / 12.f;
        src[SBend] = bendN; src[SSlide] = c.slide[n.chan];
        ModulationMatrix::run (p, src, mod);

        // --- pitch
        if (glideLeft > 0) { const double d = std::min (glideLeft, sec); glide += (float) ((n.note - glide) * d / glideLeft); glideLeft -= d; }
        else glide = (float) n.note;
        const float uni = n.uniCount > 1 ? 2.f * (float) n.uniIndex / (float) (n.uniCount - 1) - 1 : 0.f;
        const float root = glide + p[P::transpose] + p[P::tune] * .01f + bendSemi + uni * p[P::uniDetune] * .005f;
        wander (sec);

        float tInc[4], tLev[5], tPw[3];
        for (int o = 0; o < kOscs; ++o)
        {
            const float* q = p + P::osc (o, 0);
            float st = root + q[P::oCoarse] + q[P::oFine] * .01f + driftAmt * (.07f * detune[o] + .06f * walk[o])
                     + gsemi[o] + mod[DPitchAll] + mod[DPitch1 + o];
            float lv = q[P::oLevel] + mod[DLev1 + o], w = q[P::oPw] + .45f * (mod[DPwAll] + mod[DPw1 + o]);
            const int wave = (int) q[P::oWave];
            pwmPh[o] = frac (pwmPh[o] + sec * q[P::oPwmRate]);
            if (wave == Square) w = .5f + .45f * (mod[DPwAll] + mod[DPw1 + o]);
            if (wave == Pwm) w += .45f * q[P::oPwmDepth] * lfoShape (1, pwmPh[o], 0);
            if (q[P::mOn] > .5f)
            {
                modPh[o] += q[P::mSync] > .5f ? dq / divQuarters ((int) q[P::mDiv], c.barQ) : sec * q[P::mRate];
                const float m = lfoShape ((int) q[P::mWave], modPh[o] + q[P::mPhase] / 360.0, 101u + (uint32_t) (index * 7 + o));
                const float a = q[P::mAmt];
                const int d = (int) q[P::mDest];
                if (d == 0) st += m * a * a * 12.f; else if (d == 1) w += .45f * m * a; else lv *= 1 - a * (.5f - .5f * m);
            }
            osc[o].setShape (wave);
            tInc[o] = hzInc (st, c.osr); tLev[o] = clampf (lv, 0, 1.5f); tPw[o] = clampf (w, .02f, .98f);
        }
        {   // sub oscillator: ignores Glide Motion on purpose, so the bottom end stays put
            const float* q = p + P::sub (0);
            const int m = (int) q[P::sMode];
            subPh += sec * q[P::sModRate];
            const float l = lfoShape (0, subPh, 0), a = q[P::sModAmt];
            float st = root;
            if (m == 1) st = 60 + (root - 60) * q[P::sTrack] + q[P::sSemi];
            if (m == 2) st += l * a * a * 12.f;
            st += -12.f * (q[P::sOct] + 1) + q[P::sFine] * .01f + driftAmt * .03f * detune[3] + mod[DSubPitch];
            tInc[3] = hzInc (st, c.osr);
            tLev[3] = clampf (q[P::sLevel] + mod[DSubLev], 0, 1.5f) * (m == 2 ? 1.f : 1 - a * (.5f - .5f * l));
            static constexpr int shapes[] = { Sine, Triangle, Square, Saw };
            subOsc.setShape (shapes[(int) q[P::sWave]]);
        }
        const float subPre = 1 + p[P::sub (P::sDrive)] * 9, subPost = 1.f / (1 + p[P::sub (P::sDrive)] * 1.6f);
        const float tRing = p[P::ring];

        // --- filter
        const float fb = p[P::filt (P::fModAmt)];
        filtPh = frac (filtPh + sec * p[P::filt (P::fModRate)]);
        const float octs = 8.f * p[P::filt (P::fEnv)] * fe + p[P::filt (P::fKey)] * key + 3.f * fb * lfoShape (1, filtPh, 0)
                         + 5.f * mod[DCutoff] + driftAmt * .12f * cutVar;
        const float cutoff = p[P::filt (P::fCutoff)] * std::exp2 (clampf (octs, -12, 12));
        const float hp = p[P::filt (P::fHpf)] + (mod[DHpf] != 0 ? 1500.f * std::max (0.f, mod[DHpf]) : 0.f);
        filter.setTick (c, cutoff, clampf (p[P::filt (P::fRes)] + mod[DReso], 0, 1), hp, clampf (p[P::filt (P::fDrive)] + mod[DDrive], 0, 1), N);
        {
            const float* q = p + P::noise (0);
            noisePh += sec * q[P::nModRate];
            tLev[4] = clampf (q[P::nLevel] + mod[DNoiseLev], 0, 1.5f) * (1 - q[P::nModAmt] * (.5f - .5f * lfoShape (0, noisePh, 0)));
            noise.setTick ((int) q[P::nType], q[P::nColour], q[P::nWidth], q[P::nReso], clampf (cutoff, 20, 16000));
        }

        // --- routing: lanes 0/1 go to the effects, 2/3 around them
        F4 gA[5], gB[5], gD[5];
        const bool hybrid = (int) p[P::filt (P::fMode)] == 2, serial = (int) p[P::filt (P::fRouting)] == 0;
        for (int i = 0; i < 5; ++i)
        {
            const int r = (int) p[i < 3 ? P::osc (i, P::oRoute) : i == 3 ? P::sub (P::sRoute) : P::noise (P::nRoute)];
            const float s = p[i < 3 ? P::osc (i, P::oSend) : i == 3 ? P::sub (P::sSend) : P::noise (P::nSend)];
            float l = 1, rr = 1;
            if (i == 3) { const float pan = p[P::sub (P::sPan)]; l = std::min (1.f, 1 - pan); rr = std::min (1.f, 1 + pan); }
            const F4 lane { { l * s, rr * s, l * (1 - s), rr * (1 - s) } };
            const bool a = hybrid ? (r == RBoth || r == RMoog) : r != RDirect;
            const bool b = hybrid && (r == RJuno || (r == RBoth && ! serial));
            gA[i] = lane * (a ? 1.f : 0.f); gB[i] = lane * (b ? 1.f : 0.f); gD[i] = lane * (r == RDirect ? 1.f : 0.f);
        }

        // --- VCA and pan
        const float pan = clampf ((n.uniCount > 1 ? uni * p[P::uniSpread] : p[P::voicePan] * panPos) + mod[DPan], -1, 1);
        const float level = ampVel * c.expression * clampf (1 + mod[DAmp], 0, 2) / std::sqrt ((float) n.uniCount);
        const float tL = level * std::cos ((pan + 1) * .25f * (float) kPi) * 1.4142f, tR = level * std::sin ((pan + 1) * .25f * (float) kPi) * 1.4142f;

        if (fresh)
        {
            fresh = false;
            for (int i = 0; i < 4; ++i) inc[i] = tInc[i];
            for (int i = 0; i < 3; ++i) width[i] = tPw[i];
            for (int i = 0; i < 5; ++i) lev[i] = tLev[i];
            ringLev = tRing; vL = tL; vR = tR;
        }
        const float k = 1.f / (float) N;
        float di[4], dl[5], dw[3];
        for (int i = 0; i < 4; ++i) di[i] = (tInc[i] - inc[i]) * k;
        for (int i = 0; i < 5; ++i) dl[i] = (tLev[i] - lev[i]) * k;
        for (int i = 0; i < 3; ++i) dw[i] = (tPw[i] - width[i]) * k;
        const float dRing = (tRing - ringLev) * k, dL = (tL - vL) * k, dR = (tR - vR) * k;
        const bool useRing = ringLev > 1e-5f || tRing > 1e-5f, sync = p[P::syncOn] > .5f;
        const bool on0 = lev[0] + tLev[0] > 1e-5f || sync, on1 = lev[1] + tLev[1] > 1e-5f || useRing, on2 = lev[2] + tLev[2] > 1e-5f || useRing;
        const bool on3 = lev[3] + tLev[3] > 1e-5f, on4 = lev[4] + tLev[4] > 1e-5f;
        const float even = vco ? .07f : 0.f, syncAmt = p[P::syncAmt];
        float gPrev = lastGain;

        for (int i = 0, s = 0; i < len; ++i)
        {
            const float dg = (gain[i] - gPrev) / (float) os;
            for (int j = 0; j < os; ++j, ++s)
            {
                float x[5] = {};
                for (int o = 0; o < 4; ++o) inc[o] += di[o];
                for (int o = 0; o < 3; ++o) width[o] += dw[o];
                for (int o = 0; o < 5; ++o) lev[o] += dl[o];
                osc[0].wrapT = -1;
                if (on0) x[0] = osc[0].tick (inc[0], width[0]);
                if (on1) x[1] = osc[1].tick (inc[1], width[1], sync ? osc[0].wrapT : -1.f, syncAmt);
                if (on2) x[2] = osc[2].tick (inc[2], width[2]);
                float rg = 0;
                if (useRing) { ringLev += dRing; rg = x[1] * x[2] * ringLev; }
                for (int o = 0; o < 3; ++o) x[o] = (x[o] + even * (x[o] * x[o] - .333f)) * lev[o];
                if (on3) x[3] = sat (subOsc.tick (inc[3], .5f) * subPre * .8f) * 1.25f * subPost * lev[3];
                x[2] += rg;      // ring modulator shares OSC 3's routing and send
                F4 a = gA[0] * x[0], b = gB[0] * x[0], d = gD[0] * x[0];
                for (int o = 1; o < 4; ++o) { a += gA[o] * x[o]; if (hybrid) b += gB[o] * x[o]; d += gD[o] * x[o]; }
                if (on4)
                {
                    float nl, nr; noise.tick (nl, nr);
                    const F4 ns { { nl * lev[4], nr * lev[4], nl * lev[4], nr * lev[4] } };
                    a += gA[4] * ns; b += gB[4] * ns; d += gD[4] * ns;
                }
                F4 y = filter.tick (a * .4f, b * .4f) + d * .4f;
                gPrev += dg; vL += dL; vR += dR;
                const F4 vca { { gPrev * vL, gPrev * vR, gPrev * vL, gPrev * vR } };
                out[s] += y * vca;
            }
        }
        lastGain = gPrev;
        if (pending && steal <= 0) { amp.reset(); filter.reset(); lastGain = 0; n = queued; begin (c); if (! keyDown && ! sustained) release(); }
        else if (! amp.active()) { running = false; lastGain = 0; }
    }

private:
    const NoteStart& cur() const { return pending ? queued : n; }
    static float hzInc (float semi, double rate) { return clampf ((float) (440.0 * std::exp2 ((semi - 69.0) / 12.0) / rate), 1e-7f, .45f); }
    void setEnv (EnvelopeGenerator& e, const float* p, int i, double sr, float driftAmt)
    {
        const float* q = p + P::env (i, 0);
        const float t = std::exp2 (-q[P::eKey] * (float) (n.note - 60) / 12.f) * (1 + .08f * driftAmt * timeVar);
        e.set (sr, q[P::eA] * t, q[P::eD] * t, q[P::eS], q[P::eR] * t);
    }
    void wander (double sec)
    {
        for (int o = 0; o < 3; ++o)
        {
            if ((walkLeft[o] -= sec) <= 0) { walkTo[o] = rng.bi(); walkLeft[o] = .4 + rng.uni(); }
            walk[o] += (walkTo[o] - walk[o]) * (float) std::min (1.0, sec * 2.5);
        }
    }
    void begin (const Context& c)
    {
        const bool was = running && amp.active();
        const bool legato = n.legato && was;
        pending = false; steal = 1; running = true;
        if (! was)
        {
            const bool vco = c.p[P::character] < .5f;
            for (int o = 0; o < 4; ++o)
            {
                double ph = c.p[o < 3 ? P::osc (o, P::oPhase) : P::sub (P::sPhase)] / 360.0 + n.uniIndex * .381966;
                if (vco && o < 3) ph += .08 * rng.bi() * c.p[P::drift];
                (o < 3 ? osc[o] : subOsc).reset (ph);
            }
            filter.reset(); fresh = true; lastGain = 0;
        }
        if (! legato)
        {
            age = 0; random = rng.bi(); panPos = (index & 1 ? 1.f : -1.f) * (.35f + .65f * rng.uni());
            for (int l = 0; l < 2; ++l) lfoStart[l] = c.lfoPhase[l];
            for (int o = 0; o < 3; ++o) { modPh[o] = 0; pwmPh[o] = .25 * o; }
            subPh = noisePh = filtPh = 0;
        }
        for (int o = 0; o < kOscs; ++o)
            if (! legato || c.p[P::osc (o, P::gRetrig)] > .5f) motion[o].noteOn (c, o);
        EnvelopeGenerator* e[] = { &amp, &fenv, &menv };
        for (int i = 0; i < 3; ++i)
            if (! legato || c.p[P::env (i, P::eRetrig)] < .5f) e[i]->trigger();
        glide = n.glideFrom >= 0 ? n.glideFrom : (float) n.note;
        glideLeft = n.glideFrom >= 0 ? n.glideTime : 0;
    }

    int index = 0; Rng rng; NoteStart n, queued;
    bool running = false, keyDown = false, sustained = false, pending = false, fresh = true;
    float steal = 1, stealStep = 0, pressure = 0, random = 0, panPos = 0, lastGain = 0;
    Oscillator osc[3], subOsc; NoiseGenerator noise; FilterEngine filter;
    EnvelopeGenerator amp, fenv, menv; GlideMotion motion[3];
    float detune[4] = {}, walk[3] = {}, walkTo[3] = {}, cutVar = 0, timeVar = 0; double walkLeft[3] = {};
    float glide = 60; double glideLeft = 0, age = 0, lfoStart[2] = {}, modPh[3] = {}, pwmPh[3] = {}, subPh = 0, noisePh = 0, filtPh = 0;
    float mod[kDests] = {}, gsemi[3] = {};
    float inc[4] = {}, width[3] = {}, lev[5] = {}, ringLev = 0, vL = 0, vR = 0;
};
}
