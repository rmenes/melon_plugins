// CabDsp.h - the plain-C++ part of Melon Cab (no JUCE): the Low Cut / High Cut filters
// applied to the cabinet sound. The convolution itself is juce::dsp::Convolution in the processor.
#pragma once

#include <MelonDsp.h>
#include <array>
#include <cmath>

namespace cab
{
constexpr double kLowCutOff  = 20.0;    // Low Cut at its minimum: filter off
constexpr double kHighCutOff = 20000.0; // High Cut at its maximum: filter off

// 12 dB/oct high-pass + 12 dB/oct low-pass (Butterworth), one pair per channel.
class CutFilters
{
public:
    static constexpr int kMaxChannels = 2;

    void prepare (double fs)
    {
        sampleRate = fs;
        lowHz = highHz = -1.0; // force a recalculation
        set (kLowCutOff, kHighCutOff);
        reset();
    }
    void reset()
    {
        for (auto& f : hp) f.reset();
        for (auto& f : lp) f.reset();
    }

    void set (double lowCutHz, double highCutHz)
    {
        if (lowCutHz != lowHz)
        {
            lowHz = lowCutHz;
            lowOn = lowCutHz > kLowCutOff + 0.5;
            for (auto& f : hp)
                f.set (melon::Biquad::Type::highpass, sampleRate, lowCutHz, 0.7071);
        }
        if (highCutHz != highHz)
        {
            highHz = highCutHz;
            highOn = highCutHz < kHighCutOff - 1.0 && highCutHz < 0.45 * sampleRate;
            for (auto& f : lp)
                f.set (melon::Biquad::Type::lowpass, sampleRate, highCutHz, 0.7071);
        }
    }

    void process (float* x, int n, int channel)
    {
        if (! lowOn && ! highOn)
            return;
        auto& h = hp[(size_t) channel];
        auto& l = lp[(size_t) channel];
        for (int i = 0; i < n; ++i)
        {
            double v = x[i];
            if (lowOn)  v = h.process (v);
            if (highOn) v = l.process (v);
            x[i] = (float) v;
        }
    }

    double responseDb (double freq) const
    {
        double db = 0.0;
        if (lowOn)  db += hp[0].responseDb (freq, sampleRate);
        if (highOn) db += lp[0].responseDb (freq, sampleRate);
        return db;
    }

private:
    double sampleRate = 48000.0, lowHz = -1.0, highHz = -1.0;
    bool   lowOn = false, highOn = false;
    std::array<melon::Biquad, kMaxChannels> hp, lp;
};

// IR level: scale an impulse response so its mean power response over 100 Hz - 5 kHz (log-spaced) is 0 dB.
// Amp-only and amp + cab presets then sit at the same level, whatever the IR's own level or length
// (JUCE's energy normalization makes long IRs quieter). Stereo IRs: the mean over both channels.
constexpr double kUnityLowHz = 100.0, kUnityHighHz = 5000.0;
constexpr int    kUnityPoints = 48;

// Mean |H(f)|^2 over the band. Direct DFT at kUnityPoints frequencies (an IR of 1 s at 48 kHz: ~2.3 M
// multiply-adds per channel, a few ms, on the loader thread).
inline double bandPower (const float* ir, int length, double sampleRate)
{
    if (ir == nullptr || length <= 0 || sampleRate <= 0.0)
        return 0.0;
    const double hi = std::min (kUnityHighHz, 0.45 * sampleRate);
    double sum = 0.0;
    for (int k = 0; k < kUnityPoints; ++k)
    {
        const double f = kUnityLowHz * std::pow (hi / kUnityLowHz, k / (double) (kUnityPoints - 1));
        const double w = melon::kTwoPi * f / sampleRate;
        // rotate a unit phasor instead of calling cos/sin for every sample
        const double cw = std::cos (w), sw = std::sin (w);
        double c = 1.0, s = 0.0, re = 0.0, im = 0.0;
        for (int n = 0; n < length; ++n)
        {
            re += ir[n] * c;
            im -= ir[n] * s;
            const double c2 = c * cw - s * sw;
            s = s * cw + c * sw;
            c = c2;
            if ((n & 1023) == 1023) // keep the phasor on the unit circle
            {
                const double m = 1.0 / std::sqrt (c * c + s * s);
                c *= m;
                s *= m;
            }
        }
        sum += re * re + im * im;
    }
    return sum / kUnityPoints;
}

// Gain that brings the IR to 0 dB mean power in the band (1 for silence)
inline double unityGain (const float* const* channels, int numChannels, int length, double sampleRate)
{
    double p = 0.0;
    int    used = 0;
    for (int ch = 0; ch < numChannels; ++ch)
        if (channels[ch] != nullptr)
        {
            p += bandPower (channels[ch], length, sampleRate);
            ++used;
        }
    if (used == 0 || p <= 1e-20)
        return 1.0;
    return 1.0 / std::sqrt (p / used);
}

} // namespace cab
