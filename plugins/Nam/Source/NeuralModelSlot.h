// NeuralModelSlot.h - one loaded neural model (NAM .nam, AIDA-X .aidax or RTNeural .json)
// running through the NeuralAudio engine, with sample-rate conversion when the host rate
// differs from the rate the model was trained at.
//
// Plain C++ (no JUCE). The NeuralAudio headers are only included in the .cpp.
#pragma once

#include "NamLevels.h"
#include "Resampler.h"
#include <memory>
#include <string>

namespace NeuralAudio
{
class NeuralModel;
}

namespace mnam
{
class LoadedModel
{
public:
    ~LoadedModel();

    // Loads a model file. `fallbackRate` is used only if the engine does not report the rate
    // the model was trained at. Returns nullptr and fills `error` on failure.
    // Not real-time safe: call it from a background thread.
    static std::unique_ptr<LoadedModel> load (const std::string& utf8Path, double fallbackRate, std::string& error);

    // Not real-time safe (allocates). Must be called before process().
    void prepare (double hostRate, int maxBlock);
    void reset() { resampler.reset(); }

    // Mono, in place. numSamples <= maxBlock given to prepare().
    void process (float* io, int numSamples);

    int    latencySamples() const { return resampler.latencySamples(); }
    bool   isResampling() const { return resampler.isResampling(); }
    double modelSampleRate() const { return modelRate; }

    // Output level change (dB) that brings the model to a standard loudness (0 if the file has no loudness data),
    // clamped to +-12 dB (NamLevels.h)
    float normalizeDb() const { return normDb; }

    // Calibration data of the capture (NaN when the file has none): dBu at the gear's input / output for 0 dBFS
    float inputLevelDbu() const { return inDbu; }
    float outputLevelDbu() const { return outDbu; }

    // NAM A2 "slimmable" models (architecture SlimmableContainer) hold several sizes of the same capture,
    // e.g. a light 3-channel WaveNet and a full 8-channel one. hasSizes() is false for other models.
    bool hasSizes() const;

    // 0.0 = smallest size, 1.0 = full size; ignored by models without sizes.
    // NOT real-time safe (the engine resets the newly chosen size): never call it from the audio thread.
    // Safe while process() runs on another thread: the engine switches sizes atomically.
    void setSize (float size);

    // Largest block given to the model at once (NeuralAudio's default maximum buffer size)
    static constexpr int kModelChunk = 128;

private:
    LoadedModel() = default;

    NeuralAudio::NeuralModel* model = nullptr;
    ResampledProcessor        resampler;
    double                    modelRate = 48000.0;
    float                     normDb    = 0.0f;
    float                     inDbu     = noLevel();
    float                     outDbu    = noLevel();
};

} // namespace mnam
