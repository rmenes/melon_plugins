#include "PluginEditor.h"

using namespace melon;

namespace
{
const juce::Colour ledOpen   { 0xff3fb950 }; // green
const juce::Colour ledClosed { 0xfff85149 }; // red
constexpr float kMeterLo = -90.0f, kMeterHi = 0.0f;
} // namespace

void CaleSeDisplay::pull (calese::Meters& m, const calese::Params& p)
{
    params = p;
    const float in = m.takeInput();
    inputDb = in > inputDb ? in : juce::jmax (in, inputDb - 1.5f); // fast up, ~45 dB/s fall
    if (in >= peakDb || ++peakAge > 45)
    {
        peakDb  = in;
        peakAge = 0;
    }
    grDb      = m.grDb.load();
    denoiseDb = m.denoiseGrDb.load();
    open      = m.open.load();
    learn     = m.learnProgress.load();
    repaint();
}

void CaleSeDisplay::drawReductionBar (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& name, float db,
                                      float maxDb, bool enabled)
{
    g.setFont (11.0f);
    g.setColour (colours::dimText);
    g.drawText (name, r.removeFromLeft (52.0f).toNearestInt(), juce::Justification::centredLeft);
    auto value = r.removeFromRight (64.0f);
    g.drawText (enabled ? juce::String (juce::jmax (db, -maxDb), 1) + " dB" : juce::String ("off"), value.toNearestInt(),
                juce::Justification::centredRight);
    auto bar = r.reduced (0.0f, 4.0f);
    g.setColour (colours::background);
    g.fillRoundedRectangle (bar, 2.0f);
    if (enabled && db < -0.05f)
    {
        g.setColour (colours::second); // orange = cut, as in the rest of the series
        g.fillRect (bar.withWidth (bar.getWidth() * juce::jlimit (0.0f, 1.0f, -db / maxDb)));
    }
}

void CaleSeDisplay::paint (juce::Graphics& g)
{
    auto area = drawDisplayPanel (g, getLocalBounds().toFloat(), "Cale-se");
    const bool learning = learn >= 0.0f;

    // --- LED ---
    auto ledArea = area.removeFromLeft (juce::jmin (110.0f, area.getHeight() + 20.0f));
    const float d   = juce::jmin (ledArea.getWidth(), ledArea.getHeight() - 18.0f) * 0.62f;
    const auto  led = juce::Rectangle<float> (d, d).withCentre ({ ledArea.getCentreX(), ledArea.getY() + (ledArea.getHeight() - 18.0f) * 0.5f });
    const auto  colour = params.bypassed ? colours::grid : (learning ? colours::accent : (open ? ledOpen : ledClosed));
    if (! params.bypassed)
    {
        g.setColour (colour.withAlpha (0.18f));
        g.fillEllipse (led.expanded (d * 0.22f));
    }
    g.setGradientFill (juce::ColourGradient (colour.brighter (0.6f), led.getCentreX() - d * 0.2f, led.getCentreY() - d * 0.25f,
                                             colour.darker (0.5f), led.getRight(), led.getBottom(), true));
    g.fillEllipse (led);
    g.setColour (colours::background);
    g.drawEllipse (led, 2.0f);
    g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    g.setColour (params.bypassed ? colours::dimText : colour);
    g.drawText (params.bypassed ? "BYPASSED" : (learning ? "LEARNING" : (open ? "OPEN" : "QUIET")),
                ledArea.removeFromBottom (16.0f).toNearestInt(), juce::Justification::centred);

    area.removeFromLeft (16.0f);

    // --- bottom: info line and the two reduction bars ---
    auto info = area.removeFromBottom (18.0f);
    auto bars = area.removeFromBottom (36.0f);
    area.removeFromBottom (6.0f);
    drawReductionBar (g, bars.removeFromTop (18.0f), "Gate", grDb, (float) calese::kMaxRangeDb, params.strength > 0.0);
    drawReductionBar (g, bars, "Hiss", denoiseDb, (float) calese::kDenoiseMaxDb, params.denoise > 0.0);

    // --- input meter with the threshold ---
    auto scale = area.removeFromBottom (14.0f);
    auto meter = area.withSizeKeepingCentre (area.getWidth(), juce::jmin (24.0f, area.getHeight())).reduced (0.0f, 1.0f);
    auto xForDb = [&] (float db) { return juce::jmap (juce::jlimit (kMeterLo, kMeterHi, db), kMeterLo, kMeterHi, meter.getX(), meter.getRight()); };

    g.setColour (colours::background);
    g.fillRoundedRectangle (meter, 3.0f);
    const float thr = (float) params.thresholdDb;
    const float xIn = xForDb (inputDb), xThr = xForDb (thr);
    g.setColour (colours::dimText.withAlpha (0.55f)); // below the threshold: treated as noise
    g.fillRect (meter.withRight (juce::jmin (xIn, xThr)));
    if (xIn > xThr)
    {
        g.setColour (colours::accent); // above: playing
        g.fillRect (meter.withLeft (xThr).withRight (xIn));
    }
    if (peakDb > kMeterLo)
    {
        g.setColour (colours::text.withAlpha (0.7f));
        g.fillRect (xForDb (peakDb) - 1.0f, meter.getY(), 2.0f, meter.getHeight());
    }
    g.setColour (colours::second);
    g.fillRect (xThr - 1.0f, meter.getY() - 5.0f, 2.0f, meter.getHeight() + 10.0f);
    g.setColour (colours::second.withAlpha (0.35f));
    const float xClose = xForDb (thr - (float) calese::kHysteresisDb);
    g.fillRect (xClose, meter.getY(), xThr - xClose, meter.getHeight());

    g.setFont (11.0f);
    g.setColour (colours::dimText);
    for (float db : { -90.0f, -72.0f, -54.0f, -36.0f, -18.0f, 0.0f })
        g.drawText (juce::String ((int) db), juce::Rectangle<float> (40.0f, 14.0f).withCentre ({ xForDb (db), scale.getCentreY() })
                                                 .constrainedWithin (scale).toNearestInt(), juce::Justification::centred);

    // --- info ---
    g.setColour (learning ? colours::accent : colours::dimText);
    if (learning)
    {
        g.drawText ("Mute the strings: listening to the noise floor ... " + juce::String (juce::roundToInt (learn * 100.0f)) + " %",
                    info.toNearestInt(), juce::Justification::left);
        return;
    }
    g.drawText ("Input " + (inputDb <= -119.0f ? juce::String ("-inf") : juce::String (inputDb, 1)) + " dB  |  Threshold "
                    + juce::String (thr, 1) + " dB",
                info.toNearestInt(), juce::Justification::left);
    const auto mains   = juce::String (calese::mainsHz (params.mains), 0) + " Hz";
    const auto split   = juce::String (calese::crossoverHz (params.denoiseMode) / 1000.0, 0) + " kHz";
    const auto dehum   = params.dehum > 0.0 ? "Dehum " + mains : juce::String ("Dehum off");
    const auto denoise = params.denoise > 0.0
                           ? "Denoise " + juce::String (params.denoiseMode == calese::DenoiseMode::wide ? "Wide" : "Narrow") + " > " + split
                           : juce::String ("Denoise off");
    g.drawText (dehum + "  |  " + denoise, info.toNearestInt(), juce::Justification::right);
}

//==============================================================================
CaleSeEditor::CaleSeEditor (CaleSeProcessor& p) : EditorBase (p, "Cale-se")
{
    titleWidth  = 130;
    knobsPerRow = 5;
    setDisplay (display);

    addRowLabel ("Mains", 50);
    addChoiceBox ("mains", 90, false,
                  "Frequency of the power grid where you play: 60 Hz (Brazil, the Americas, ...) or 50 Hz (Europe, Asia, Africa, ...). "
                  "Dehum removes this frequency and its harmonics. Presets never change it");
    addRowLabel ("Denoise", 60);
    addChoiceBox ("denoisemode", 100, false,
                  "Narrow: Denoise works above 5 kHz (fizz and hiss only). Wide: above 2 kHz (also buzz, but darker)");

    auto& learn = makeButton ("Learn", "Mute your strings and click: Cale-se listens to the noise for 2 seconds "
                                       "and sets the Threshold just above it");
    learn.onClick = [this] { processor.startLearn(); };
    addRowItem (learn, 150);
    learnButton = &learn;

    addKnob ("threshold", "Threshold", "Level that counts as playing. Below it, the signal is treated as noise. Use Learn to set it");
    addKnob ("strength", "Strength", "How far the noise is turned down between notes: 100 % = silence, lower = a natural, quieter floor");
    addKnob ("release", "Release", "How long the fade to quiet takes after you stop: short = tight stops, long = natural ring-out");
    addKnob ("dehum", "Dehum", "Removes mains hum and pickup buzz (the Mains frequency and its harmonics) with narrow notches that leave the notes alone");
    addKnob ("denoise", "Denoise", "Turns down hiss on top as the notes fade, so chords keep their sustain without the fizz");

    finishSetup (700, 420, 620, 400);
}

void CaleSeEditor::timerCallback()
{
    display.pull (processor.meters(), processor.currentParams());

    float db = 0.0f;
    if (processor.takeLearnedThreshold (db))
        if (auto* t = processor.apvts.getParameter ("threshold"))
        {
            t->beginChangeGesture();
            t->setValueNotifyingHost (t->convertTo0to1 (db));
            t->endChangeGesture();
        }

    const float progress = processor.meters().learnProgress.load();
    if (learnButton != nullptr)
    {
        const bool learning = progress >= 0.0f;
        learnButton->setEnabled (! learning);
        learnButton->setButtonText (learning ? "Listening " + juce::String (juce::roundToInt (progress * 100.0f)) + " %" : "Learn");
    }
}
