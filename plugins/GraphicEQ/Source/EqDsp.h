// EqDsp.h - graphic equalizer DSP core (plain C++17, no JUCE dependency)
//
// - ISO octave bands (10 bands), third-octave bands (31 bands), or the seven
//   guitar bands of the Boss GE-7 pedal (100 Hz - 6.4 kHz, +/-15 dB)
// - Peaking biquad filters (RBJ / Audio EQ Cookbook formulas); in GE-7 mode the
//   6.4 kHz band is a high shelf, like on the pedal
// - "Precise" mode: compensates for the interaction between neighbouring bands so the
//   resulting curve passes through the slider values (interaction-matrix method,
//   inspired by Liski & Valimaki, "The Quest for the Best Graphic Equalizer", 2017)
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdio>
#include <string>
#include <vector>

namespace geq
{
constexpr int    kMaxBands          = 31;
constexpr double kPi                = 3.14159265358979323846;
constexpr double kSliderRangeDb     = 12.0;  // slider range: +/-12 dB (10 and 31 bands)
constexpr double kGe7RangeDb        = 15.0;  // GE-7 slider range: +/-15 dB (bands and Level)
constexpr double kMaxFilterGainDb   = 30.0;  // internal filter gain limit in precise mode
constexpr double kPrototypeGainDb   = 12.0;  // gain used to measure band interaction

// Supported layouts: 7 (GE-7), 10 (octave) and 31 (third-octave). Anything else means 10.
inline int validBands (int numBands) { return numBands == 31 || numBands == 7 ? numBands : 10; }

inline double sliderRangeDb (int numBands) { return validBands (numBands) == 7 ? kGe7RangeDb : kSliderRangeDb; }

inline const std::vector<double>& bandFrequencies (int numBands)
{
    static const std::vector<double> f7  { 100, 200, 400, 800, 1600, 3200, 6400 };
    static const std::vector<double> f10 { 31.5, 63, 125, 250, 500, 1000, 2000, 4000, 8000, 16000 };
    static const std::vector<double> f31 { 20, 25, 31.5, 40, 50, 63, 80, 100, 125, 160, 200, 250, 315, 400, 500, 630,
                                           800, 1000, 1250, 1600, 2000, 2500, 3150, 4000, 5000, 6300, 8000, 10000,
                                           12500, 16000, 20000 };
    switch (validBands (numBands))
    {
        case 7:  return f7;
        case 31: return f31;
        default: return f10;
    }
}

inline std::string frequencyLabel (double f)
{
    char buf[16];
    if (f < 1000.0)
        std::snprintf (buf, sizeof (buf), "%g", f);
    else
        std::snprintf (buf, sizeof (buf), "%gk", f / 1000.0);
    return buf;
}

// Q of a peaking filter with a bandwidth of "bw" octaves
inline double qFromBandwidth (double bwOctaves)
{
    const double p = std::pow (2.0, bwOctaves);
    return std::sqrt (p) / (p - 1.0);
}

inline double bandQ (int numBands) { return qFromBandwidth (validBands (numBands) == 31 ? 1.0 / 3.0 : 1.0); }

enum class BandType { peaking, highShelf };

// GE-7: the top slider (6.4 kHz) is a treble shelf; every other band is a peaking filter
inline BandType bandType (int numBands, int index)
{
    return (validBands (numBands) == 7 && index == 6) ? BandType::highShelf : BandType::peaking;
}

struct Coeffs
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
};

inline Coeffs peaking (double freq, double q, double gainDb, double fs)
{
    freq = std::min (freq, 0.45 * fs);
    const double A     = std::pow (10.0, gainDb / 40.0);
    const double w0    = 2.0 * kPi * freq / fs;
    const double cw    = std::cos (w0);
    const double alpha = std::sin (w0) / (2.0 * q);
    const double a0    = 1.0 + alpha / A;

    Coeffs c;
    c.b0 = (1.0 + alpha * A) / a0;
    c.b1 = (-2.0 * cw) / a0;
    c.b2 = (1.0 - alpha * A) / a0;
    c.a1 = (-2.0 * cw) / a0;
    c.a2 = (1.0 - alpha / A) / a0;
    return c;
}

// RBJ high shelf with shelf slope S = 1; "freq" is the midpoint of the transition
inline Coeffs highShelf (double freq, double gainDb, double fs)
{
    freq = std::min (freq, 0.45 * fs);
    const double A     = std::pow (10.0, gainDb / 40.0);
    const double w0    = 2.0 * kPi * freq / fs;
    const double cw    = std::cos (w0);
    const double alpha = std::sin (w0) / 2.0 * std::sqrt (2.0); // S = 1
    const double sA    = 2.0 * std::sqrt (A) * alpha;
    const double a0    = (A + 1.0) - (A - 1.0) * cw + sA;

    Coeffs c;
    c.b0 = A * ((A + 1.0) + (A - 1.0) * cw + sA) / a0;
    c.b1 = -2.0 * A * ((A - 1.0) + (A + 1.0) * cw) / a0;
    c.b2 = A * ((A + 1.0) + (A - 1.0) * cw - sA) / a0;
    c.a1 = 2.0 * ((A - 1.0) - (A + 1.0) * cw) / a0;
    c.a2 = ((A + 1.0) - (A - 1.0) * cw - sA) / a0;
    return c;
}

inline double magnitudeDb (const Coeffs& c, double freq, double fs)
{
    const double w  = 2.0 * kPi * freq / fs;
    const auto   z1 = std::polar (1.0, -w);
    const auto   z2 = z1 * z1;
    const auto   h  = (c.b0 + c.b1 * z1 + c.b2 * z2) / (1.0 + c.a1 * z1 + c.a2 * z2);
    return 20.0 * std::log10 (std::max (std::abs (h), 1.0e-12));
}

//==============================================================================
// Filter-bank design for a given number of bands and sample rate.
// Does not allocate after configure(), so it is safe to use on the audio thread.
class Design
{
public:
    void configure (int numBands, double sampleRate)
    {
        n     = validBands (numBands);
        fs    = sampleRate;
        q     = bandQ (n);
        freqs = bandFrequencies (n);
        buildInverseInteractionMatrix();
    }

    int    numBands() const { return n; }
    double sampleRate() const { return fs; }
    double frequency (int i) const { return freqs[(size_t) i]; }
    double getQ() const { return q; }
    BandType type (int i) const { return bandType (n, i); }

    // Filter coefficients for band i at the given gain
    Coeffs coeffs (int i, double gainDb) const
    {
        return type (i) == BandType::highShelf ? highShelf (frequency (i), gainDb, fs)
                                               : peaking (frequency (i), q, gainDb, fs);
    }

    // Frequency where band i should reach its slider value: the centre for a peaking band,
    // one octave above the midpoint for a shelf (where it is close to full gain)
    double matchFrequency (int i) const
    {
        return type (i) == BandType::highShelf ? std::min (frequency (i) * 2.0, 0.45 * fs) : frequency (i);
    }

    // Converts slider values (dB) into the actual gain of each filter (dB)
    void filterGains (const double* sliderDb, bool precise, double* out) const
    {
        for (int i = 0; i < n; ++i)
        {
            if (! precise)
            {
                out[i] = sliderDb[i];
                continue;
            }

            double g = 0.0;
            for (int j = 0; j < n; ++j)
                g += inv[(size_t) i][(size_t) j] * sliderDb[j];

            out[i] = std::clamp (g, -kMaxFilterGainDb, kMaxFilterGainDb);
        }
    }

    // Total response (dB) of the filter bank at a given frequency
    double responseDb (const double* filterGainsDb, double freq) const
    {
        double sum = 0.0;
        for (int m = 0; m < n; ++m)
            if (std::abs (filterGainsDb[m]) > 1.0e-6)
                sum += magnitudeDb (coeffs (m, filterGainsDb[m]), freq, fs);
        return sum;
    }

private:
    void buildInverseInteractionMatrix()
    {
        // B[k][m] = normalised response of filter m (at the prototype gain) at the match frequency of band k
        std::array<std::array<double, 2 * kMaxBands>, kMaxBands> a {};
        for (int k = 0; k < n; ++k)
        {
            for (int m = 0; m < n; ++m)
            {
                const auto c = coeffs (m, kPrototypeGainDb);
                a[(size_t) k][(size_t) m] = magnitudeDb (c, matchFrequency (k), fs) / kPrototypeGainDb;
            }
            for (int m = 0; m < n; ++m)
                a[(size_t) k][(size_t) (n + m)] = (k == m) ? 1.0 : 0.0;
        }

        // Gauss-Jordan elimination with partial pivoting
        for (int col = 0; col < n; ++col)
        {
            int pivot = col;
            for (int r = col + 1; r < n; ++r)
                if (std::abs (a[(size_t) r][(size_t) col]) > std::abs (a[(size_t) pivot][(size_t) col]))
                    pivot = r;
            std::swap (a[(size_t) col], a[(size_t) pivot]);

            const double d = a[(size_t) col][(size_t) col];
            for (int c = 0; c < 2 * n; ++c)
                a[(size_t) col][(size_t) c] /= d;

            for (int r = 0; r < n; ++r)
            {
                if (r == col)
                    continue;
                const double f = a[(size_t) r][(size_t) col];
                if (f != 0.0)
                    for (int c = 0; c < 2 * n; ++c)
                        a[(size_t) r][(size_t) c] -= f * a[(size_t) col][(size_t) c];
            }
        }

        for (int r = 0; r < n; ++r)
            for (int c = 0; c < n; ++c)
                inv[(size_t) r][(size_t) c] = a[(size_t) r][(size_t) (n + c)];
    }

    int                 n  = 10;
    double              fs = 44100.0;
    double              q  = 1.414;
    std::vector<double> freqs;
    std::array<std::array<double, kMaxBands>, kMaxBands> inv {};
};

//==============================================================================
// Processing engine: cascade of biquads with gain smoothing
// and click-free mode switching (10 <-> 31 bands).
class Engine
{
public:
    void prepare (double sampleRate, int numChannels, int initialBands)
    {
        fs = sampleRate;
        designs[0].configure (10, fs);
        designs[1].configure (31, fs);
        designs[2].configure (7, fs);
        states.assign ((size_t) std::max (1, numChannels), {});
        active = pending = validBands (initialBands);
        smoothK = 1.0 - std::exp (-(double) kSubBlock / (0.015 * fs));        // ~15 ms
        outK    = 1.0 - std::exp (-1.0 / (0.015 * fs));
        cur.fill (0.0);
        tgt.fill (0.0);
        for (int m = 0; m < kMaxBands; ++m)
            coeffs[(size_t) m] = Coeffs {};
        outGain = outTarget = 1.0;
    }

    void reset()
    {
        for (auto& ch : states)
            for (auto& s : ch)
                s = {};
    }

    // Called every block with the current slider values
    void setTargets (int numBands, const double* sliderDb, bool precise)
    {
        pending = validBands (numBands);

        if (pending != active)
        {
            // first fade the current bank to flat; the switch happens in process()
            tgt.fill (0.0);
            return;
        }

        design (active).filterGains (sliderDb, precise, tgt.data());
    }

    void setOutputGainDb (double db) { outTarget = std::pow (10.0, db / 20.0); }

    // Skips smoothing (used right after prepare)
    void snapToTargets()
    {
        cur = tgt;
        outGain = outTarget;
        for (int m = 0; m < active; ++m)
            coeffs[(size_t) m] = design (active).coeffs (m, cur[(size_t) m]);
    }

    void process (float* const* data, int numChannels, int numSamples)
    {
        numChannels = std::min (numChannels, (int) states.size());

        for (int start = 0; start < numSamples; start += kSubBlock)
        {
            const int len = std::min (kSubBlock, numSamples - start);

            if (pending != active && isFlat())
            {
                active = pending;
                cur.fill (0.0);
                tgt.fill (0.0);
                for (auto& c : coeffs)
                    c = Coeffs {};
                reset();
            }

            updateSmoothing();

            for (int ch = 0; ch < numChannels; ++ch)
            {
                float* x  = data[ch] + start;
                auto&  st = states[(size_t) ch];

                for (int m = 0; m < active; ++m)
                {
                    if (cur[(size_t) m] == 0.0)
                        continue; // a filter at 0 dB is a pass-through

                    const Coeffs& c = coeffs[(size_t) m];
                    State&        s = st[(size_t) m];
                    double z1 = s.z1, z2 = s.z2;

                    for (int i = 0; i < len; ++i)
                    {
                        const double in  = x[i];
                        const double out = c.b0 * in + z1;
                        z1 = c.b1 * in - c.a1 * out + z2;
                        z2 = c.b2 * in - c.a2 * out;
                        x[i] = (float) out;
                    }

                    s.z1 = z1;
                    s.z2 = z2;
                }
            }

            // output gain (per-sample ramp)
            for (int i = 0; i < len; ++i)
            {
                outGain += (outTarget - outGain) * outK;
                for (int ch = 0; ch < numChannels; ++ch)
                    data[ch][start + i] *= (float) outGain;
            }
        }
    }

    int activeBands() const { return active; }
    const Design& design (int numBands) const
    {
        switch (validBands (numBands))
        {
            case 31: return designs[1];
            case 7:  return designs[2];
            default: return designs[0];
        }
    }

private:
    struct State
    {
        double z1 = 0, z2 = 0;
    };

    static constexpr int kSubBlock = 32;

    bool isFlat() const
    {
        for (int m = 0; m < active; ++m)
            if (cur[(size_t) m] != 0.0)
                return false;
        return true;
    }

    void updateSmoothing()
    {
        const Design& d = design (active);
        for (int m = 0; m < active; ++m)
        {
            double& c = cur[(size_t) m];
            const double t = tgt[(size_t) m];
            if (c == t)
                continue;

            c += (t - c) * smoothK;
            if (std::abs (t - c) < 0.02)
                c = t;

            coeffs[(size_t) m] = d.coeffs (m, c);

            if (c == 0.0) // filter is back at 0 dB: switch it off and clear its state
                for (auto& ch : states)
                    ch[(size_t) m] = {};
        }
    }

    double fs      = 44100.0;
    int    active  = 10;
    int    pending = 10;
    double smoothK = 0.1, outK = 0.001;
    double outGain = 1.0, outTarget = 1.0;

    std::array<Design, 3>                   designs;
    std::array<double, kMaxBands>           cur {}, tgt {};
    std::array<Coeffs, kMaxBands>           coeffs {};
    std::vector<std::array<State, kMaxBands>> states;
};

} // namespace geq
