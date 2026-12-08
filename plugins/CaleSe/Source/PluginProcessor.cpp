#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "FactoryPresets.h"

CaleSeProcessor::CaleSeProcessor() : ProcessorBase (createParameterLayout(), 0.0)
{
    presets.keepOutOfPresets ("mains"); // the mains frequency belongs to the player's country, not to the sound
    presets.setFactoryPresets (calese::factoryPresets());
}

melon::params::Layout CaleSeProcessor::createParameterLayout()
{
    using namespace melon::params;
    Layout l;

    addFloat (l, "threshold", "Threshold", (float) calese::kMinThresholdDb, (float) calese::kMaxThresholdDb, -55.0f, "dB", 1);
    addPercent (l, "strength", "Strength", 80.0f);
    addFloat (l, "release", "Release", 10.0f, 1000.0f, 100.0f, "ms", 0, 120.0f);
    addPercent (l, "dehum", "Dehum", 0.0f);
    addPercent (l, "denoise", "Denoise", 0.0f);
    addChoice (l, "mains", "Mains", { "60 Hz", "50 Hz" }, 0);
    addChoice (l, "denoisemode", "Denoise Mode", { "Narrow", "Wide" }, 0);
    addOutputAndBypass (l);
    return l;
}

calese::Params CaleSeProcessor::currentParams() const
{
    calese::Params p;
    p.thresholdDb = value ("threshold");
    p.strength    = value ("strength");
    p.releaseMs   = value ("release");
    p.dehum       = value ("dehum");
    p.denoise     = value ("denoise");
    p.mains       = (calese::Mains) choice ("mains");
    p.denoiseMode = (calese::DenoiseMode) choice ("denoisemode");
    p.outputDb    = value ("output");
    p.bypassed    = flag ("bypass");
    return p;
}

void CaleSeProcessor::prepareDsp (double sampleRate, int, int numChannels)
{
    engine.prepare (sampleRate, numChannels);
    engine.setParams (currentParams());
    engine.snapToTargets();
}

void CaleSeProcessor::processDsp (float* const* data, int numChannels, int numSamples)
{
    engine.setParams (currentParams());
    engine.process (data, numChannels, numSamples);
}

juce::AudioProcessorEditor* CaleSeProcessor::createEditor() { return new CaleSeEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new CaleSeProcessor(); }
