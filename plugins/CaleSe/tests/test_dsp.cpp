// DSP core test (does not need JUCE):
//   g++ -std=c++17 -O2 -ISource -I../../shared tests/test_dsp.cpp -o test_dsp
#include "CaleSeDsp.h"
#include "../../../shared/TestSignals.h"
#include <cstdio>

static int failures = 0;
static void check (bool ok, const char* what)
{
    std::printf ("  [%s] %s\n", ok ? " ok " : "FAIL", what);
    failures += ok ? 0 : 1;
}

static std::vector<float> run (calese::Engine& e, std::vector<float> sig)
{
    for (size_t pos = 0; pos < sig.size(); pos += 256)
    {
        float* blk[1] = { sig.data() + pos };
        e.process (blk, 1, (int) std::min<size_t> (256, sig.size() - pos));
    }
    return sig;
}

static std::vector<float> run (const calese::Params& p, double fs, std::vector<float> sig)
{
    calese::Engine e;
    e.prepare (fs, 1);
    e.setParams (p);
    e.snapToTargets();
    return run (e, std::move (sig));
}

static std::vector<float> hiss (double fs, double seconds, double amp)
{
    melon::Noise nz;
    std::vector<float> s ((size_t) (seconds * fs));
    for (auto& v : s) v = (float) (amp * nz.next());
    return s;
}

static std::vector<float> add (std::vector<float> a, const std::vector<float>& b)
{
    for (size_t i = 0; i < std::min (a.size(), b.size()); ++i) a[i] += b[i];
    return a;
}

static std::vector<float> filtered (std::vector<float> v, melon::Biquad::Type t, double fs, double f)
{
    melon::Biquad a, b;
    a.set (t, fs, f, 0.707);
    b.set (t, fs, f, 0.707);
    for (auto& x : v) x = (float) b.process (a.process (x));
    return v;
}

// note (0.5 s) - hiss at about -60 dBFS (0.5 s) - note (0.5 s)
static std::vector<float> burst (double fs, double freq)
{
    auto loud = testsig::sine (fs, freq, 0.3, 0.5);
    std::vector<float> s (loud);
    auto nz = hiss (fs, 0.5, 0.001);
    s.insert (s.end(), nz.begin(), nz.end());
    s.insert (s.end(), loud.begin(), loud.end());
    return s;
}

// A note decaying slowly from -20 dB to -80 dB over 3 s; counts open/close changes (chatter)
static int chatter (const calese::Params& p, double fs, double freq)
{
    std::vector<float> s ((size_t) (3.0 * fs));
    for (size_t i = 0; i < s.size(); ++i)
    {
        const double t = (double) i / fs;
        s[i] = (float) (melon::dbToGain (-20.0 - 20.0 * t) * std::sin (2 * melon::kPi * freq * t));
    }
    calese::Engine e;
    e.prepare (fs, 1);
    e.setParams (p);
    e.snapToTargets();
    int changes = 0;
    bool was = false;
    for (size_t pos = 0; pos < s.size(); pos += 64)
    {
        float* blk[1] = { s.data() + pos };
        e.process (blk, 1, (int) std::min<size_t> (64, s.size() - pos));
        if (e.isOpen() != was) { ++changes; was = e.isOpen(); }
    }
    return changes;
}

int main()
{
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        std::printf ("Sample rate %.0f Hz\n", fs);
        const size_t q0 = (size_t) (0.75 * fs), q1 = (size_t) (0.98 * fs);
        const size_t l0 = (size_t) (0.1 * fs), l1 = (size_t) (0.4 * fs);

        // ---------------- gate / expander ----------------
        std::printf (" Gate\n");
        for (double f : { 82.4, 41.2 }) // guitar low E, bass low E
        {
            calese::Params p;
            p.strength = 100.0;
            const auto in  = burst (fs, f);
            const auto out = run (p, fs, in);
            check (testsig::rmsDb (out, q0, q1) < -140.0 || testsig::rmsDb (out, q0, q1) - testsig::rmsDb (in, q0, q1) < -80.0,
                   "Strength 100 %: hiss between notes is silenced");
            check (std::abs (testsig::rmsDb (out, l0, l1) - testsig::rmsDb (in, l0, l1)) < 0.05, "Notes pass untouched");
            const size_t onset = (size_t) (1.0 * fs);
            double first = 0.0;
            for (size_t i = onset; i < onset + (size_t) (0.004 * fs); ++i) first = std::max (first, (double) std::abs (out[i]));
            check (first > 0.25, "Opens fast enough to keep the pick attack");
            check (testsig::allFinite (out), "Finite output");
        }
        {
            calese::Params p;
            p.strength = 50.0; // 45 dB
            const auto in  = burst (fs, 196.0);
            const double d = testsig::rmsDb (run (p, fs, in), q0, q1) - testsig::rmsDb (in, q0, q1);
            std::printf ("     Strength 50 %%: noise turned down %.1f dB\n", d);
            check (std::abs (d + 45.0) < 1.5, "Strength 50 %: noise floor turned down 45 dB, not muted");
            p.strength = 0.0;
            const auto in2 = burst (fs, 196.0);
            check (testsig::maxDiff (run (p, fs, in2), in2) < 1e-6, "Strength 0 % with Dehum and Denoise off changes nothing");
        }
        {
            calese::Params p;
            p.releaseMs = 10.0;
            for (double f : { 82.4, 61.74, 30.87 })
            {
                const int c = chatter (p, fs, f);
                std::printf ("     open/close changes on a decaying %.2f Hz note: %d\n", f, c);
                check (c <= 2, "No stutter on a decaying low note (Release 10 ms)");
            }
        }
        {
            calese::Params p; p.bypassed = true; p.dehum = 100; p.denoise = 100;
            const auto in = burst (fs, 330.0);
            check (testsig::maxDiff (run (p, fs, in), in) < 1e-6, "Bypass passes the signal untouched");
        }

        // ---------------- dehum ----------------
        std::printf (" Dehum\n");
        {
            calese::Params p; p.strength = 0.0; p.dehum = 100.0;
            const size_t s0 = (size_t) (0.5 * fs), s1 = (size_t) (1.0 * fs);
            for (double h : { 60.0, 180.0, 420.0 })
            {
                const auto in = testsig::sine (fs, h, 0.01, 1.0);
                const double d = testsig::rmsDb (run (p, fs, in), s0, s1) - testsig::rmsDb (in, s0, s1);
                std::printf ("     %.0f Hz hum: %.1f dB\n", h, d);
                check (d < -30.0, "60 Hz mode: hum harmonic removed (> 30 dB)");
            }
            for (double note : { 82.4, 110.0, 146.8, 196.0, 246.9 })
            {
                const auto in = testsig::sine (fs, note, 0.2, 1.0);
                const double d = testsig::rmsDb (run (p, fs, in), s0, s1) - testsig::rmsDb (in, s0, s1);
                std::printf ("     note %.1f Hz: %.2f dB\n", note, d);
                check (std::abs (d) < 1.0, "Notes between the hum harmonics keep their level (< 1 dB)");
            }
            p.mains = calese::Mains::hz50;
            const auto in50 = testsig::sine (fs, 50.0, 0.01, 1.0);
            check (testsig::rmsDb (run (p, fs, in50), s0, s1) - testsig::rmsDb (in50, s0, s1) < -30.0, "50 Hz mode removes 50 Hz hum");
            p.dehum = 50.0; p.mains = calese::Mains::hz60;
            const auto in60 = testsig::sine (fs, 60.0, 0.01, 1.0);
            const double half = testsig::rmsDb (run (p, fs, in60), s0, s1) - testsig::rmsDb (in60, s0, s1);
            std::printf ("     Dehum 50 %%: %.1f dB at 60 Hz\n", half);
            check (std::abs (half + 20.0) < 2.0, "Dehum 50 % = about -20 dB at the hum");
        }
        {
            // Notes with 60 Hz hum at -40 dBFS between them: without Dehum the hum holds the gate open
            auto sig = add (burst (fs, 330.0), testsig::sine (fs, 60.0, 0.01, 1.5));
            calese::Params p; p.strength = 100.0; p.thresholdDb = -45.0;
            const double off = testsig::rmsDb (run (p, fs, sig), q0, q1);
            p.dehum = 100.0;
            const double onDb = testsig::rmsDb (run (p, fs, sig), q0, q1);
            std::printf ("     gap level: Dehum off %.1f dB, on %.1f dB\n", off, onDb);
            check (off > -45.0 && onDb < -120.0, "With Dehum, hum no longer holds the gate open");
        }

        // ---------------- denoise ----------------
        std::printf (" Denoise\n");
        for (auto mode : { calese::DenoiseMode::narrow, calese::DenoiseMode::wide })
        {
            const double xo = calese::crossoverHz (mode);
            const auto   nz = hiss (fs, 1.0, 0.002); // about -54 dBFS
            calese::Params p; p.strength = 0.0; p.thresholdDb = -40.0; p.denoise = 100.0; p.denoiseMode = mode;
            const size_t s0 = (size_t) (0.3 * fs), s1 = (size_t) (1.0 * fs);

            // quiet sustained note near the threshold: the hiss on top goes away, the note stays
            const auto quiet = add (testsig::sine (fs, 110.0, 0.02, 1.0), nz);
            const auto outQ  = run (p, fs, quiet);
            const auto hiIn  = filtered (quiet, melon::Biquad::Type::highpass, fs, xo * 1.5);
            const auto hiOut = filtered (outQ, melon::Biquad::Type::highpass, fs, xo * 1.5);
            const auto loIn  = filtered (quiet, melon::Biquad::Type::lowpass, fs, 400.0);
            const auto loOut = filtered (outQ, melon::Biquad::Type::lowpass, fs, 400.0);
            const double hiD = testsig::rmsDb (hiOut, s0, s1) - testsig::rmsDb (hiIn, s0, s1);
            const double loD = testsig::rmsDb (loOut, s0, s1) - testsig::rmsDb (loIn, s0, s1);
            std::printf ("     %s: hiss above the split %.1f dB, note %.2f dB\n", mode == calese::DenoiseMode::wide ? "Wide" : "Narrow", hiD, loD);
            check (hiD < -18.0, "Quiet note: hiss on top turned down");
            check (std::abs (loD) < 0.5, "Quiet note: the note itself keeps its level");

            // loud playing: the top end is left alone
            const auto loud  = add (testsig::sine (fs, 110.0, 0.5, 1.0), nz);
            const auto outL  = run (p, fs, loud);
            const double hiL = testsig::rmsDb (filtered (outL, melon::Biquad::Type::highpass, fs, xo * 1.5), s0, s1)
                             - testsig::rmsDb (filtered (loud, melon::Biquad::Type::highpass, fs, xo * 1.5), s0, s1);
            std::printf ("     loud note: top end %.2f dB\n", hiL);
            check (std::abs (hiL) < 1.0, "Loud playing: top end untouched");
            check (testsig::allFinite (outQ) && testsig::allFinite (outL), "Finite output");
        }

        // ---------------- learn ----------------
        std::printf (" Learn\n");
        {
            calese::Engine e;
            e.prepare (fs, 1);
            calese::Params p; p.strength = 100.0; p.thresholdDb = -80.0;
            e.setParams (p);
            e.snapToTargets();
            e.requestLearn();
            run (e, hiss (fs, 2.5, 0.001)); // about -60 dBFS
            float db = 0.0f;
            const bool got = e.takeLearnedThreshold (db);
            std::printf ("     learned threshold: %.1f dB\n", db);
            check (got && db > -62.0f && db < -40.0f, "Learn sets the threshold just above the noise floor");
            check (! e.takeLearnedThreshold (db), "The learned value is delivered once");
            p.thresholdDb = db;
            const auto in  = burst (fs, 82.4);
            const auto out = run (p, fs, in);
            check (testsig::rmsDb (out, q0, q1) < -140.0 || testsig::rmsDb (out, q0, q1) - testsig::rmsDb (in, q0, q1) < -80.0,
                   "Learned threshold silences that noise");
            check (std::abs (testsig::rmsDb (out, l0, l1) - testsig::rmsDb (in, l0, l1)) < 0.05, "...and lets the notes through");
        }
    }
    std::printf (failures == 0 ? "\nAll tests passed\n" : "\n%d test(s) FAILED\n", failures);
    return failures == 0 ? 0 : 1;
}
