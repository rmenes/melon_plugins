// FactoryPresets.h - Melon Cale-se factory presets.
// Built into the plugin and read-only. Values are in real units (as shown in the host);
// anything not listed uses its default value. "Default" is added automatically as preset 0.
// Mains (60 / 50 Hz) is kept out of every preset: it follows the player's country.
#pragma once

#include <MelonPresets.h>

namespace calese
{
inline std::vector<melon::FactoryPreset> factoryPresets()
{
    // Threshold in dB, Release in ms, Strength / Dehum / Denoise in %, Denoise Mode: 0 Narrow, 1 Wide.
    return {
        { "High-Gain Rhythm",  { { "threshold", -55.0f }, { "strength", 90.0f },  { "release", 80.0f },  { "dehum", 60.0f },  { "denoise", 40.0f }, { "denoisemode", 0 } } },
        { "Djent Tight",       { { "threshold", -50.0f }, { "strength", 100.0f }, { "release", 30.0f },  { "dehum", 50.0f },  { "denoise", 30.0f }, { "denoisemode", 0 } } },
        { "Lead Sustain",      { { "threshold", -66.0f }, { "strength", 65.0f },  { "release", 300.0f }, { "dehum", 60.0f },  { "denoise", 60.0f }, { "denoisemode", 1 } } },
        { "Single Coil Buzz",  { { "threshold", -60.0f }, { "strength", 80.0f },  { "release", 150.0f }, { "dehum", 100.0f }, { "denoise", 50.0f }, { "denoisemode", 0 } } },
        { "Humbucker Chug",    { { "threshold", -54.0f }, { "strength", 95.0f },  { "release", 60.0f },  { "dehum", 40.0f },  { "denoise", 30.0f }, { "denoisemode", 0 } } },
        { "Clean Hum Fix",     { { "threshold", -75.0f }, { "strength", 40.0f },  { "release", 400.0f }, { "dehum", 80.0f },  { "denoise", 30.0f }, { "denoisemode", 1 } } },
        { "Hum Only",          { { "threshold", -90.0f }, { "strength", 0.0f },   { "dehum", 100.0f } } },
        { "Hiss Only",         { { "threshold", -60.0f }, { "strength", 0.0f },   { "denoise", 70.0f }, { "denoisemode", 1 } } },
        { "Doom Ring-Out",     { { "threshold", -64.0f }, { "strength", 75.0f },  { "release", 600.0f }, { "dehum", 70.0f },  { "denoise", 50.0f }, { "denoisemode", 1 } } },
        { "Extreme Noise",     { { "threshold", -46.0f }, { "strength", 100.0f }, { "release", 100.0f }, { "dehum", 100.0f }, { "denoise", 80.0f }, { "denoisemode", 1 } } },
    };
}
} // namespace calese
