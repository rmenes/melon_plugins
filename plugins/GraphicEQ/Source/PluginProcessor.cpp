#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "FactoryPresets.h"

GraphicEqProcessor::GraphicEqProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createParameterLayout())
{
    presets.setFactoryPresets (geq::factoryPresets());

    modeParam    = apvts.getRawParameterValue ("mode");
    preciseParam = apvts.getRawParameterValue ("precise");
    outputParam  = apvts.getRawParameterValue ("output");
    bypassParam  = apvts.getRawParameterValue ("bypass");
    level7Param  = apvts.getRawParameterValue ("level7");

    for (int i = 0; i < 7; ++i)
        bands7[(size_t) i] = apvts.getRawParameterValue (bandParamId (7, i));
    for (int i = 0; i < 10; ++i)
        bands10[(size_t) i] = apvts.getRawParameterValue (bandParamId (10, i));
    for (int i = 0; i < 31; ++i)
        bands31[(size_t) i] = apvts.getRawParameterValue (bandParamId (31, i));
}

juce::String GraphicEqProcessor::bandParamId (int numBands, int index)
{
    const juce::String prefix = numBands == 31 ? "b31_" : (numBands == 7 ? "b7_" : "b10_");
    return prefix + juce::String (index);
}

juce::AudioProcessorValueTreeState::ParameterLayout GraphicEqProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "mode", 1 }, "Bands", juce::StringArray { "10 bands", "31 bands", "7 bands (GE-7)" },
        2)); // default: GE-7, the lightest layout (good for Melon Pedal)

    layout.add (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "precise", 1 }, "Precise mode", true));

    auto dbAttributes = juce::AudioParameterFloatAttributes()
                            .withLabel ("dB")
                            .withStringFromValueFunction ([] (float v, int) {
                                return (v > 0.0f ? "+" : "") + juce::String (v, 1) + " dB";
                            });

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "output", 1 }, "Output gain",
        juce::NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f, dbAttributes));

    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "bypass", 1 }, "Bypass", false));

    for (int n : { 10, 31, 7 })
    {
        const float r     = (float) geq::sliderRangeDb (n); // GE-7: +/-15 dB, others: +/-12 dB
        const auto  range = juce::NormalisableRange<float> (-r, r, 0.1f);
        const int   hint  = n == 7 ? 2 : 1;                 // GE-7 parameters were added in version 2

        const auto& freqs = geq::bandFrequencies (n);
        auto group = std::make_unique<juce::AudioProcessorParameterGroup> (
            "bands" + juce::String (n), juce::String (n) + " bands" + (n == 7 ? " (GE-7)" : ""), " | ");

        for (int i = 0; i < n; ++i)
        {
            const auto name = juce::String (n) + "b " + juce::String (geq::frequencyLabel (freqs[(size_t) i])) + " Hz";
            group->addChild (std::make_unique<juce::AudioParameterFloat> (
                juce::ParameterID { bandParamId (n, i), hint }, name, range, 0.0f, dbAttributes));
        }

        // GE-7 Level slider: boosts or cuts the overall signal, like on the pedal
        if (n == 7)
            group->addChild (std::make_unique<juce::AudioParameterFloat> (
                juce::ParameterID { "level7", 2 }, "7b Level", range, 0.0f, dbAttributes));

        layout.add (std::move (group));
    }

    return layout;
}

int GraphicEqProcessor::currentNumBands() const
{
    switch (juce::roundToInt (modeParam->load())) // choice index: 0 = 10 bands, 1 = 31 bands, 2 = GE-7
    {
        case 1:  return 31;
        case 2:  return 7;
        default: return 10;
    }
}

double GraphicEqProcessor::outputGainDb (int numBands) const
{
    // the GE-7 Level slider only applies in 7-band mode
    return (double) outputParam->load() + (numBands == 7 ? (double) level7Param->load() : 0.0);
}
bool GraphicEqProcessor::isPrecise() const { return preciseParam->load() > 0.5f; }

void GraphicEqProcessor::readSliderValues (int numBands, double* out) const
{
    for (int i = 0; i < numBands; ++i)
    {
        if (numBands == 31)     out[i] = (double) bands31[(size_t) i]->load();
        else if (numBands == 7) out[i] = (double) bands7[(size_t) i]->load();
        else                    out[i] = (double) bands10[(size_t) i]->load();
    }
}

void GraphicEqProcessor::prepareToPlay (double sampleRate, int)
{
    lastSampleRate = sampleRate;
    const int n = currentNumBands();
    engine.prepare (sampleRate, getTotalNumOutputChannels(), n);

    double values[geq::kMaxBands] {};
    readSliderValues (n, values);
    engine.setTargets (n, values, isPrecise());
    engine.setOutputGainDb (outputGainDb (n));
    engine.snapToTargets();
}

bool GraphicEqProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return out == layouts.getMainInputChannelSet();
}

void GraphicEqProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numIn  = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    for (int ch = numIn; ch < numOut; ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    if (bypassParam->load() > 0.5f)
        return;

    const int n = currentNumBands();
    double values[geq::kMaxBands] {};
    readSliderValues (n, values);
    engine.setTargets (n, values, isPrecise());
    engine.setOutputGainDb (outputGainDb (n));

    engine.process (buffer.getArrayOfWritePointers(), juce::jmin (numIn, numOut), buffer.getNumSamples());
}

juce::AudioProcessorParameter* GraphicEqProcessor::getBypassParameter() const
{
    return apvts.getParameter ("bypass");
}

void GraphicEqProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
    {
        presets.writeState (*xml);
        copyXmlToBinary (*xml, destData);
    }
}

void GraphicEqProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto presetInfo = presets.extractState (*xml);
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            presets.restoreState (presetInfo.get());
        }
}

juce::AudioProcessorEditor* GraphicEqProcessor::createEditor()
{
    return new GraphicEqEditor (*this);
}

// Entry point required by JUCE
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new GraphicEqProcessor();
}
