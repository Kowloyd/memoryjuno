// MEMORY JUNO - parameter table. No JUCE dependency: engine, tests, presets and plugin share it.
// String IDs are permanent: never rename them, or saved projects will lose values.
#pragma once
#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

namespace mj
{
constexpr int kVoices = 8, kOscs = 3, kSlots = 8, kSteps = 16;

namespace P
{
enum Global { volume, tune, transpose, mode, uniCount, uniDetune, uniSpread, portaTime, portaMode,
              bendRange, mpe, quality, character, drift, syncOn, syncAmt, ring, voicePan, modEnvAmt, kGlobalN };
enum OscP { oWave, oLevel, oCoarse, oFine, oPw, oPwmDepth, oPwmRate, oPhase, oRoute, oSend,
            mOn, mAmt, mRate, mWave, mPhase, mSync, mDiv, mDest,
            gOn, gDir, gSync, gDiv, gTime, gSteps, gRange, gFine, gCurve, gTrig, gRetrig, gStepped, gLoop, gStart, kOscN };
enum SubP { sWave, sLevel, sOct, sMode, sFine, sPhase, sPan, sRoute, sSend, sDrive, sModAmt, sModRate, sSemi, sTrack, kSubN };
enum NoiseP { nType, nLevel, nColour, nWidth, nRoute, nSend, nReso, nModAmt, nModRate, kNoiseN };
enum FiltP { fMode, fRouting, fBalance, fCutoff, fRes, fHpf, fEnv, fKey, fDrive, fModAmt, fModRate, kFiltN };
enum EnvP { eA, eD, eS, eR, eVel, eKey, eRetrig, kEnvN };
enum LfoP { lWave, lRate, lAmt, lPhase, lFade, lSync, lDiv, lRetrig, kLfoN };
enum SlotP { xSrc, xVia, xDst, xAmt, kSlotN };
enum ChoP { cOn, cMode, cRate, cDepth, cWidth, cMix, kChoN };
enum PhaP { pOn, pRate, pDepth, pFb, pStages, pWidth, pMix, pSync, pDiv, kPhaN };
enum DlyP { dOn, dTime, dSync, dDiv, dFb, dPing, dFilter, dMix, kDlyN };
enum RevP { rOn, rMode, rSize, rDecay, rDamp, rMix, kRevN };
enum ArpP { aOn, aMode, aSync, aDiv, aRate, aOct, aGate, aSwing, aLatch, aRetrig, aAccent, aLength, kArpN };
enum SeqP { qOn, qTrig, qSync, qDiv, qRate, qLength, qDir, qSwing, qReset, kSeqN };
enum StepP { tState, tPitch, tGate, tVel, tAccent, tSlide, kStepN };

constexpr int osc   (int i, int k) { return kGlobalN + i * kOscN + k; }
constexpr int sub   (int k)        { return osc (kOscs, 0) + k; }
constexpr int noise (int k)        { return sub (kSubN) + k; }
constexpr int filt  (int k)        { return noise (kNoiseN) + k; }
constexpr int env   (int i, int k) { return filt (kFiltN) + i * kEnvN + k; }   // 0 amp, 1 filter, 2 mod
constexpr int lfo   (int i, int k) { return env (3, 0) + i * kLfoN + k; }
constexpr int slot  (int i, int k) { return lfo (2, 0) + i * kSlotN + k; }
constexpr int cho   (int k)        { return slot (kSlots, 0) + k; }
constexpr int pha   (int k)        { return cho (kChoN) + k; }
constexpr int dly   (int k)        { return pha (kPhaN) + k; }
constexpr int rev   (int k)        { return dly (kDlyN) + k; }
constexpr int arp   (int k)        { return rev (kRevN) + k; }
constexpr int seq   (int k)        { return arp (kArpN) + k; }
constexpr int step  (int i, int k) { return seq (kSeqN) + i * kStepN + k; }
constexpr int COUNT = step (kSteps, 0);
}

enum Wave { Saw, Square, Triangle, Pulse, Pwm, Sine };
enum Route { RBoth, RMoog, RJuno, RDirect };
enum Dest { DOff, DPitchAll, DPitch1, DPitch2, DPitch3, DPwAll, DPw1, DPw2, DPw3, DLev1, DLev2, DLev3,
            DSubLev, DNoiseLev, DSubPitch, DCutoff, DReso, DHpf, DDrive, DAmp, DPan, DLfo1Rate, DLfo2Rate,
            DChoRate, DChoDepth, DChoMix, DPhaRate, DPhaDepth, DPhaFb, DPhaMix, DDlyFb, DDlyMix, DRevMix, kDests };
enum Src { SOff, SLfo1, SLfo2, SModEnv, SFiltEnv, SAmpEnv, SVel, SAfter, SWheel, SExpr, SKey, SRand,
           SGlide1, SGlide2, SGlide3, SBend, SSlide, kSrcs };

enum class Kind { Float, Int, Choice, Toggle };

struct ParamDef
{
    std::string id, name, label;      // label = short caption for the panel
    Kind kind = Kind::Float;
    float min = 0, max = 1, def = 0, mid = 0;  // mid != 0 -> skewed so that knob centre = mid
    std::string unit;
    std::vector<std::string> choices;
    float clamp (float v) const { return v < min ? min : v > max ? max : v; }
};

// Shared note-length table. quarters < 0 means "bars" and depends on the time signature.
struct Division { const char* name; double quarters; };
inline constexpr Division kDivs[] = {
    {"1/32", .125}, {"1/16T", 1.0/6}, {"1/16", .25}, {"1/16D", .375}, {"1/8T", 1.0/3}, {"1/8", .5}, {"1/8D", .75},
    {"1/4T", 2.0/3}, {"1/4", 1}, {"1/4D", 1.5}, {"1/2T", 4.0/3}, {"1/2", 2}, {"1/2D", 3}, {"1 Bar", -1}, {"2 Bars", -2}, {"4 Bars", -4} };
constexpr int kNumDivs = 16;
constexpr int kGlideDivFirst = 1, kGlideDivCount = 14;   // Glide Motion: 1/16T ... 2 Bars
enum { Div16 = 2, Div8 = 5, Div4 = 8, Div2 = 11, Div1Bar = 13, Div2Bar = 14 };

inline double divQuarters (int i, double barQuarters)
{
    const double q = kDivs[i < 0 ? 0 : i >= kNumDivs ? kNumDivs - 1 : i].quarters;
    return q < 0 ? -q * barQuarters : q;
}

inline std::vector<ParamDef> buildParams()
{
    using namespace P;
    std::vector<ParamDef> t ((size_t) COUNT);
    using S = std::string;
    using L = std::vector<S>;
    auto F = [&] (int i, S id, S name, S lab, float lo, float hi, float d, float mid = 0, S u = "")
             { t[(size_t) i] = { id, name, lab, Kind::Float, lo, hi, d, mid, u, {} }; };
    auto I = [&] (int i, S id, S name, S lab, int lo, int hi, int d, S u = "")
             { t[(size_t) i] = { id, name, lab, Kind::Int, (float) lo, (float) hi, (float) d, 0, u, {} }; };
    auto C = [&] (int i, S id, S name, S lab, L c, int d)
             { t[(size_t) i] = { id, name, lab, Kind::Choice, 0, (float) c.size() - 1, (float) d, 0, "", c }; };
    auto B = [&] (int i, S id, S name, S lab, bool d)
             { t[(size_t) i] = { id, name, lab, Kind::Toggle, 0, 1, d ? 1.f : 0.f, 0, "", {} }; };

    L divs, gdivs;
    for (int i = 0; i < kNumDivs; ++i) divs.push_back (kDivs[i].name);
    for (int i = 0; i < kGlideDivCount; ++i) gdivs.push_back (kDivs[kGlideDivFirst + i].name);
    const L routes { "Both", "Moog", "Juno", "Direct" };

    F (volume, "volume", "Volume", "VOLUME", -60, 6, -6, -12, "dB");
    F (tune, "tune", "Master Tune", "TUNE", -100, 100, 0, 0, "ct");
    I (transpose, "transpose", "Transpose", "TRANSPOSE", -24, 24, 0, "st");
    C (mode, "mode", "Voice Mode", "MODE", { "Poly", "Mono", "Unison" }, 0);
    I (uniCount, "uni_count", "Unison Voices", "UNI VOICES", 2, 8, 4);
    F (uniDetune, "uni_detune", "Unison Detune", "UNI DETUNE", 0, 60, 14, 0, "ct");
    F (uniSpread, "uni_spread", "Unison Spread", "UNI SPREAD", 0, 1, .6f, 0, "%");
    F (portaTime, "porta_time", "Portamento Time", "PORTA", 0, 3, .08f, .3f, "s");
    C (portaMode, "porta_mode", "Portamento Mode", "PORTA MODE", { "Off", "Always", "Legato" }, 0);
    I (bendRange, "bend_range", "Pitch Bend Range", "BEND", 0, 24, 2, "st");
    B (mpe, "mpe", "MPE", "MPE", false);
    C (quality, "quality", "Oversampling", "OVERSAMPLING", { "1x", "2x", "4x" }, 1);
    C (character, "character", "Oscillator Character", "CHARACTER", { "VCO", "DCO" }, 0);
    F (drift, "drift", "Oscillator Drift", "DRIFT", 0, 1, .35f, 0, "%");
    B (syncOn, "sync", "OSC 2 Sync to OSC 1", "SYNC 1>2", false);
    F (syncAmt, "sync_amt", "Sync Intensity", "SYNC AMT", 0, 1, 1, 0, "%");
    F (ring, "ring", "Ring Mod Level (2x3)", "RING 2x3", 0, 1, 0, 0, "%");
    F (voicePan, "voice_pan", "Voice Pan Spread", "VOICE PAN", 0, 1, .2f, 0, "%");
    F (modEnvAmt, "modenv_amt", "Mod Envelope Amount", "AMOUNT", -1, 1, 1, 0, "%");

    for (int i = 0; i < kOscs; ++i)
    {
        const S n = std::to_string (i + 1), p = "o" + n + "_", N = "OSC " + n + " ", G = "Glide " + n + " ", M = "Osc Mod " + n + " ";
        L waves { "Saw", "Square", "Triangle", "Pulse", "PWM" };
        if (i == 2) waves.push_back ("Sine");
        C (osc (i, oWave), p + "wave", N + "Wave", "WAVE", waves, 0);
        F (osc (i, oLevel), p + "level", N + "Level", "LEVEL", 0, 1, i == 0 ? .8f : i == 1 ? .6f : 0.f, 0, "%");
        I (osc (i, oCoarse), p + "coarse", N + "Coarse", "COARSE", -12, 12, 0, "st");
        F (osc (i, oFine), p + "fine", N + "Fine", "FINE", -100, 100, i == 1 ? 6.f : 0.f, 0, "ct");
        F (osc (i, oPw), p + "pw", N + "Pulse Width", "WIDTH", .03f, .97f, .5f, 0, "%");
        F (osc (i, oPwmDepth), p + "pwm_depth", N + "PWM Depth", "PWM", 0, 1, .6f, 0, "%");
        F (osc (i, oPwmRate), p + "pwm_rate", N + "PWM Rate", "PWM RATE", .05f, 20, .6f, 1.5f, "Hz");
        F (osc (i, oPhase), p + "phase", N + "Start Phase", "PHASE", 0, 360, 0, 0, "deg");
        C (osc (i, oRoute), p + "route", N + "Filter Route", "ROUTE", routes, 0);
        F (osc (i, oSend), p + "send", N + "FX Send", "FX SEND", 0, 1, 1, 0, "%");

        B (osc (i, mOn), p + "mod_on", M + "On", "ON", false);
        F (osc (i, mAmt), p + "mod_amt", M + "Amount", "AMOUNT", 0, 1, .15f, 0, "%");
        F (osc (i, mRate), p + "mod_rate", M + "Rate", "RATE", .02f, 40, 4, 3, "Hz");
        C (osc (i, mWave), p + "mod_wave", M + "Wave", "SHAPE", { "Sine", "Triangle", "Square", "Random" }, 0);
        F (osc (i, mPhase), p + "mod_phase", M + "Phase", "PHASE", 0, 360, 0, 0, "deg");
        B (osc (i, mSync), p + "mod_sync", M + "Tempo Sync", "SYNC", false);
        C (osc (i, mDiv), p + "mod_div", M + "Division", "DIVISION", divs, Div4);
        C (osc (i, mDest), p + "mod_dest", M + "Destination", "TARGET", { "Pitch", "Pulse Width", "Level" }, 0);

        B (osc (i, gOn), p + "gl_on", G + "On", "ON", false);
        C (osc (i, gDir), p + "gl_dir", G + "Direction", "DIRECTION", { "Up", "Down" }, i == 2 ? 1 : 0);
        C (osc (i, gSync), p + "gl_sync", G + "Rate Mode", "RATE MODE", { "Free", "Tempo" }, 1);
        C (osc (i, gDiv), p + "gl_div", G + "Rate", "RATE", gdivs, Div1Bar - kGlideDivFirst);
        F (osc (i, gTime), p + "gl_time", G + "Free Time", "FREE TIME", .02f, 20, 1, 1.5f, "s");
        I (osc (i, gSteps), p + "gl_steps", G + "Steps", "STEPS", 1, 12, 8);
        I (osc (i, gRange), p + "gl_range", G + "Range", "RANGE", 0, 12, 12, "st");
        F (osc (i, gFine), p + "gl_fine", G + "Range Fine", "RANGE FINE", -100, 100, 0, 0, "ct");
        C (osc (i, gCurve), p + "gl_curve", G + "Curve", "CURVE", { "Linear", "Exponential", "Logarithmic" }, 0);
        C (osc (i, gTrig), p + "gl_trig", G + "Trigger", "TRIGGER", { "Note", "Bar", "Free" }, 0);
        B (osc (i, gRetrig), p + "gl_retrig", G + "Retrigger", "RETRIG", true);
        C (osc (i, gStepped), p + "gl_stepped", G + "Motion", "MOTION", { "Smooth", "Stepped" }, 0);
        C (osc (i, gLoop), p + "gl_loop", G + "Play", "PLAY", { "One Shot", "Loop" }, 0);
        F (osc (i, gStart), p + "gl_start", G + "Start Position", "START", 0, 1, 0, 0, "%");
    }

    C (sub (sWave), "sub_wave", "Sub Wave", "WAVE", { "Sine", "Triangle", "Square", "Sawtooth" }, 2);
    F (sub (sLevel), "sub_level", "Sub Level", "SUB", 0, 1, .3f, 0, "%");
    C (sub (sOct), "sub_oct", "Sub Octave", "OCTAVE", { "-1", "-2", "-3" }, 0);
    C (sub (sMode), "sub_mode", "Sub Mode", "MODE", { "Classic", "Independent", "Modulated" }, 0);
    F (sub (sFine), "sub_fine", "Sub Fine", "FINE", -100, 100, 0, 0, "ct");
    F (sub (sPhase), "sub_phase", "Sub Phase", "PHASE", 0, 360, 0, 0, "deg");
    F (sub (sPan), "sub_pan", "Sub Pan", "PAN", -1, 1, 0, 0, "%");
    C (sub (sRoute), "sub_route", "Sub Filter Route", "ROUTE", routes, 0);
    F (sub (sSend), "sub_send", "Sub FX Send", "FX SEND", 0, 1, 1, 0, "%");
    F (sub (sDrive), "sub_drive", "Sub Drive", "DRIVE", 0, 1, 0, 0, "%");
    F (sub (sModAmt), "sub_mod_amt", "Sub Mod Amount", "MOD AMT", 0, 1, 0, 0, "%");
    F (sub (sModRate), "sub_mod_rate", "Sub Mod Rate", "MOD RATE", .02f, 20, .5f, 1.5f, "Hz");
    F (sub (sSemi), "sub_semi", "Sub Independent Pitch", "PITCH", -24, 24, 0, 0, "st");
    F (sub (sTrack), "sub_track", "Sub Key Tracking", "KEY TRACK", 0, 1, 1, 0, "%");

    C (noise (nType), "noise_type", "Noise Type", "TYPE", { "White", "Pink", "Brown", "Digital" }, 0);
    F (noise (nLevel), "noise_level", "Noise Level", "NOISE", 0, 1, 0, 0, "%");
    F (noise (nColour), "noise_colour", "Noise Colour", "COLOUR", -1, 1, 0, 0, "%");
    F (noise (nWidth), "noise_width", "Noise Width", "WIDTH", 0, 1, .5f, 0, "%");
    C (noise (nRoute), "noise_route", "Noise Filter Route", "ROUTE", routes, 0);
    F (noise (nSend), "noise_send", "Noise FX Send", "FX SEND", 0, 1, 1, 0, "%");
    F (noise (nReso), "noise_reso", "Noise Resonance", "RESONANCE", 0, 1, 0, 0, "%");
    F (noise (nModAmt), "noise_mod_amt", "Noise Mod Amount", "MOD AMT", 0, 1, 0, 0, "%");
    F (noise (nModRate), "noise_mod_rate", "Noise Mod Rate", "MOD RATE", .02f, 40, 2, 3, "Hz");

    C (filt (fMode), "flt_mode", "Filter Mode", "MODE", { "Moog", "Juno", "Hybrid" }, 0);
    C (filt (fRouting), "flt_routing", "Hybrid Routing", "ROUTING", { "Serial", "Parallel" }, 1);
    F (filt (fBalance), "flt_balance", "Hybrid Balance", "BALANCE", 0, 1, .5f, 0, "%");
    F (filt (fCutoff), "flt_cutoff", "Cutoff", "CUTOFF", 20, 20000, 2200, 900, "Hz");
    F (filt (fRes), "flt_res", "Resonance", "RESONANCE", 0, 1, .15f, 0, "%");
    F (filt (fHpf), "flt_hpf", "High-Pass", "HIGH-PASS", 0, 3000, 0, 300, "Hz");
    F (filt (fEnv), "flt_env", "Filter Envelope Amount", "ENV AMT", -1, 1, .25f, 0, "%");
    F (filt (fKey), "flt_key", "Filter Key Tracking", "KEY TRACK", 0, 1, .4f, 0, "%");
    F (filt (fDrive), "flt_drive", "Filter Drive", "DRIVE", 0, 1, .15f, 0, "%");
    F (filt (fModAmt), "flt_mod_amt", "Filter Mod Amount", "MOD AMT", 0, 1, 0, 0, "%");
    F (filt (fModRate), "flt_mod_rate", "Filter Mod Rate", "MOD RATE", .02f, 40, 1, 3, "Hz");

    const char* eid[] = { "amp", "fenv", "menv" }; const char* en[] = { "Amp Env ", "Filter Env ", "Mod Env " };
    const float ea[] = { .005f, .005f, .01f }, ed[] = { .6f, .8f, .8f }, es[] = { .8f, .4f, 0 }, er[] = { .25f, .4f, .4f };
    for (int i = 0; i < 3; ++i)
    {
        const S p = S (eid[i]) + "_", N = en[i];
        F (env (i, eA), p + "a", N + "Attack", "A", .001f, 10, ea[i], .4f, "s");
        F (env (i, eD), p + "d", N + "Decay", "D", .002f, 15, ed[i], .8f, "s");
        F (env (i, eS), p + "s", N + "Sustain", "S", 0, 1, es[i], 0, "%");
        F (env (i, eR), p + "r", N + "Release", "R", .002f, 15, er[i], .8f, "s");
        F (env (i, eVel), p + "vel", N + "Velocity", "VELOCITY", 0, 1, i == 0 ? .5f : .2f, 0, "%");
        F (env (i, eKey), p + "key", N + "Key Tracking", "KEY TIME", 0, 1, 0, 0, "%");
        C (env (i, eRetrig), p + "retrig", N + "Retrigger", "RETRIG", { "Always", "Legato" }, 1);
    }

    for (int i = 0; i < 2; ++i)
    {
        const S n = std::to_string (i + 1), p = "lfo" + n + "_", N = "LFO " + n + " ";
        C (lfo (i, lWave), p + "wave", N + "Wave", "SHAPE", { "Sine", "Triangle", "Square", "Saw", "Random" }, i);
        F (lfo (i, lRate), p + "rate", N + "Rate", "RATE", .02f, 40, i ? .3f : 5.f, 3, "Hz");
        F (lfo (i, lAmt), p + "amt", N + "Amount", "AMOUNT", 0, 1, 1, 0, "%");
        F (lfo (i, lPhase), p + "phase", N + "Phase", "PHASE", 0, 360, 0, 0, "deg");
        F (lfo (i, lFade), p + "fade", N + "Fade In", "FADE IN", 0, 10, 0, 1, "s");
        B (lfo (i, lSync), p + "sync", N + "Tempo Sync", "SYNC", false);
        C (lfo (i, lDiv), p + "div", N + "Division", "DIVISION", divs, Div4);
        B (lfo (i, lRetrig), p + "retrig", N + "Retrigger", "RETRIG", false);
    }

    const L srcs { "-", "LFO 1", "LFO 2", "Mod Env", "Filter Env", "Amp Env", "Velocity", "Aftertouch", "Mod Wheel", "Expression",
                   "Key Track", "Random", "Glide 1", "Glide 2", "Glide 3", "Pitch Bend", "MPE Slide" };
    const L dsts { "-", "Pitch All", "Pitch 1", "Pitch 2", "Pitch 3", "Width All", "Width 1", "Width 2", "Width 3", "Level 1", "Level 2",
                   "Level 3", "Sub Level", "Noise Level", "Sub Pitch", "Cutoff", "Resonance", "High-Pass", "Drive", "Amp", "Pan",
                   "LFO 1 Rate", "LFO 2 Rate", "Chorus Rate", "Chorus Depth", "Chorus Mix", "Phaser Rate", "Phaser Depth",
                   "Phaser Fdbk", "Phaser Mix", "Delay Fdbk", "Delay Mix", "Reverb Mix" };
    for (int i = 0; i < kSlots; ++i)
    {
        const S n = std::to_string (i + 1), p = "mx" + n + "_", N = "Matrix " + n + " ";
        C (slot (i, xSrc), p + "src", N + "Source", "SOURCE", srcs, i == 0 ? SLfo1 : SOff);
        C (slot (i, xVia), p + "via", N + "Via", "VIA", srcs, i == 0 ? SWheel : SOff);
        C (slot (i, xDst), p + "dst", N + "Destination", "TARGET", dsts, i == 0 ? DPitchAll : DOff);
        F (slot (i, xAmt), p + "amt", N + "Amount", "AMOUNT", -1, 1, i == 0 ? .15f : 0.f, 0, "%");
    }

    B (cho (cOn), "cho_on", "Chorus On", "ON", true);
    C (cho (cMode), "cho_mode", "Chorus Mode", "MODE", { "I", "II", "I+II" }, 0);
    F (cho (cRate), "cho_rate", "Chorus Rate", "RATE", .25f, 4, 1, 1, "x");
    F (cho (cDepth), "cho_depth", "Chorus Depth", "DEPTH", 0, 1, .8f, 0, "%");
    F (cho (cWidth), "cho_width", "Chorus Width", "WIDTH", 0, 1, 1, 0, "%");
    F (cho (cMix), "cho_mix", "Chorus Mix", "MIX", 0, 1, .5f, 0, "%");

    B (pha (pOn), "pha_on", "Phaser On", "ON", false);
    F (pha (pRate), "pha_rate", "Phaser Rate", "RATE", .02f, 12, .3f, .8f, "Hz");
    F (pha (pDepth), "pha_depth", "Phaser Depth", "DEPTH", 0, 1, .7f, 0, "%");
    F (pha (pFb), "pha_fb", "Phaser Feedback", "FEEDBACK", 0, .95f, .3f, 0, "%");
    C (pha (pStages), "pha_stages", "Phaser Stages", "STAGES", { "4", "6", "8", "12" }, 1);
    F (pha (pWidth), "pha_width", "Phaser Width", "WIDTH", 0, 1, .5f, 0, "%");
    F (pha (pMix), "pha_mix", "Phaser Mix", "MIX", 0, 1, .5f, 0, "%");
    B (pha (pSync), "pha_sync", "Phaser Sync", "SYNC", false);
    C (pha (pDiv), "pha_div", "Phaser Division", "DIVISION", divs, Div1Bar);

    B (dly (dOn), "dly_on", "Delay On", "ON", false);
    F (dly (dTime), "dly_time", "Delay Time", "TIME", .005f, 2, .35f, .35f, "s");
    B (dly (dSync), "dly_sync", "Delay Sync", "SYNC", true);
    C (dly (dDiv), "dly_div", "Delay Division", "DIVISION", divs, Div8 + 1);
    F (dly (dFb), "dly_fb", "Delay Feedback", "FEEDBACK", 0, .97f, .4f, 0, "%");
    C (dly (dPing), "dly_ping", "Delay Mode", "MODE", { "Stereo", "Ping-Pong" }, 1);
    F (dly (dFilter), "dly_filter", "Delay Filter", "FILTER", -1, 1, -.3f, 0, "%");
    F (dly (dMix), "dly_mix", "Delay Mix", "MIX", 0, 1, .25f, 0, "%");

    B (rev (rOn), "rev_on", "Reverb On", "ON", true);
    C (rev (rMode), "rev_mode", "Reverb Mode", "MODE", { "Room", "Hall", "Ambient" }, 1);
    F (rev (rSize), "rev_size", "Reverb Size", "SIZE", 0, 1, .5f, 0, "%");
    F (rev (rDecay), "rev_decay", "Reverb Decay", "DECAY", .1f, 20, 2, 2.5f, "s");
    F (rev (rDamp), "rev_damp", "Reverb Damping", "DAMPING", 0, 1, .4f, 0, "%");
    F (rev (rMix), "rev_mix", "Reverb Mix", "MIX", 0, 1, .15f, 0, "%");

    B (arp (aOn), "arp_on", "Arp On", "ON", false);
    C (arp (aMode), "arp_mode", "Arp Mode", "MODE", { "Up", "Down", "Up & Down", "Down & Up", "Random", "As Played" }, 0);
    B (arp (aSync), "arp_sync", "Arp Tempo Sync", "SYNC", true);
    C (arp (aDiv), "arp_div", "Arp Rate", "RATE", divs, Div16);
    F (arp (aRate), "arp_rate", "Arp Free Rate", "FREE RATE", .5f, 50, 8, 8, "Hz");
    I (arp (aOct), "arp_oct", "Arp Octaves", "OCTAVES", 1, 4, 1);
    F (arp (aGate), "arp_gate", "Arp Gate", "GATE", .05f, 1, .5f, 0, "%");
    F (arp (aSwing), "arp_swing", "Arp Swing", "SWING", 0, 1, 0, 0, "%");
    B (arp (aLatch), "arp_latch", "Arp Latch", "LATCH", false);
    B (arp (aRetrig), "arp_retrig", "Arp Retrigger", "RETRIG", true);
    F (arp (aAccent), "arp_accent", "Arp Accent", "ACCENT", 0, 1, .3f, 0, "%");
    I (arp (aLength), "arp_length", "Arp Step Length", "STEP LENGTH", 0, 16, 0, "steps");

    B (seq (qOn), "seq_on", "Sequencer Run", "RUN", false);
    C (seq (qTrig), "seq_trig", "Sequencer Trigger", "TRIGGER", { "Keys", "Host Play", "Free Run" }, 0);
    B (seq (qSync), "seq_sync", "Sequencer Sync", "SYNC", true);
    C (seq (qDiv), "seq_div", "Sequencer Rate", "RATE", divs, Div16);
    F (seq (qRate), "seq_rate", "Sequencer Free Rate", "FREE RATE", .5f, 50, 8, 8, "Hz");
    I (seq (qLength), "seq_length", "Sequencer Length", "LENGTH", 1, 16, 16);
    C (seq (qDir), "seq_dir", "Sequencer Direction", "DIRECTION", { "Forward", "Reverse", "Ping-Pong", "Random" }, 0);
    F (seq (qSwing), "seq_swing", "Sequencer Swing", "SWING", 0, 1, 0, 0, "%");
    B (seq (qReset), "seq_reset", "Sequencer Reset", "RESET", false);
    for (int i = 0; i < kSteps; ++i)
    {
        const S n = std::to_string (i + 1), p = "st" + n + "_", N = "Step " + n + " ";
        C (step (i, tState), p + "state", N + "State", "STATE", { "Note", "Rest", "Tie", "Skip" }, 0);
        I (step (i, tPitch), p + "pitch", N + "Pitch", "PITCH", -24, 24, 0, "st");
        F (step (i, tGate), p + "gate", N + "Gate", "GATE", .05f, 1, .5f, 0, "%");
        F (step (i, tVel), p + "vel", N + "Velocity", "VEL", .05f, 1, .75f, 0, "%");
        B (step (i, tAccent), p + "accent", N + "Accent", "ACCENT", i % 4 == 0);
        B (step (i, tSlide), p + "slide", N + "Slide", "SLIDE", false);
    }
    return t;
}

inline const std::vector<ParamDef>& params() { static const auto t = buildParams(); return t; }

inline int paramIndex (const std::string& id)
{
    static const auto m = [] { std::unordered_map<std::string, int> r;
                               for (int i = 0; i < P::COUNT; ++i) { r[params()[(size_t) i].id] = i; }
                               return r; }();
    auto it = m.find (id);
    return it == m.end() ? -1 : it->second;
}
}
