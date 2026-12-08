#pragma once

#include <MelonProcessorBase.h>
#include "CaleSeDsp.h"

class CaleSeProcessor : public melon::ProcessorBase
{
public:
    CaleSeProcessor();

    juce::AudioProcessorEditor* createEditor() override;
    static melon::params::Layout createParameterLayout();

    calese::Params  currentParams() const;
    calese::Meters& meters() { return engine.meterValues(); }

    // Learn: listen to the noise floor, then set Threshold (called from the editor)
    void startLearn() { engine.requestLearn(); }
    bool takeLearnedThreshold (float& db) { return engine.takeLearnedThreshold (db); }

protected:
    void prepareDsp (double sampleRate, int maxBlock, int numChannels) override;
    void processDsp (float* const* data, int numChannels, int numSamples) override;

private:
    calese::Engine engine;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CaleSeProcessor)
};
