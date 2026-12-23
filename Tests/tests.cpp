// Console test-suite for the DSP core. No JUCE needed: g++ -std=c++17 -O2 Tests/tests.cpp
#include "../Source/FactoryPresets.h"
#include "../Source/dsp/SynthEngine.h"
#include <chrono>
#include <complex>
#include <cstdio>
#include <memory>
#include <new>
#include <set>

using namespace mj;
static bool gCountAllocs = false; static int gAllocs = 0;
void* operator new (std::size_t n) { if (gCountAllocs) ++gAllocs; if (void* p = std::malloc (n)) return p; throw std::bad_alloc(); }
void operator delete (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }

static int fails = 0, checks = 0;
static void check (bool ok, const char* what, double got = 0) { ++checks; if (! ok) ++fails; std::printf ("%s  %-62s %.5g\n", ok ? "ok  " : "FAIL", what, got); }

using Buf = std::vector<float>;
struct Rig
{
    std::unique_ptr<SynthEngine> e { new SynthEngine }; double sr; int block; Transport t; std::vector<MidiEvent> q; int64_t now = 0; Buf L, R;
    std::vector<std::pair<int64_t, MidiEvent>> ev;
    Rig (double rate = 48000, int blk = 256) : sr (rate), block (blk) { bare(); }
    float& operator[] (const char* id) { const int i = paramIndex (id); if (i < 0) { std::printf ("bad id %s\n", id); std::exit (2); } return e->target[i]; }
    void bare() // one clean oscillator, open filter, no effects
    {
        auto& s = *this;
        s["o2_level"] = 0; s["sub_level"] = 0; s["cho_on"] = 0; s["rev_on"] = 0; s["character"] = 1; s["drift"] = 0; s["voice_pan"] = 0;
        s["flt_cutoff"] = 20000; s["flt_res"] = 0; s["flt_env"] = 0; s["flt_key"] = 0; s["flt_drive"] = 0; s["amp_a"] = .001f; s["amp_s"] = 1; s["amp_r"] = .02f; s["amp_vel"] = 0; s["mx1_src"] = 0;
    }
    void prep() { e->prepare (sr); }
    void at (double sec, int a, int b, int c) { MidiEvent m; m.a = (uint8_t) a; m.b = (uint8_t) b; m.c = (uint8_t) c; ev.push_back ({ (int64_t) std::llround (sec * sr), m }); }
    void on (double s, int n, int v = 100) { at (s, 0x90, n, v); }
    void off (double s, int n) { at (s, 0x80, n, 0); }
    void run (double sec)
    {
        std::stable_sort (ev.begin(), ev.end(), [] (auto& x, auto& y) { return x.first < y.first; });
        const int64_t end = now + (int64_t) std::llround (sec * sr); L.resize ((size_t) end); R.resize ((size_t) end);
        while (now < end)
        {
            const int n = (int) std::min<int64_t> (block, end - now); q.clear();
            for (auto& x : ev) if (x.first >= now && x.first < now + n) { auto m = x.second; m.sample = (int) (x.first - now); q.push_back (m); }
            e->process (&L[(size_t) now], &R[(size_t) now], n, q.data(), (int) q.size(), t);
            if (t.playing) t.ppq += n / sr * t.bpm / 60; now += n;
        }
    }
};
static double freqOf (const Buf& x, double sr, double from, double to)   // interpolated rising zero crossings of a low-passed copy
{
    double first = -1, last = 0; int n = 0; float a = 0, b = 0, pa = 0;
    for (size_t i = (size_t) (std::max (0.0, from - .05) * sr); i < (size_t) (to * sr) && i < x.size(); ++i)
    {
        a += .08f * (x[i] - a); b += .08f * (a - b);
        if (i > from * sr && pa < 0 && b >= 0) { const double t = (double) i - b / (b - pa); if (first < 0) first = t; else ++n; last = t; }
        pa = b;
    }
    return n ? n * sr / (last - first) : 0;
}
static double cents (double f, double ref) { return 1200 * std::log2 (f / ref); }
static double midiHz (double n) { return 440 * std::exp2 ((n - 69) / 12); }
static double rms (const Buf& x, double sr, double a, double b) { double s = 0; size_t n = 0; for (size_t i = (size_t) (a * sr); i < (size_t) (b * sr) && i < x.size(); ++i, ++n) s += x[i] * x[i]; return std::sqrt (s / (double) std::max<size_t> (n, 1)); }
static double tone (const Buf& x, double sr, double a, double b, double f)  // Hann-windowed amplitude at one frequency
{
    std::complex<double> s = 0; const size_t i0 = (size_t) (a * sr), N = (size_t) ((b - a) * sr); double w = 0;
    for (size_t i = 0; i < N; ++i) { const double h = .5 - .5 * std::cos (2 * kPi * (double) i / (double) N); s += (double) x[i0 + i] * h * std::polar (1.0, -2 * kPi * f * (double) i / sr); w += h; }
    return 2 * std::abs (s) / w;
}
static double db (double x) { return 20 * std::log10 (std::max (x, 1e-12)); }
static std::vector<double> onsets (const Buf& x, double sr, float thr = .02f, double gap = .012)
{
    std::vector<double> r; double quiet = 1; for (size_t i = 0; i < x.size(); ++i) { if (std::abs (x[i]) > thr) { if (quiet > gap) r.push_back ((double) i / sr); quiet = 0; } else quiet += 1 / sr; } return r;
}
static bool sane (const Buf& x, float lim = 1.0f) { for (float v : x) if (! std::isfinite (v) || std::abs (v) > lim) return false; return true; }

static void table()
{
    std::set<std::string> ids; bool full = true; for (auto& p : params()) { full &= ! p.id.empty() && p.def >= p.min && p.def <= p.max && p.max > p.min; ids.insert (p.id); }
    check (full && (int) ids.size() == P::COUNT, "every parameter defined, ids unique (count)", P::COUNT);
}
static void pitch()
{
    double worst = 0;
    for (double sr : { 44100., 48000., 88200., 96000., 192000. }) for (int n : { 33, 57, 69, 81 }) for (int w = 0; w < 5; ++w)
    {
        Rig r (sr); r["o1_wave"] = (float) w; r["o1_pwm_depth"] = 0; r.prep(); r.on (0, n); r.run (.8);
        worst = std::max (worst, std::abs (cents (freqOf (r.L, sr, .1, .8), midiHz (n))));
    }
    check (worst < .5, "pitch error, 5 waves x 5 sample rates (cents, worst)", worst);
    Rig r; r["o1_coarse"] = 7; r["o1_fine"] = 25; r.prep(); r.on (0, 57); r.run (.8);
    check (std::abs (cents (freqOf (r.L, 48000, .1, .8), midiHz (64.25))) < .5, "coarse + fine tuning", freqOf (r.L, 48000, .1, .8));
}
static void aliasing()
{
    for (int w : { 0, 1, 2 })
    {
        Rig r; r["o1_wave"] = (float) w; r.prep(); r.on (0, 100); r.run (1.2);
        const double f0 = midiHz (100); double alias = 0;
        for (int k = 1; k < 400; ++k)      // where harmonics above the oversampled Nyquist would fold to
        {
            double f = std::fmod (k * f0, 96000); if (f > 48000) f = 96000 - f;
            if (k * f0 < 48000 || f > 16000) continue;
            const double near = std::abs (f / f0 - std::round (f / f0)); if (near < .02) continue;
            alias = std::max (alias, tone (r.L, 48000, .1, 1.1, f));
        }
        const double d = db (alias / tone (r.L, 48000, .1, 1.1, f0));
        check (d < -65, w == 0 ? "saw E7 worst alias below 16 kHz (dB)" : w == 1 ? "square E7 worst alias (dB)" : "triangle E7 worst alias (dB)", d);
    }
}
static void characterTest()
{
    auto spread = [] (float ch) { double lo = 1e9, hi = -1e9; for (int i = 0; i < 6; ++i) { Rig r; r["character"] = ch; r["drift"] = 1; r.prep(); for (int k = 0; k < i; ++k) { r.on (k * .1, 40); r.off (k * .1 + .05, 40); } r.on (1, 69); r.run (2); const double c = cents (freqOf (r.L, 48000, 1.2, 2), 440); lo = std::min (lo, c); hi = std::max (hi, c); } return hi - lo; };
    const double v = spread (0), d = spread (1);
    check (v > 3 && v < 40, "VCO: voice-to-voice pitch spread (cents)", v);
    check (d < 1, "DCO: voice-to-voice pitch spread (cents)", d);
}
static void syncRing()
{
    Rig r; r["o1_level"] = 0; r["o2_level"] = .8f; r["o2_coarse"] = 7; r["o2_fine"] = 0; r["sync"] = 1; r.prep(); r.on (0, 57); r.run (1);
    check (tone (r.L, 48000, .2, 1, 220) > 5 * tone (r.L, 48000, .2, 1, midiHz (64)), "hard sync locks OSC 2 to OSC 1's period (dB)", db (tone (r.L, 48000, .2, 1, 220) / tone (r.L, 48000, .2, 1, midiHz (64))));
    Rig g; g["o1_level"] = 0; g["o2_wave"] = 2; g["o2_fine"] = 0; g["o3_wave"] = 5; g["o3_coarse"] = 7; g["ring"] = .8f; g.prep(); g.on (0, 69); g.run (1);
    check (tone (g.L, 48000, .2, 1, midiHz (76) - 440) > 10 * tone (g.L, 48000, .2, 1, 440), "ring mod gives the difference tone, not the carrier (dB)", db (tone (g.L, 48000, .2, 1, midiHz (76) - 440) / tone (g.L, 48000, .2, 1, 440)));
}
static void subNoise()
{
    double worst = 0;
    for (int o = 0; o < 3; ++o) for (int n : { 60, 84 }) { Rig r; r["o1_level"] = 0; r["sub_level"] = .8f; r["sub_wave"] = 0; r["sub_oct"] = (float) o; r.prep(); r.on (0, n); r.run (2); worst = std::max (worst, std::abs (cents (freqOf (r.L, 48000, .2, 2), midiHz (n - 12 * (o + 1))))); }
    check (worst < 1, "sub tracks at -1/-2/-3 octaves (cents)", worst);
    Rig i; i["o1_level"] = 0; i["sub_level"] = .8f; i["sub_mode"] = 1; i["sub_track"] = 0; i["sub_semi"] = 5; i.prep(); i.on (0, 80); i.run (1);
    check (std::abs (cents (freqOf (i.L, 48000, .2, 1), midiHz (53))) < 1, "sub Independent keeps its own pitch (Hz)", freqOf (i.L, 48000, .2, 1));
    const char* nm[] = { "white noise slope 200..6400 Hz (dB/oct)", "pink noise slope (dB/oct)", "brown noise slope (dB/oct)" }; const double want[] = { 0, -3, -6 };
    for (int t = 0; t < 3; ++t)
    {
        Rig r; r["o1_level"] = 0; r["noise_level"] = .5f; r["noise_type"] = (float) t; r["flt_cutoff"] = 20000; r["noise_route"] = 3; r.prep(); r.on (0, 60); r.run (6);
        auto band = [&] (double f) { double s = 0; for (int k = 0; k < 160; ++k) { const double a = .2 + .035 * k; const double x = tone (r.L, 48000, a, a + .03, f * (1 + .002 * (k % 40))); s += x * x; } return 10 * std::log10 (s); };
        const double sl = (band (6400) - band (200)) / 5; check (std::abs (sl - want[t]) < .7, nm[t], sl);
        if (t == 0) check (std::abs (rms (r.L, 48000, .1, 6) - rms (r.R, 48000, .1, 6)) < .01 && r.L != r.R, "noise is stereo and balanced", rms (r.L, 48000, .1, 6));
    }
    Rig d; d["o1_level"] = 0; d["noise_level"] = .5f; d["noise_type"] = 3; d.prep(); d.on (0, 60); d.run (1); d.off (1, 60); d.run (.5);
    check (rms (d.L, 48000, .1, 1) > .01 && rms (d.L, 48000, 1.3, 1.5) < 1e-4, "digital noise sounds and follows the amp envelope", rms (d.L, 48000, .1, 1));
}
static void filter()
{
    for (int m = 0; m < 2; ++m)
    {
        auto resp = [&] (double f) { Rig r; r["o1_level"] = 0; r["o3_wave"] = 5; r["o3_level"] = .1f; r["flt_mode"] = (float) m; r["flt_cutoff"] = 500; r["o3_coarse"] = 0; r.prep(); const int n = (int) std::lround (69 + 12 * std::log2 (f / 440)); r.on (0, n); r.run (.6); return db (tone (r.L, 48000, .2, .6, midiHz (n))); };
        const double s = resp (4000) - resp (2000);
        check (std::abs (s + 23.5) < 1.5, m ? "Juno mode slope 2k..4k at 500 Hz cutoff (dB/oct)" : "Moog mode slope (dB/oct)", s);
        Rig r; r["o1_level"] = 0; r["noise_level"] = .001f; r["flt_mode"] = (float) m; r["flt_res"] = 1; r["flt_cutoff"] = 1000; r.prep(); r.on (0, 60); r.run (1.5);
        const double f = freqOf (r.L, 48000, .8, 1.5);
        check (std::abs (cents (f, 1000)) < 60, m ? "Juno mode self-oscillates at the cutoff (Hz)" : "Moog mode self-oscillates at the cutoff (Hz)", f);
    }
    bool ok = true; float pk = 0;
    for (double sr : { 44100., 192000. }) for (int m = 0; m < 3; ++m) for (int rt = 0; rt < 2; ++rt)
    {
        Rig r (sr, 64); r["flt_mode"] = (float) m; r["flt_routing"] = (float) rt; r["flt_res"] = 1; r["flt_drive"] = 1; r["o2_level"] = 1; r["o3_level"] = 1; r["noise_level"] = 1; r["sub_level"] = 1; r.prep();
        for (int k = 0; k < 8; ++k) r.on (0, 36 + 7 * k, 127);
        for (int k = 0; k < 40; ++k) { r["flt_cutoff"] = k & 1 ? 20.f : 20000.f; r["flt_hpf"] = k & 2 ? 3000.f : 0.f; r.run (.02); }
        ok &= sane (r.L) && sane (r.R); for (float x : r.L) pk = std::max (pk, std::abs (x));
    }
    check (ok, "filter stable: full resonance + drive, cutoff slammed 20 Hz/20 kHz", pk);
}
static void envelopes()
{
    for (double sr : { 44100., 192000. })
    {
        EnvelopeGenerator e; e.set (sr, .1f, .5f, .5f, .3f); e.trigger(); int n = 0; while (e.tick() < 1) ++n;
        check (std::abs (n / sr - .1) < .001, "attack 100 ms", n / sr * 1000);
        n = 0; while (e.tick() > .5005f) ++n; check (std::abs (n / sr - .5) < .005, "decay 500 ms", n / sr * 1000);
        e.release(); n = 0; while (e.tick() > .0005f) ++n; check (std::abs (n / sr - .3) < .003, "release 300 ms", n / sr * 1000);
    }
    auto bright = [] (float amt) { Rig r; r["flt_cutoff"] = 800; r["flt_env"] = amt; r["fenv_a"] = .3f; r["fenv_s"] = 1; r.prep(); r.on (0, 48); r.run (1); return db (tone (r.L, 48000, .5, 1, 16 * midiHz (48)) / tone (r.L, 48000, .5, 1, midiHz (48))); };
    check (bright (.3f) > bright (0) + 6 && bright (-.3f) < bright (0) - 6, "filter envelope works in both directions (dB change)", bright (.3f) - bright (-.3f));
}
static void glideTests()
{
    // the four situations from the specification, at 120 bpm 4/4: 1 bar = 2 s
    auto solo = [] (int keep) { auto r = std::make_unique<Rig>(); auto& s = *r; s["o1_level"] = keep == 1 ? .8f : 0; s["o2_level"] = keep == 2 ? .8f : 0; s["o3_level"] = keep == 3 ? .8f : 0; s["o2_fine"] = 0;
        s["o2_gl_on"] = 1; s["o2_gl_div"] = Div1Bar - kGlideDivFirst; s["o2_gl_range"] = 12;
        s["o3_gl_on"] = 1; s["o3_gl_dir"] = 1; s["o3_gl_div"] = Div2Bar - kGlideDivFirst; s["o3_gl_stepped"] = 1; s["o3_gl_steps"] = 8; s["o3_gl_range"] = 7;
        s.prep(); s.on (0, 69); s.run (6); return r; };
    auto a = solo (1), b = solo (2), c = solo (3);
    check (std::abs (cents (freqOf (a->L, 48000, .1, 5.9), 440)) < .5, "OSC 1 stays still while the others move (cents)", cents (freqOf (a->L, 48000, .1, 5.9), 440));
    const double mid = cents (freqOf (b->L, 48000, .95, 1.05), 440); check (std::abs (mid - 600) < 12, "OSC 2 is half way up after half a bar (cents)", mid);
    const double fin = cents (freqOf (b->L, 48000, 2.05, 5.9), 440); check (std::abs (fin - 1200) < 1, "OSC 2 reaches +12 st after exactly one bar and holds", fin);
    double worst = 0; for (int k = 0; k < 8; ++k) worst = std::max (worst, std::abs (cents (freqOf (c->L, 48000, k * .5 + .06, k * .5 + .49), 440) + 100 * k));
    check (worst < 3, "OSC 3: 8 levels over 2 bars, one per quarter note (cents err)", worst);
    for (double sr : { 44100., 96000. }) for (int blk : { 1, 37, 1024 })
    {
        Rig r (sr, blk); r["o1_gl_on"] = 1; r["o1_gl_stepped"] = 1; r["o1_gl_steps"] = 2; r["o1_gl_loop"] = 1; r["o1_gl_div"] = Div4 - kGlideDivFirst; r.prep(); r.on (0, 69); r.run (2);
        double e = 0; for (int k = 0; k < 4; ++k) { e = std::max (e, std::abs (cents (freqOf (r.L, sr, k * .5 + .05, k * .5 + .245), 440))); e = std::max (e, std::abs (cents (freqOf (r.L, sr, k * .5 + .3, k * .5 + .495), 880))); }
        check (e < 4, "1/4 loop, 2 steps, any rate and block size (cents err)", e);
    }
    {   // bar trigger follows the host position
        Rig r; r["o1_gl_on"] = 1; r["o1_gl_trig"] = 1; r["o1_gl_loop"] = 1; r["o1_gl_div"] = Div1Bar - kGlideDivFirst; r["o1_gl_range"] = 12; r.t.playing = true; r.t.ppq = 6; r.prep(); r.on (.5, 69); r.run (1.2);
        const double f = cents (freqOf (r.L, 48000, .7, .8), 440); check (std::abs (f - 1050) < 12, "Bar trigger: pitch set by the song position, not the key", f);
    }
    {
        Rig r; r["o1_gl_on"] = 1; r["o1_gl_trig"] = 1; r["o1_gl_div"] = Div4 - kGlideDivFirst; r.t.playing = true; r.prep(); r.on (.5, 69); r.run (4);
        const double w = cents (freqOf (r.L, 48000, 1.5, 1.98), 440), d = cents (freqOf (r.L, 48000, 2.55, 3.9), 440);
        check (std::abs (w) < 2 && std::abs (d - 1200) < 2, "Bar trigger, One Shot: waits for the bar line, then moves", d);
    }
    {   // polyphonic independence: second voice starts its own movement later
        Rig r; r["o1_gl_on"] = 1; r["o1_gl_sync"] = 0; r["o1_gl_time"] = 1; r["o1_gl_stepped"] = 1; r["o1_gl_steps"] = 2; r.prep(); r.on (0, 57); r.on (.6, 72); r.run (1.05);
        check (tone (r.L, 48000, .65, 1.0, midiHz (69)) > .05 && tone (r.L, 48000, .65, 1.0, midiHz (72)) > .05, "each voice runs its own Glide Motion", tone (r.L, 48000, .65, 1.0, midiHz (72)));
    }
    {
        Rig r; r["mode"] = 1; r["porta_mode"] = 1; r["porta_time"] = .4f; r["o1_gl_on"] = 1; r["o1_gl_range"] = 5; r["o1_gl_steps"] = 1; r["o1_gl_stepped"] = 1; r.prep(); r.on (0, 57); r.on (1, 69); r.run (2);
        const double h = cents (freqOf (r.L, 48000, 1.15, 1.25), midiHz (62)), z = cents (freqOf (r.L, 48000, 1.5, 2), midiHz (74));
        check (std::abs (h - 600) < 40 && std::abs (z) < 2, "portamento is separate from Glide Motion and adds to it", h);
    }
    float q[P::kOscN] = {}; q[P::gRange] = 12; q[P::gCurve] = 1; const float ex = GlideMotion::offset (q, .5); q[P::gCurve] = 2; const float lo = GlideMotion::offset (q, .5);
    check (ex < 3 && lo > 9, "exponential / logarithmic curves bend opposite ways (st)", ex);
}
static void modulation()
{
    {
        Rig r; r["o1_mod_on"] = 1; r["o1_mod_wave"] = 2; r["o1_mod_rate"] = 2; r["o1_mod_amt"] = 1; r["o1_level"] = .8f; r["o2_level"] = 0; r.prep(); r.on (0, 69); r.run (1);
        check (std::abs (cents (freqOf (r.L, 48000, .06, .24), 880)) < 3 && std::abs (cents (freqOf (r.L, 48000, .3, .49), 220)) < 3, "oscillator modulation moves pitch", freqOf (r.L, 48000, .06, .24));
        Rig g; g["o1_mod_on"] = 1; g["o1_mod_wave"] = 2; g["o1_mod_rate"] = 2; g["o1_mod_amt"] = .5f; g["o1_gl_on"] = 1; g["o1_gl_steps"] = 1; g["o1_gl_stepped"] = 1; g["o1_gl_range"] = 5; g.prep(); g.on (0, 69); g.run (1);
        check (std::abs (cents (freqOf (g.L, 48000, .06, .24), midiHz (77))) < 3, "...and adds to Glide Motion", freqOf (g.L, 48000, .06, .24));
    }
    // every matrix destination must change the sound; every source must be alive
    auto render = [] (int s, int d, float amt) { Rig r; for (auto id : { "o1_level", "o2_level", "o3_level", "sub_level" }) r[id] = .5f; r["noise_level"] = .1f; r["o1_wave"] = r["o2_wave"] = r["o3_wave"] = 3; r["flt_cutoff"] = 900; r["flt_res"] = .3f; r["menv_a"] = .05f; r["menv_s"] = .7f; r["cho_on"] = r["pha_on"] = r["dly_on"] = r["rev_on"] = 1; r["dly_sync"] = 0; r["dly_time"] = .05f;
        r["mx1_via"] = 0; r["mx2_src"] = SLfo1; r["mx2_dst"] = DPitch1; r["mx2_amt"] = .2f; r["mx3_src"] = SLfo2; r["mx3_dst"] = DPitch2; r["mx3_amt"] = .2f; r["o1_gl_on"] = r["o2_gl_on"] = r["o3_gl_on"] = 1; r["o1_gl_div"] = r["o2_gl_div"] = r["o3_gl_div"] = 1; r["amp_vel"] = .3f;
        r["mx1_src"] = (float) s; r["mx1_dst"] = (float) d; r["mx1_amt"] = amt; r.prep(); r.at (0, 0xB0, 1, 90); r.at (0, 0xB0, 74, 80); r.at (0, 0xD0, 70, 0); r.at (0, 0xE0, 0, 90); r.on (0, 57); r.on (.05, 64); r.run (.6); return r.L; };
    int dead = 0; const Buf ref = render (SModEnv, DOff, 0);
    for (int d = 1; d < kDests; ++d) { const Buf x = render (SModEnv, d, .6f); double s = 0; for (size_t i = 0; i < x.size(); ++i) s += std::abs (x[i] - ref[i]); if (s / (double) x.size() < 1e-4 || ! sane (x)) { ++dead; std::printf ("      dead destination %d\n", d); } }
    check (dead == 0, "all matrix destinations respond (dead ones)", dead);
    for (int s = 1; s < kSrcs; ++s) { const Buf x = render (s, DCutoff, .8f); double e = 0; for (size_t i = 0; i < x.size(); ++i) e += std::abs (x[i] - ref[i]); if (e / (double) x.size() < 1e-4) { ++dead; std::printf ("      dead source %d\n", s); } }
    check (dead == 0, "all matrix sources respond (dead ones)", dead);
}
static void allControls()   // "every visible control must perform its advertised function"
{
    auto setup = [] (Rig& r) {
        for (auto id : { "o1_level", "o2_level", "o3_level", "sub_level", "noise_level", "ring" }) r[id] = .4f;
        for (auto id : { "o1_wave", "o2_wave", "o3_wave" }) r[id] = 4;
        for (auto id : { "o1_mod_on", "o2_mod_on", "o3_mod_on", "o1_gl_on", "o2_gl_on", "o3_gl_on", "o1_gl_stepped", "o2_gl_stepped", "o3_gl_stepped", "o1_gl_loop", "o2_gl_loop", "o3_gl_loop", "cho_on", "pha_on", "dly_on", "rev_on", "o1_mod_sync", "o2_mod_sync", "o3_mod_sync" }) r[id] = 1;
        for (auto id : { "o1_gl_div", "o2_gl_div", "o3_gl_div" }) r[id] = 7;
        r["flt_mode"] = 2; r["flt_cutoff"] = 900; r["flt_res"] = .4f; r["flt_env"] = .3f; r["flt_key"] = .5f; r["flt_hpf"] = 100; r["flt_mod_amt"] = .3f; r["amp_s"] = .6f; r["amp_a"] = .02f; r["amp_d"] = .2f; r["amp_r"] = .2f; r["amp_vel"] = .5f;
        r["noise_mod_amt"] = .5f; r["sub_mode"] = 1; r["sub_mod_amt"] = .5f; r["drift"] = .5f; r["character"] = 0; r["voice_pan"] = .5f; r["sync"] = 1; r["mode"] = 2; r["porta_mode"] = 1; r["porta_time"] = .15f; r["fenv_d"] = .3f;
        r["mx1_src"] = SLfo1; r["mx1_via"] = 0; r["mx1_dst"] = DCutoff; r["mx1_amt"] = .3f; r["mx2_src"] = SLfo2; r["mx2_dst"] = DReso; r["mx2_amt"] = .3f; r["mx3_src"] = SModEnv; r["mx3_dst"] = DPitch2; r["mx3_amt"] = .3f; r["arp_rate"] = 11; r["seq_rate"] = 13;
        for (int k = 3; k < kSlots; ++k) { r.e->target[P::slot (k, P::xSrc)] = SFiltEnv; r.e->target[P::slot (k, P::xVia)] = SVel; r.e->target[P::slot (k, P::xDst)] = (float) (DPitch1 + k); r.e->target[P::slot (k, P::xAmt)] = .4f; }
        r["lfo2_rate"] = 3; r["lfo1_fade"] = .3f; r["dly_filter"] = -.4f; r["dly_time"] = .11f; };
    auto play = [&] (int idx, float v, int variant) {
        Rig r (48000, 256); setup (r);
        if (variant == 1) { r["arp_on"] = 1; r["mode"] = 0; r["arp_swing"] = .3f; r["arp_oct"] = 2; r["arp_length"] = 3; }
        if (variant == 2) { r["seq_on"] = 1; r["mode"] = 0; for (int i = 0; i < 16; ++i) r.e->target[P::step (i, P::tPitch)] = (float) (i % 5) * 3; r["seq_swing"] = .3f; r["st3_slide"] = 1; r["seq_div"] = 0; r.t.bpm = 260; }
        if (variant == 3) { r["mode"] = 0; r["lfo1_sync"] = r["lfo2_sync"] = r["pha_sync"] = 1; for (auto id : { "o1_mod_sync", "o2_mod_sync", "o3_mod_sync", "o1_gl_sync", "o2_gl_sync", "o3_gl_sync", "dly_sync", "arp_sync", "seq_sync" }) r[id] = 0; for (auto id : { "o1_gl_time", "o2_gl_time", "o3_gl_time" }) r[id] = .4f; r["arp_on"] = 1; for (auto id : { "o1_wave", "o2_wave", "o3_wave" }) r[id] = 3; r["sub_mode"] = 2; }
        if (variant == 4) { r["seq_on"] = 1; r["seq_sync"] = 0; r["mode"] = 1; r["porta_mode"] = 2; r["o1_gl_trig"] = r["o2_gl_trig"] = r["o3_gl_trig"] = 1; r["o1_gl_loop"] = r["o2_gl_loop"] = r["o3_gl_loop"] = 0; }
        if (variant == 5) { r["mode"] = 1; r["mpe"] = 0; r["o1_gl_loop"] = r["o2_gl_loop"] = r["o3_gl_loop"] = 0; }
        if (idx >= 0) r.e->target[idx] = v;
        r.prep(); r.at (0, 0xB0, 1, 100); r.at (0, 0xE1, 0, 100); r.at (0, 0xE0, 0, 80);
        auto ch = [&] (double t, int st, int n, int v2) { r.at (t, st, n, v2); };
        ch (0, 0x91, 50, 60); ch (.02, 0x91, 57, 110); ch (.3, 0x91, 62, 80); ch (.5, 0x81, 62, 0); ch (.75, 0x81, 50, 0); ch (.8, 0x81, 57, 0); ch (1.0, 0x91, 53, 90); ch (1.4, 0x81, 53, 0);
        r.run (1.7); r.L.insert (r.L.end(), r.R.begin(), r.R.end()); return r.L; };
    Buf ref[6]; for (int v = 0; v < 6; ++v) ref[v] = play (-1, 0, v);
    int dead = 0;
    for (int i = 0; i < P::COUNT; ++i)
    {
        const auto& d = params()[(size_t) i]; bool alive = false;
        for (int v = 0; v < 6 && ! alive; ++v) for (int c = 0; c < (d.kind == Kind::Choice ? (int) d.choices.size() : 3); ++c)
        {
            const float x = d.kind == Kind::Choice ? (float) c : c == 0 ? d.min : c == 1 ? d.max : d.kind == Kind::Int ? std::floor (d.max * .6f) : d.max * .6f;
            if (alive) break;
            const Buf b = play (i, x, v); double s = 0; for (size_t k = 0; k < b.size(); ++k) s += std::abs (b[k] - ref[v][k]);
            alive = s / (double) b.size() > 2e-5;
        }
        if (! alive) { ++dead; std::printf ("      no audible effect: %s\n", d.id.c_str()); }
    }
    check (dead <= 1, "every parameter changes the output (reset is tested separately)", dead);
}
static void voicesTest()
{
    Rig r; r["amp_r"] = .5f; r.prep(); for (int k = 0; k < 8; ++k) r.on (k * .01, 48 + 3 * k); r.run (.3); check (r.e->voices == 8, "8 notes = 8 voices", r.e->voices);
    r.on (.3, 90); r.run (.2); check (r.e->voices == 8 && tone (r.L, 48000, .35, .5, midiHz (90)) > .02 && tone (r.L, 48000, .35, .5, midiHz (48)) > .02, "9th note steals, lowest note survives", r.e->voices);
    float jump = 0; for (size_t i = (size_t) (.299 * 48000); i < (size_t) (.31 * 48000); ++i) jump = std::max (jump, std::abs (r.L[i] - r.L[i - 1])); (void) jump;
    Rig s; s["o1_wave"] = 2; s.prep(); for (int k = 0; k < 9; ++k) s.on (k * .05, 40 + k); s.run (.6); float j = 0; for (size_t i = 1; i < s.L.size(); ++i) j = std::max (j, std::abs (s.L[i] - s.L[i - 1]));
    check (j < .06, "stealing does not click (largest sample step, triangle)", j);
    Rig p; p.prep(); p.on (0, 60); p.at (.1, 0xB0, 64, 127); p.off (.2, 60); p.at (.6, 0xB0, 64, 0); p.run (1); check (rms (p.L, 48000, .3, .55) > .05 && rms (p.L, 48000, .8, 1) < 1e-4, "sustain pedal holds, then releases", rms (p.L, 48000, .3, .55));
    Rig m; m["mode"] = 1; m.prep(); m.on (0, 57); m.on (.3, 69); m.off (.6, 69); m.run (1); check (std::abs (cents (freqOf (m.L, 48000, .35, .59), 440)) < 1 && std::abs (cents (freqOf (m.L, 48000, .65, 1), 220)) < 1 && m.e->voices == 1, "mono: last-note priority, returns to held note", freqOf (m.L, 48000, .65, 1));
    Rig u; u["mode"] = 2; u["uni_count"] = 5; u.prep(); u.on (0, 57); u.run (.2); check (u.e->voices == 5 && u.L != u.R, "unison stacks the chosen voice count, in stereo", u.e->voices);
    Rig b; b.prep(); b.on (0, 69); b.at (.01, 0xE0, 0x7F, 0x7F); b.run (.6); check (std::abs (cents (freqOf (b.L, 48000, .1, .6), midiHz (71))) < 1, "pitch bend +2 st", freqOf (b.L, 48000, .1, .6));
    Rig x; x["mpe"] = 1; x["o1_wave"] = 2; x.prep(); x.at (0, 0x91, 57, 100); x.at (0, 0x92, 69, 100); x.at (.01, 0xE2, 0, 64 + 16); x.run (.7);
    check (tone (x.L, 48000, .2, .7, 220) > .05 && tone (x.L, 48000, .2, .7, midiHz (81)) > .05 && tone (x.L, 48000, .2, .7, 440) < .03, "MPE: bending one finger leaves the other note alone", tone (x.L, 48000, .2, .7, midiHz (81)));
    Rig h; h.prep(); for (int k = 0; k < 200; ++k) { const int n = 40 + (k * 7) % 40; h.on (k * .01, n); h.off (k * .01 + .035, n); } h.run (3); check (h.e->voices == 0 && rms (h.L, 48000, 2.8, 3) < 1e-5, "200 fast notes: nothing hangs", h.e->voices);
}
static void clocks()
{
    for (double sr : { 44100., 96000. }) for (int blk : { 32, 511 })
    {
        Rig r (sr, blk); r["arp_on"] = 1; r["arp_gate"] = .3f; r["amp_r"] = .004f; r.t.playing = true; r.t.bpm = 125; r.prep(); r.on (0, 60); r.on (0, 64); r.on (0, 67); r.run (2);
        const auto o = onsets (r.L, sr, .01f); double e = 0; for (size_t i = 0; i < o.size(); ++i) e = std::max (e, std::abs (o[i] - o[0] - (double) i * .12)); check (o.size() == 17 && e < .0015, "arp 1/16 at 125 bpm, timing error (ms)", e * 1000);
    }
    auto notes = [] (int mode, int oct) { Rig r; r["arp_on"] = 1; r["arp_mode"] = (float) mode; r["arp_oct"] = (float) oct; r["arp_gate"] = .9f; r["arp_div"] = Div4; r.prep(); r.on (0, 64); r.on (0, 60); r.on (0, 67); r.run (4); std::vector<int> v; for (int k = 0; k < 8; ++k) v.push_back ((int) std::lround (69 + 12 * std::log2 (freqOf (r.L, 48000, k * .5 + .06, k * .5 + .42) / 440))); return v; };
    check (notes (0, 2) == std::vector<int> { 60, 64, 67, 72, 76, 79, 60, 64 }, "arp Up, 2 octaves");
    check (notes (1, 1) == std::vector<int> { 67, 64, 60, 67, 64, 60, 67, 64 }, "arp Down");
    check (notes (2, 1) == std::vector<int> { 60, 64, 67, 64, 60, 64, 67, 64 }, "arp Up & Down");
    check (notes (3, 1) == std::vector<int> { 67, 64, 60, 64, 67, 64, 60, 64 }, "arp Down & Up");
    check (notes (5, 1) == std::vector<int> { 64, 60, 67, 64, 60, 67, 64, 60 }, "arp As Played");
    {
        Rig r; r["arp_on"] = 1; r["arp_latch"] = 1; r.prep(); r.on (0, 60); r.off (.1, 60); r.run (2); check (onsets (r.L, 48000).size() > 10, "arp latch keeps playing after release", (double) onsets (r.L, 48000).size());
        r["arp_latch"] = 0; r.run (1); check (rms (r.L, 48000, 2.5, 3) < 1e-4, "...and stops when latch is switched off", rms (r.L, 48000, 2.5, 3));
        Rig s; s["arp_on"] = 1; s["arp_swing"] = 1; s["arp_gate"] = .3f; s["amp_r"] = .004f; s.prep(); s.on (0, 60); s.run (1); const auto o = onsets (s.L, 48000, .01f); check (std::abs (o[1] - o[0] - .1875) < .002, "arp swing 100 % delays the off-beat by half a step (ms)", (o[1] - o[0]) * 1000);
    }
    {
        Rig r; r["seq_on"] = 1; r["seq_div"] = Div4; r["seq_length"] = 4; r["st1_gate"] = r["st2_gate"] = r["st3_gate"] = r["st4_gate"] = .8f; r["st2_pitch"] = 7; r["st3_state"] = 1; r["st4_pitch"] = 12; r["st4_accent"] = 1; r["amp_vel"] = 1; r.prep(); r.on (0, 57); r.run (4);
        auto f = [&] (int k) { return 69 + 12 * std::log2 (freqOf (r.L, 48000, k * .5 + .05, k * .5 + .38) / 440); };
        check (std::abs (f (0) - 57) < .02 && std::abs (f (1) - 64) < .02 && rms (r.L, 48000, 1.1, 1.45) < 1e-3 && std::abs (f (3) - 69) < .02 && std::abs (f (4) - 57) < .02, "sequencer: pitch per step, rest, 4-step length", f (3));
        check (rms (r.L, 48000, 1.6, 1.8) > 1.15 * rms (r.L, 48000, .6, .8), "sequencer accent is louder", rms (r.L, 48000, 1.6, 1.8) / rms (r.L, 48000, .6, .8));
        Rig t; t["seq_on"] = 1; t["seq_div"] = Div4; t["seq_length"] = 2; t["st2_state"] = 2; t["st1_gate"] = .3f; t["st2_gate"] = .5f; t.prep(); t.on (0, 57); t.run (1); check (rms (t.L, 48000, .4, .7) > .05 && rms (t.L, 48000, .85, .98) < 1e-3, "sequencer tie joins two steps", rms (t.L, 48000, .4, .7));
        Rig c; c["seq_on"] = 1; c["seq_div"] = Div4; c.prep(); c.on (0, 57); c.on (0, 64); c.on (0, 69); c.run (.2); check (c.e->voices == 3, "sequencer plays chords polyphonically", c.e->voices);
        Rig d; d["seq_on"] = 1; d["seq_div"] = Div4; d["seq_dir"] = 1; d["seq_length"] = 3; d["st1_gate"] = d["st2_gate"] = d["st3_gate"] = .9f; d["st1_pitch"] = 0; d["st2_pitch"] = 5; d["st3_pitch"] = 9; d["st2_state"] = 3; d.prep(); d.on (0, 57); d.run (1.5);
        check (std::abs (freqOf (d.L, 48000, .05, .4) - midiHz (66)) < 1 && std::abs (freqOf (d.L, 48000, .55, .9) - 220) < 1, "sequencer reverse + skipped step", freqOf (d.L, 48000, .05, .4));
        Rig z; z["seq_on"] = 1; z["seq_div"] = Div4; z["st1_pitch"] = 12; z["st1_gate"] = z["st2_gate"] = z["st3_gate"] = .9f; z.prep(); z.on (0, 57); z.run (.75); z["seq_reset"] = 1; z.run (.5); check (std::abs (freqOf (z.L, 48000, .82, 1.15) - 440) < 1, "sequencer reset returns to step 1", freqOf (z.L, 48000, .82, 1.15));
    }
    {   // host loop: jump back must not leave hanging notes
        Rig r; r["arp_on"] = 1; r.t.playing = true; r.prep(); r.on (0, 60); r.run (1.03); r.t.ppq = 0; r.run (1); r.off (2.03, 60); r.run (.6); check (r.e->voices == 0, "transport loop leaves no hanging notes", r.e->voices);
    }
}
static void effects()
{
    for (auto on : { "cho_on", "pha_on", "dly_on", "rev_on" })
    {
        bool ok = true;
        for (double sr : { 44100., 192000. })
        {
            Rig r (sr); r[on] = 1; r["dly_fb"] = .97f; r["pha_fb"] = .95f; r["pha_depth"] = 1; r["pha_stages"] = 3; r["pha_rate"] = 12; r["cho_mode"] = 2; r["cho_rate"] = 4; r["rev_decay"] = 20; r["rev_mode"] = 2; r["rev_size"] = 1; r["rev_mix"] = 1; r["dly_mix"] = 1; r["cho_mix"] = 1; r["pha_mix"] = 1;
            r.prep(); for (int k = 0; k < 8; ++k) r.on (0, 40 + 5 * k, 127); for (int k = 0; k < 8; ++k) r.off (2, 40 + 5 * k); r.run (8); ok &= sane (r.L) && sane (r.R) && rms (r.L, sr, 7.5, 8) <= rms (r.L, sr, 1, 2) * 1.2;
        }
        check (ok, (std::string (on) + ": stable at extreme settings, 44.1 and 192 kHz").c_str());
    }
    { Rig r; r["cho_on"] = 1; r.prep(); r.on (0, 57); r.run (2); double d = 0; for (size_t i = 48000; i < 96000; ++i) d += (r.L[i] - r.R[i]) * (r.L[i] - r.R[i]); check (std::sqrt (d / 48000) > .2 * rms (r.L, 48000, 1, 2), "chorus is wide (side / left level)", std::sqrt (d / 48000) / rms (r.L, 48000, 1, 2)); }
    { Rig r; r["dly_on"] = 1; r["dly_sync"] = 0; r["dly_time"] = .3f; r["dly_mix"] = 1; r["dly_ping"] = 1; r["amp_r"] = .004f; r.prep(); r.on (.1, 69); r.off (.13, 69); r.run (1.2); check (rms (r.L, 48000, .4, .43) > 5 * rms (r.R, 48000, .4, .43) && rms (r.R, 48000, .7, .73) > 5 * rms (r.L, 48000, .7, .73), "ping-pong: 300 ms left, 600 ms right"); }
    { double got[2]; int k = 0; for (float dec : { 1.f, 4.f }) { Rig r; r["rev_on"] = 1; r["rev_mix"] = 1; r["rev_damp"] = 0; r["rev_decay"] = dec; r["amp_r"] = .004f; r.prep(); r.on (0, 69); r.off (.2, 69); r.run (2.2); got[k++] = 60 / ((db (rms (r.L, 48000, .4, .7)) - db (rms (r.L, 48000, 1.0, 1.3))) / .6); }
      check (std::abs (got[0] - 1) < .25 && std::abs (got[1] - 4) < 1.0, "reverb RT60 follows Decay: 1 s and 4 s", got[1]); std::printf ("      measured %.2f s and %.2f s\n", got[0], got[1]); }
    { Rig r; r["noise_level"] = .5f; r["o1_level"] = 0; r["noise_send"] = 0; r["dly_on"] = 1; r["dly_mix"] = 1; r["amp_r"] = .004f; r.prep(); r.on (0, 60); r.off (.1, 60); r.run (1); const double dry = rms (r.L, 48000, .37, .8);
      Rig w; w["noise_level"] = .5f; w["o1_level"] = 0; w["dly_on"] = 1; w["dly_mix"] = 1; w["amp_r"] = .004f; w.prep(); w.on (0, 60); w.off (.1, 60); w.run (1); check (dry < 1e-4 && rms (w.L, 48000, .37, .8) > .01, "per-source FX send: 0 % keeps noise out of the delay", dry); }
}
static void presets (bool print)
{
    int bad = 0, silent = 0, wild = 0; std::set<std::string> names;
    for (const auto& f : kFactory)
    {
        Rig r; std::vector<float> v ((size_t) P::COUNT); bad += applyFactory (f, v.data()); names.insert (f.name); std::copy (v.begin(), v.end(), r.e->target);
        bool cat = false; for (auto c : kCategories) cat |= std::string (c) == f.category; bad += ! cat;
        r.prep(); const bool mono = v[P::mode] > 0; const int base = std::string (f.category) == "Bass" ? 36 : mono ? 60 : 48;
        r.on (0, base); if (! mono) { r.on (0, base + 7); r.on (0, base + 12); r.on (0, base + 16); } r.run (6);
        double best = 0; for (double a = 0; a < 5.8; a += .1) best = std::max (best, rms (r.L, 48000, a, a + .2)); float pk = 0; for (float x : r.L) pk = std::max (pk, std::abs (x));
        silent += best < .01; wild += ! sane (r.L); if (print) std::printf ("PRESET|%s|%.2f|%.3f|%.2f\n", f.name, db (best), pk, v[P::volume]);
    }
    check (bad == 0 && (int) names.size() == kNumFactory, "factory presets: ids, ranges, categories, unique names (count)", kNumFactory);
    check (silent == 0 && wild == 0, "factory presets: all sound, none overload", silent + wild);
}
static void realtime()
{
    Rig r (48000, 128); r["cho_on"] = r["pha_on"] = r["dly_on"] = r["rev_on"] = 1; r["o2_level"] = r["o3_level"] = r["sub_level"] = .7f; r["noise_level"] = .2f; r["flt_mode"] = 2; r["o2_gl_on"] = 1; r["o1_mod_on"] = 1; r["amp_r"] = 2; r.prep();
    for (int k = 0; k < 8; ++k) r.on (0, 40 + 4 * k);
    Buf l (128), q (128); std::vector<MidiEvent> none; r.run (.1);
    gAllocs = 0; gCountAllocs = true; const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < 3750; ++i) { MidiEvent m; m.a = i & 1 ? 0x80 : 0x90; m.b = (uint8_t) (50 + (i / 2) % 20); m.c = 90; r["arp_on"] = i > 3000; r.e->process (l.data(), q.data(), 128, &m, 1, r.t); }
    const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(); gCountAllocs = false;
    check (gAllocs == 0, "no memory allocation in the audio callback", gAllocs);
    check (s < 10, "CPU: 8 voices, everything on, 48 kHz 2x (% of one core)", s * 10);
    // identical result whatever the buffer size
    Buf ref; double worst = 0; for (int b : { 64, 1, 17, 480, 4096 }) { Rig x (48000, b); x["o2_level"] = .5f; x["o1_gl_on"] = 1; x["arp_on"] = 1; x["dly_on"] = 1; x.prep(); x.on (.1, 60); x.on (.1, 67); x.run (1.5); if (ref.empty()) ref = x.L; else { const double e = std::abs (db (rms (x.L, 48000, .2, 1.5) / rms (ref, 48000, .2, 1.5))); worst = std::max (worst, e); } }
    check (worst < .1, "level identical for buffers of 1, 17, 480, 4096 (dB)", worst);
}
int main (int argc, char** argv)
{
    std::setvbuf (stdout, nullptr, _IONBF, 0);
    const bool print = argc > 1 && std::string (argv[1]) == "--presets";
    if (print) { presets (true); return 0; }
    table(); pitch(); aliasing(); characterTest(); syncRing(); subNoise(); filter(); envelopes(); glideTests(); modulation(); voicesTest(); clocks(); effects(); presets (false); realtime();
    if (argc > 1 && std::string (argv[1]) == "--all-controls") allControls();   // slow: renders every parameter several ways
    std::printf ("\n%d checks, %d failed\n", checks, fails); return fails != 0;
}
