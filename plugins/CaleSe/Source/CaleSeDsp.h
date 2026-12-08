// CaleSeDsp.h - Melon Cale-se DSP core, plain C++ (no JUCE) so it can be tested on its own.
//
// A DI de-noiser for guitar and bass ("cale-se" = "shut up" in Portuguese). It goes FIRST in
// the chain, on the clean DI, before any drive, amp sim or NAM model: there the gap between
// playing and noise is still large, so the noise can be removed before the gain amplifies it.
//
//   in ─► Dehum ─┬─► Denoise (dynamic high band) ─► × gate gain ─► Output ─► out
//    (mains      │          ▲                           ▲
//     notches)   └─► detector ──┴── level vs Threshold ──┴── open/close (hysteresis) ─► attack / hold / release
//
//  • Dehum: narrow notches (about 4 Hz wide) on the mains frequency (60 or 50 Hz) and its first
//    12 harmonics. They take the hum and buzz out without thinning the low notes. The detector
//    has its own, wider notches (they settle faster), so hum alone cannot hold the gate open.
//  • Gate / expander: Threshold, Strength (how far the noise is turned down: 100 % = silence,
//    less = a natural, quieter floor) and Release. Fixed: 0.3 ms attack (keeps the pick),
//    4 dB hysteresis, 25 ms hold and a peak-holding detector, so decaying notes don't stutter.
//  • Denoise: a zero-latency Linkwitz-Riley split (Narrow = above 5 kHz, Wide = above 2 kHz).
//    The high band is turned down as the playing level falls towards the threshold, where
//    hiss is most audible, so chords keep their sustain while the fizz on top disappears.
//  • Learn: listens to 2 s of the noise floor (strings muted) and sets the threshold just above it.
//
// Both channels share one detector (stereo-linked). No lookahead and no FFT: zero latency.
#pragma once

#include "MelonDsp.h"
#include <array>
#include <atomic>

namespace calese
{
enum class Mains { hz60, hz50 };
enum class DenoiseMode { narrow, wide };

constexpr int    kMaxChannels     = 2;
constexpr int    kHumHarmonics    = 12;     // 60 .. 720 Hz (or 50 .. 600 Hz)
constexpr double kHumBandwidthHz  = 4.0;    // width of every notch: leaves the notes alone
constexpr double kDetHumBandwidthHz = 10.0; // the detector's own notches: wider, so they stop ringing sooner
constexpr double kMaxRangeDb      = 90.0;   // Strength 100 % = fully silent
constexpr double kHysteresisDb    = 4.0;    // closes 4 dB below the threshold
constexpr double kAttackMs        = 0.3;
constexpr double kHoldMs          = 25.0;
constexpr double kPeakHoldMs      = 17.0;   // covers one cycle of a 7-string low B
constexpr double kFollowerDecayMs = 5.0;
constexpr double kRefresh         = 0.7079; // -3 dB: a decaying note's next peak re-arms the peak hold
constexpr double kSmoothingMs     = 20.0;
constexpr double kDetHighPassHz   = 50.0;
constexpr double kDetLowPassHz    = 5000.0;

constexpr double kNarrowHz        = 5000.0;
constexpr double kWideHz          = 2000.0;
constexpr double kDenoiseMaxDb    = 36.0;   // Denoise 100 %: the high band goes down up to 36 dB
constexpr double kDenoiseWindowDb = 30.0;   // from 30 dB above the threshold down to the threshold
constexpr double kDenoiseAttackMs = 1.0;
constexpr double kDenoiseReleaseMs = 50.0;

constexpr double kLearnSeconds    = 2.0;
constexpr double kLearnMarginDb   = 6.0;    // threshold = loudest noise peak + 6 dB
constexpr double kMinThresholdDb  = -90.0, kMaxThresholdDb = -10.0;

struct Params
{
    double      thresholdDb = -55.0;
    double      strength    = 80.0;  // %
    double      releaseMs   = 100.0;
    double      dehum       = 0.0;   // %
    double      denoise     = 0.0;   // %
    Mains       mains       = Mains::hz60;
    DenoiseMode denoiseMode = DenoiseMode::narrow;
    double      outputDb    = 0.0;
    bool        bypassed    = false;
};

// How far the gate turns the noise down (dB, positive)
inline double rangeDb (double strength) { return std::clamp (strength, 0.0, 100.0) * 0.01 * kMaxRangeDb; }

// Notch depth for a Dehum value: 0 % = off, 50 % = -20 dB at the hum, 100 % = full notch
inline double humDepth (double dehum)
{
    if (dehum <= 0.0)   return 0.0;
    if (dehum >= 99.95) return 1.0;
    return 1.0 - melon::dbToGain (-0.4 * dehum);
}

inline double mainsHz (Mains m) { return m == Mains::hz50 ? 50.0 : 60.0; }
inline double crossoverHz (DenoiseMode m) { return m == DenoiseMode::wide ? kWideHz : kNarrowHz; }

// Values for the editor (written by the audio thread, read by the UI)
struct Meters
{
    std::atomic<float> inputDb { -120.0f };    // detector level (peak since the last read)
    std::atomic<float> grDb { 0.0f };          // gate gain reduction (<= 0)
    std::atomic<float> denoiseGrDb { 0.0f };   // high-band reduction (<= 0)
    std::atomic<bool>  open { false };
    std::atomic<float> learnProgress { -1.0f }; // 0..1 while learning, -1 otherwise

    float takeInput() { return inputDb.exchange (-120.0f); }
};

//==============================================================================
class Engine
{
public:
    void prepare (double sampleRate, int numChannels)
    {
        fs       = sampleRate;
        channels = std::clamp (numChannels, 1, kMaxChannels);
        for (auto* s : { &outGain, &active, &humAmount, &denoiseOn })
            s->prepare (fs, kSmoothingMs);
        for (auto& c : ch)
        {
            c.detHp.set (melon::Biquad::Type::highpass, fs, kDetHighPassHz, 0.707);
            c.detLp.set (melon::Biquad::Type::lowpass, fs, std::min (kDetLowPassHz, 0.45 * fs), 0.707);
        }
        peakHoldN     = (int) (kPeakHoldMs * 0.001 * fs);
        followerDecay = std::exp (-1.0 / (kFollowerDecayMs * 0.001 * fs));
        dnAttack      = 1.0 - std::exp (-1.0 / (kDenoiseAttackMs * 0.001 * fs));
        dnRelease     = 1.0 - std::exp (-1.0 / (kDenoiseReleaseMs * 0.001 * fs));
        updateHum();
        updateCrossover();
        reset();
    }

    void reset()
    {
        for (auto& c : ch)
        {
            c.detHp.reset(); c.detLp.reset();
            for (auto& b : c.hum) b.reset();
            for (auto& b : c.detHum) b.reset();
            for (auto& b : c.lo)  b.reset();
            for (auto& b : c.hi)  b.reset();
        }
        follower = 0.0; grDb = -rangeDb (params.strength); dnGrDb = 0.0;
        holdLeft = 0; peakLeft = 0; open = false;
    }

    void setParams (const Params& p)
    {
        const bool humChanged = p.mains != params.mains;
        const bool xoChanged  = p.denoiseMode != params.denoiseMode;
        params = p;
        if (humChanged) updateHum();
        if (xoChanged)  updateCrossover();
        outGain.setTarget (melon::dbToGain (p.outputDb));
        active.setTarget (p.bypassed ? 0.0 : 1.0);
        humAmount.setTarget (humDepth (p.dehum));
        denoiseOn.setTarget (p.denoise > 0.0 ? 1.0 : 0.0);
    }

    void snapToTargets()
    {
        for (auto* s : { &outGain, &active, &humAmount, &denoiseOn })
            s->snap();
    }

    // Learn: any thread may ask; the audio thread listens for kLearnSeconds and then
    // publishes a threshold that takeLearnedThreshold() returns once.
    void requestLearn() { learnRequest.store (true); }
    bool takeLearnedThreshold (float& db)
    {
        if (! learnReady.exchange (false))
            return false;
        db = learnedDb.load();
        return true;
    }

    void process (float* const* data, int numChannels, int numSamples)
    {
        const int    nch      = std::min (numChannels, channels);
        const double range    = rangeDb (params.strength);
        const double openThr  = melon::dbToGain (params.thresholdDb);
        const double closeThr = melon::dbToGain (params.thresholdDb - kHysteresisDb);
        const double atkStep  = std::max (range, 1.0) / std::max (1.0, kAttackMs * 0.001 * fs);
        const double relStep  = std::max (range, 1.0) / std::max (1.0, std::max (10.0, params.releaseMs) * 0.001 * fs);
        const int    holdN    = (int) (kHoldMs * 0.001 * fs);
        const double dnRange  = std::clamp (params.denoise, 0.0, 100.0) * 0.01 * kDenoiseMaxDb;
        const bool   mute     = range >= kMaxRangeDb - 1e-6;
        double       blockPeak = 0.0;

        if (learnRequest.exchange (false))
        {
            learnLeft  = (int) (kLearnSeconds * fs);
            learnTotal = learnLeft;
            learnMax   = 0.0;
        }

        for (int n = 0; n < numSamples; ++n)
        {
            const double hd = humAmount.next(), dn = denoiseOn.next();
            const double og = outGain.next(),   on = active.next();

            // --- dehum + detector ---
            std::array<double, kMaxChannels> x {}, lo {}, hi {};
            double pk = 0.0;
            for (int c = 0; c < nch; ++c)
            {
                auto& s = ch[(size_t) c];
                x[(size_t) c] = data[c][n];
                // cascade of notches: each one is x - depth * band-pass(x), exact at its centre
                double h = x[(size_t) c];
                for (auto& b : s.hum)
                    h -= hd * b.process (h);
                // the detector hears the signal without hum (its own, faster notches)
                double d = x[(size_t) c];
                for (auto& b : s.detHum)
                    d -= hd * b.process (d);
                pk = std::max (pk, std::abs (s.detLp.process (s.detHp.process (d))));

                // Linkwitz-Riley 4th-order split (low + high = all-pass, flat magnitude)
                lo[(size_t) c] = s.lo[1].process (s.lo[0].process (h));
                hi[(size_t) c] = s.hi[1].process (s.hi[0].process (h));
                if (dn < 1e-9) // Denoise off: plain signal, no crossover phase
                {
                    lo[(size_t) c] = h;
                    hi[(size_t) c] = 0.0;
                }
                else if (dn < 1.0 - 1e-9) // fading Denoise in or out
                {
                    lo[(size_t) c] = h + dn * (lo[(size_t) c] - h);
                    hi[(size_t) c] = dn * hi[(size_t) c];
                }
            }

            // --- peak-holding, stereo-linked follower ---
            if (pk > follower)
            {
                follower = pk;
                peakLeft = peakHoldN;
            }
            else if (pk > follower * kRefresh)
                peakLeft = peakHoldN;
            else if (peakLeft > 0)
                --peakLeft;
            else
                follower *= followerDecay;
            blockPeak = std::max (blockPeak, follower);

            if (learnLeft > 0)
            {
                learnMax = std::max (learnMax, follower);
                if (--learnLeft == 0)
                {
                    const double db = melon::gainToDb (learnMax) + kLearnMarginDb;
                    learnedDb.store ((float) std::clamp (db, kMinThresholdDb, kMaxThresholdDb));
                    learnReady.store (true);
                }
            }

            // --- gate: open / close with hysteresis and hold ---
            if (follower > (open ? closeThr : openThr))
            {
                open     = true;
                holdLeft = holdN;
            }
            else if (holdLeft > 0)
                --holdLeft;
            else
                open = false;

            grDb = open ? std::min (0.0, grDb + atkStep) : std::max (-range, grDb - relStep);
            grDb = std::max (grDb, -range); // Strength turned down while closed
            const double gain = (mute && grDb <= -range + 1e-9) ? 0.0 : melon::dbToGain (grDb);

            // --- denoise: the high band follows the level's distance to the threshold ---
            const double levelDb = melon::gainToDb (follower);
            const double depth   = std::clamp ((params.thresholdDb + kDenoiseWindowDb - levelDb) / kDenoiseWindowDb, 0.0, 1.0);
            const double target  = -dnRange * depth;
            dnGrDb += (target > dnGrDb ? dnAttack : dnRelease) * (target - dnGrDb);
            const double hiGain = melon::dbToGain (dnGrDb);

            for (int c = 0; c < nch; ++c)
            {
                const double y = (lo[(size_t) c] + hiGain * hi[(size_t) c]) * gain * og;
                data[c][n]     = (float) (x[(size_t) c] + on * (y - x[(size_t) c]));
            }
        }

        const float inDb = (float) melon::gainToDb (blockPeak);
        if (inDb > meters.inputDb.load (std::memory_order_relaxed))
            meters.inputDb.store (inDb, std::memory_order_relaxed);
        meters.grDb.store ((float) grDb, std::memory_order_relaxed);
        meters.denoiseGrDb.store (params.denoise > 0.0 ? (float) dnGrDb : 0.0f, std::memory_order_relaxed);
        meters.open.store (open, std::memory_order_relaxed);
        meters.learnProgress.store (learnLeft > 0 ? 1.0f - (float) learnLeft / (float) std::max (1, learnTotal) : -1.0f,
                                    std::memory_order_relaxed);
    }

    Meters& meterValues() { return meters; }
    double  currentGainReductionDb() const { return grDb; }
    double  currentDenoiseDb() const { return dnGrDb; }
    bool    isOpen() const { return open; }
    bool    isLearning() const { return learnLeft > 0; }

private:
    struct Channel
    {
        melon::Biquad detHp, detLp;
        std::array<melon::Biquad, kHumHarmonics> hum, detHum;
        std::array<melon::Biquad, 2> lo, hi;
    };

    void updateHum()
    {
        const double f0 = mainsHz (params.mains);
        for (auto& c : ch)
            for (int k = 0; k < kHumHarmonics; ++k)
            {
                const double f = f0 * (k + 1); // at most 720 Hz: far below Nyquist at any audio rate
                c.hum[(size_t) k].set (melon::Biquad::Type::bandpass, fs, f, f / kHumBandwidthHz);
                c.detHum[(size_t) k].set (melon::Biquad::Type::bandpass, fs, f, f / kDetHumBandwidthHz);
            }
    }

    void updateCrossover()
    {
        const double f = std::min (crossoverHz (params.denoiseMode), 0.4 * fs);
        for (auto& c : ch)
            for (int i = 0; i < 2; ++i)
            {
                c.lo[(size_t) i].set (melon::Biquad::Type::lowpass, fs, f, 0.70710678);
                c.hi[(size_t) i].set (melon::Biquad::Type::highpass, fs, f, 0.70710678);
            }
    }

    double fs = 48000.0, follower = 0.0, followerDecay = 0.999, grDb = 0.0, dnGrDb = 0.0;
    double dnAttack = 0.02, dnRelease = 0.0004;
    int    channels = 2, holdLeft = 0, peakLeft = 0, peakHoldN = 800;
    bool   open = false;
    Params params;
    std::array<Channel, kMaxChannels> ch;
    melon::Smoother outGain, active, humAmount, denoiseOn;
    Meters meters;

    // Learn
    std::atomic<bool>  learnRequest { false }, learnReady { false };
    std::atomic<float> learnedDb { -60.0f };
    int    learnLeft = 0, learnTotal = 1;
    double learnMax = 0.0;
};

} // namespace calese
