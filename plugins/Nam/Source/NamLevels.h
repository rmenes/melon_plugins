// NamLevels.h - gain staging of Melon NAM (plain C++, no JUCE, no neural engine), after the
// TONE3000 DIY pedal's levels:
//
//  - Input calibration: a capture with calibration data stores input_level_dbu, the dBu at the gear's
//    input that the recording interface read as 0 dBFS. Feeding the model
//        interface level (dBu at 0 dBFS of *this* interface) - input_level_dbu
//    dB more makes it react like the real gear did. No data: unity.
//  - Calibrated hand-off: a capture that feeds another capture (drive into amp) and stores
//    output_level_dbu is scaled by  output_level_dbu - interface level  dB instead of being normalized,
//    so the second capture is pushed as hard as the real pedal pushed the real amp.
//  - Normalize: the engine's loudness correction (to -18 dB), never more than +-12 dB.
#pragma once

#include <algorithm>
#include <cmath>
#include <limits>
#include <string>

namespace mnam
{
constexpr float kNormalizeClampDb = 12.0f;  // the loudness correction never goes past +-12 dB
constexpr float kDefaultInterfaceDbu = 12.0f; // NeuralAudio's default (and the NAM plugin's)

inline float noLevel() { return std::numeric_limits<float>::quiet_NaN(); }
inline bool  hasLevel (float dbu) { return ! std::isnan (dbu); }

// A metadata value as NeuralAudio keeps it (the JSON text of the value, e.g. "8.2"), or "" -> NaN.
inline float parseLevel (const std::string& text)
{
    if (text.empty() || text == "null")
        return noLevel();
    try
    {
        size_t used = 0;
        const float v = std::stof (text, &used);
        return used > 0 && std::isfinite (v) ? v : noLevel();
    }
    catch (...)
    {
        return noLevel();
    }
}

inline float clampNormalizeDb (float db) { return std::clamp (db, -kNormalizeClampDb, kNormalizeClampDb); }

// dB added at the model's input (on top of the Input knob)
inline float inputCalibrationDb (bool calibrate, float interfaceDbu, float modelInputDbu)
{
    return calibrate && hasLevel (modelInputDbu) ? interfaceDbu - modelInputDbu : 0.0f;
}

// dB applied at the model's output: the calibrated hand-off when it is on and the model has the data,
// else the (clamped) loudness correction when Normalize is on, else 0.
inline float outputLevelDb (bool handoff, bool normalize, float interfaceDbu, float modelOutputDbu, float normalizeDb)
{
    if (handoff && hasLevel (modelOutputDbu))
        return modelOutputDbu - interfaceDbu;
    return normalize ? clampNormalizeDb (normalizeDb) : 0.0f;
}

} // namespace mnam
