// DSP core test (does not need JUCE):  g++ -std=c++17 -O2 -I../Source test_dsp.cpp -o test_dsp
#include "EqDsp.h"
#include <cstdio>
#include <random>

static void evaluate (int n, double fs, const char* name, const double* targets, bool precise)
{
    geq::Design d;
    d.configure (n, fs);
    double g[31];
    d.filterGains (targets, precise, g);
    double maxCenter = 0;
    for (int k = 0; k < n; ++k)
        maxCenter = std::max (maxCenter, std::abs (d.responseDb (g, d.matchFrequency (k)) - targets[k]));
    std::printf ("  %2d bands %-11s %-8s max error at centre frequencies: %5.2f dB\n", n, name,
                 precise ? "precise" : "simple", maxCenter);
}

int main()
{
    const double fs = 48000;
    std::mt19937 rng (1);
    std::uniform_real_distribution<double> u (-12, 12);

    for (int n : { 7, 10, 31 })
    {
        const double r = geq::sliderRangeDb (n); // 15 dB for GE-7, 12 dB otherwise
        std::uniform_real_distribution<double> ur (-r, r);
        double allUp[31], zig[31], rnd[31];
        for (int i = 0; i < 31; ++i) { allUp[i] = r; zig[i] = (i % 2 ? r : -r); rnd[i] = ur (rng); }
        for (bool p : { false, true })
        {
            evaluate (n, fs, n == 7 ? "all +15" : "all +12", allUp, p);
            evaluate (n, fs, "zigzag", zig, p);
            evaluate (n, fs, "random", rnd, p);
        }
    }

    // GE-7 top band is a treble shelf: flat below, close to full gain at the top of the range
    {
        geq::Design d;
        d.configure (7, fs);
        double s[7] = { 0, 0, 0, 0, 0, 0, 15 }, g[31];
        d.filterGains (s, false, g);
        std::printf ("\n  GE-7 6.4k shelf at +15: %+.1f dB @ 1 kHz, %+.1f dB @ 6.4 kHz, %+.1f dB @ 16 kHz\n",
                     d.responseDb (g, 1000), d.responseDb (g, 6400), d.responseDb (g, 16000));
    }

    // Engine test: mode switching and stability
    geq::Engine e;
    e.prepare (fs, 2, 10);
    double t[31];
    for (int i = 0; i < 31; ++i) t[i] = u (rng);
    e.setTargets (10, t, true);
    e.snapToTargets();
    std::vector<float> l (4800), r (4800);
    float* ch[2] = { l.data(), r.data() };
    double peak = 0;
    bool finite = true;
    for (int blk = 0; blk < 200; ++blk)
    {
        for (size_t i = 0; i < l.size(); ++i) l[i] = r[i] = (float) std::sin (0.05 * (double) i);
        e.setTargets (blk < 50 ? 10 : (blk < 120 ? 7 : 31), t, true);
        e.process (ch, 2, (int) l.size());
        for (float v : l) { finite &= std::isfinite (v); peak = std::max (peak, (double) std::abs (v)); }
    }
    std::printf ("\nEngine (10 -> 7 -> 31 bands): active bands after switching = %d, finite output = %s, peak = %.2f\n",
                 e.activeBands(), finite ? "yes" : "NO", peak);
    return (finite && e.activeBands() == 31) ? 0 : 1;
}
