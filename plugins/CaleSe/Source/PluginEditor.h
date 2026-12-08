#pragma once

#include <MelonEditorBase.h>
#include "PluginProcessor.h"

// Status: a gate LED (green = open, red = closed, blue while learning), the input level
// against the threshold, and how much the gate and the Denoise high band are turning down.
class CaleSeDisplay : public juce::Component
{
public:
    void pull (calese::Meters& m, const calese::Params& p);
    void paint (juce::Graphics&) override;

private:
    void drawReductionBar (juce::Graphics&, juce::Rectangle<float>, const juce::String& name, float db, float maxDb,
                           bool enabled);

    calese::Params params;
    float inputDb = -120.0f, peakDb = -120.0f, grDb = 0.0f, denoiseDb = 0.0f, learn = -1.0f;
    int   peakAge = 0;
    bool  open = false;
};

class CaleSeEditor : public melon::EditorBase<CaleSeProcessor>
{
public:
    explicit CaleSeEditor (CaleSeProcessor&);

private:
    void timerCallback() override;
    CaleSeDisplay     display;
    juce::TextButton* learnButton = nullptr;
};
