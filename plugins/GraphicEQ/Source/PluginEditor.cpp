#include "PluginEditor.h"
#include <MelonBranding.h>

namespace colours
{
const juce::Colour background { 0xff15181d };
const juce::Colour panel      { 0xff1d2128 };
const juce::Colour grid       { 0xff2c323b };
const juce::Colour text       { 0xffc9d1d9 };
const juce::Colour dimText    { 0xff7d8590 };
const juce::Colour accent     { 0xff4fc3f7 };
const juce::Colour boost      { 0xff4fc3f7 };
const juce::Colour cut        { 0xffffa657 };
} // namespace colours

//==============================================================================
EqLookAndFeel::EqLookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, colours::background);
    setColour (juce::Label::textColourId, colours::text);
    setColour (juce::ToggleButton::textColourId, colours::text);
    setColour (juce::ToggleButton::tickColourId, colours::accent);
    setColour (juce::ToggleButton::tickDisabledColourId, colours::dimText);
    setColour (juce::TextButton::buttonColourId, colours::panel);
    setColour (juce::TextButton::textColourOffId, colours::text);
    setColour (juce::ComboBox::backgroundColourId, colours::panel);
    setColour (juce::ComboBox::outlineColourId, colours::grid);
    setColour (juce::ComboBox::textColourId, colours::text);
    setColour (juce::ComboBox::arrowColourId, colours::text);
    setColour (juce::PopupMenu::backgroundColourId, colours::panel);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, colours::accent.withAlpha (0.3f));
    setColour (juce::Slider::rotarySliderFillColourId, colours::accent);
    setColour (juce::Slider::rotarySliderOutlineColourId, colours::grid);
    setColour (juce::Slider::thumbColourId, colours::text);
    setColour (juce::Slider::textBoxTextColourId, colours::text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::BubbleComponent::backgroundColourId, colours::panel);
    setColour (juce::BubbleComponent::outlineColourId, colours::accent);
    setColour (juce::TooltipWindow::textColourId, colours::text);
}

void EqLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                                      float, float, juce::Slider::SliderStyle style, juce::Slider& slider)
{
    if (style != juce::Slider::LinearVertical)
    {
        LookAndFeel_V4::drawLinearSlider (g, x, y, width, height, sliderPos, 0, 0, style, slider);
        return;
    }

    const auto bounds  = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height);
    const float cx     = bounds.getCentreX();
    const float trackW = juce::jlimit (2.0f, 4.0f, bounds.getWidth() * 0.12f);
    const float zeroY  = (float) slider.getPositionOfValue (0.0);

    // track
    g.setColour (colours::grid);
    g.fillRoundedRectangle (cx - trackW * 0.5f, bounds.getY(), trackW, bounds.getHeight(), trackW * 0.5f);

    // 0 dB mark
    g.setColour (colours::dimText);
    g.drawHorizontalLine ((int) zeroY, cx - bounds.getWidth() * 0.3f, cx + bounds.getWidth() * 0.3f);

    // fill from 0 dB
    const bool isBoost = slider.getValue() >= 0.0;
    g.setColour ((isBoost ? colours::boost : colours::cut).withAlpha (slider.isEnabled() ? 1.0f : 0.4f));
    const float top = juce::jmin (zeroY, sliderPos), bottom = juce::jmax (zeroY, sliderPos);
    g.fillRoundedRectangle (cx - trackW * 0.5f, top, trackW, bottom - top, trackW * 0.5f);

    // thumb
    const float thumbW = juce::jlimit (10.0f, 26.0f, bounds.getWidth() * 0.75f);
    const float thumbH = 8.0f;
    auto thumb = juce::Rectangle<float> (thumbW, thumbH).withCentre ({ cx, sliderPos });
    g.setColour (colours::text);
    g.fillRoundedRectangle (thumb, 2.0f);
    g.setColour (colours::background);
    g.drawHorizontalLine ((int) sliderPos, thumb.getX() + 2.0f, thumb.getRight() - 2.0f);
}

//==============================================================================
void ResponseCurve::setData (std::vector<juce::Point<float>> curveDb, std::vector<juce::Point<float>> bandPointsDb,
                             bool bypassed)
{
    curve      = std::move (curveDb);
    points     = std::move (bandPointsDb);
    isBypassed = bypassed;
    repaint();
}

float ResponseCurve::xForFreq (float f) const
{
    const float t = std::log (f / minFreq) / std::log (maxFreq / minFreq);
    return t * (float) getWidth();
}

float ResponseCurve::yForDb (float db) const
{
    const float h = (float) getHeight();
    return juce::jmap (juce::jlimit (-rangeDb, rangeDb, db), rangeDb, -rangeDb, 6.0f, h - 6.0f);
}

void ResponseCurve::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    g.setColour (colours::panel);
    g.fillRoundedRectangle (bounds, 6.0f);

    g.setFont (11.0f);

    // frequency grid
    for (float f : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
    {
        const float x = xForFreq (f);
        g.setColour (colours::grid);
        g.drawVerticalLine ((int) x, 0.0f, bounds.getHeight());
        g.setColour (colours::dimText);
        g.drawText (f >= 1000.0f ? juce::String (f / 1000.0f) + "k" : juce::String ((int) f),
                    (int) x + 3, getHeight() - 16, 40, 14, juce::Justification::left);
    }

    // dB grid
    for (float db : { -12.0f, -6.0f, 0.0f, 6.0f, 12.0f })
    {
        const float y = yForDb (db);
        g.setColour (db == 0.0f ? colours::dimText : colours::grid);
        g.drawHorizontalLine ((int) y, 0.0f, bounds.getWidth());
        g.setColour (colours::dimText);
        g.drawText ((db > 0 ? "+" : "") + juce::String ((int) db), 4, (int) y - 13, 30, 12, juce::Justification::left);
    }

    if (curve.empty())
        return;

    juce::Path path;
    for (size_t i = 0; i < curve.size(); ++i)
    {
        const juce::Point<float> p { xForFreq (curve[i].x), yForDb (curve[i].y) };
        if (i == 0)
            path.startNewSubPath (p);
        else
            path.lineTo (p);
    }

    const auto lineColour = isBypassed ? colours::dimText : colours::accent;

    juce::Path fill (path);
    fill.lineTo (bounds.getRight(), yForDb (0.0f));
    fill.lineTo (bounds.getX(), yForDb (0.0f));
    fill.closeSubPath();
    g.setColour (lineColour.withAlpha (0.12f));
    g.fillPath (fill);

    g.setColour (lineColour);
    g.strokePath (path, juce::PathStrokeType (2.0f));

    // slider values
    g.setColour (colours::text.withAlpha (isBypassed ? 0.3f : 0.8f));
    for (auto& p : points)
        g.fillEllipse (juce::Rectangle<float> (5.0f, 5.0f).withCentre ({ xForFreq (p.x), yForDb (p.y) }));
}

//==============================================================================
GraphicEqEditor::GraphicEqEditor (GraphicEqProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    setLookAndFeel (&lookAndFeel);

    logo = juce::ImageCache::getFromMemory (MelonBranding::melonlogoondarkheader_png,
                                            MelonBranding::melonlogoondarkheader_pngSize);

    titleLabel.setText ("GraphicEQ", juce::dontSendNotification);
    titleLabel.setFont (juce::FontOptions (20.0f, juce::Font::bold));
    titleLabel.setColour (juce::Label::textColourId, colours::text);
    addAndMakeVisible (titleLabel);
    melon::setUpVersionLabel (versionLabel);
    addAndMakeVisible (versionLabel);

    // item ID = choice index + 1; listed in order of size
    modeBox.addItem ("7 bands (GE-7)", 3);
    modeBox.addItem ("10 bands", 1);
    modeBox.addItem ("31 bands", 2);
    addAndMakeVisible (modeBox);

    // Linked by item ID rather than list position, so the menu can list the layouts by size
    modeAttachment = std::make_unique<juce::ParameterAttachment> (
        *processor.apvts.getParameter ("mode"),
        [this] (float index) { modeBox.setSelectedId (juce::roundToInt (index) + 1, juce::dontSendNotification); });
    modeBox.onChange = [this] {
        if (const int id = modeBox.getSelectedId(); id > 0)
            modeAttachment->setValueAsCompleteGesture ((float) (id - 1));
    };
    modeAttachment->sendInitialUpdate();

    preciseButton.setTooltip ("Compensates for the interaction between neighbouring bands so the curve follows the sliders");
    addAndMakeVisible (preciseButton);
    preciseAttachment = std::make_unique<ButtonAttachment> (processor.apvts, "precise", preciseButton);

    addAndMakeVisible (bypassButton);
    bypassAttachment = std::make_unique<ButtonAttachment> (processor.apvts, "bypass", bypassButton);

    resetButton.onClick = [this] { resetBands(); };
    addAndMakeVisible (resetButton);

    outputSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    outputSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 64, 20);
    outputSlider.setColour (juce::Slider::trackColourId, colours::accent);
    outputSlider.setColour (juce::Slider::backgroundColourId, colours::grid);
    outputSlider.setDoubleClickReturnValue (true, 0.0);
    addAndMakeVisible (outputSlider);
    outputAttachment = std::make_unique<SliderAttachment> (processor.apvts, "output", outputSlider);

    outputLabel.setText ("Output", juce::dontSendNotification);
    outputLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (outputLabel);

    addAndMakeVisible (presetBar);

    addAndMakeVisible (curve);

    auto makeBand = [this] (const juce::String& paramId, const juce::String& text, float fontSize)
    {
        Band b;
        b.slider = std::make_unique<juce::Slider> (juce::Slider::LinearVertical, juce::Slider::NoTextBox);
        b.slider->setDoubleClickReturnValue (true, 0.0);
        b.slider->setPopupDisplayEnabled (true, true, this);
        b.slider->setMouseDragSensitivity (300);
        addChildComponent (*b.slider);

        b.label = std::make_unique<juce::Label> ("", text);
        b.label->setJustificationType (juce::Justification::centred);
        b.label->setFont (juce::FontOptions (fontSize));
        b.label->setColour (juce::Label::textColourId, colours::dimText);
        b.label->setMinimumHorizontalScale (0.7f);
        addChildComponent (*b.label);

        b.attachment = std::make_unique<SliderAttachment> (processor.apvts, paramId, *b.slider);
        return b;
    };

    for (int n : { 7, 10, 31 })
    {
        const auto& freqs = geq::bandFrequencies (n);
        for (int i = 0; i < n; ++i)
            bandsFor (n).push_back (makeBand (GraphicEqProcessor::bandParamId (n, i),
                                              geq::frequencyLabel (freqs[(size_t) i]), n == 31 ? 10.0f : 13.0f));
    }

    level7 = makeBand ("level7", "Level", 13.0f);
    level7.label->setColour (juce::Label::textColourId, colours::text);

    setResizable (true, true);
    setResizeLimits (980, 486, 1800, 1036);
    setSize (1000, 586);

    updateVisibleBands();
    updateCurve();
    startTimerHz (30);
}

GraphicEqEditor::~GraphicEqEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void GraphicEqEditor::paint (juce::Graphics& g)
{
    g.fillAll (colours::background);

    if (logo.isValid())
    {
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (logo, logoBounds.toFloat(), juce::RectanglePlacement::xLeft | juce::RectanglePlacement::yMid);

        // thin divider between the Melon logo and the plugin name
        g.setColour (colours::grid);
        g.fillRect (logoBounds.getRight() + 10, logoBounds.getY() + 6, 1, logoBounds.getHeight() - 12);
    }

    if (! levelDivider.isEmpty())
    {
        g.setColour (colours::grid);
        g.fillRect (levelDivider);
    }
}

void GraphicEqEditor::resized()
{
    auto area = getLocalBounds().reduced (12);

    auto header = area.removeFromTop (40);

    // logo keeps its aspect ratio (stored at 2x for high-DPI screens)
    const int logoW = logo.isValid() ? juce::roundToInt (40.0f * (float) logo.getWidth() / (float) logo.getHeight()) : 0;
    logoBounds = header.removeFromLeft (logoW);
    header.removeFromLeft (20);
    melon::layoutTitle (header.removeFromLeft (110), titleLabel, versionLabel);
    header = header.reduced (0, 4);
    modeBox.setBounds (header.removeFromLeft (140).reduced (0, 2));
    header.removeFromLeft (12);
    preciseButton.setBounds (header.removeFromLeft (122));
    bypassButton.setBounds (header.removeFromLeft (82));
    resetButton.setBounds (header.removeFromLeft (64).reduced (0, 2));
    outputSlider.setBounds (header.removeFromRight (170));
    outputLabel.setBounds (header.removeFromRight (52));

    area.removeFromTop (8);
    presetBar.setBounds (area.removeFromTop (28));
    area.removeFromTop (10);
    curve.setBounds (area.removeFromTop (juce::jmax (120, area.getHeight() * 2 / 5)));
    area.removeFromTop (10);

    auto& list = bandsFor (shownBands);
    if (list.empty())
        return;

    auto labels = area.removeFromBottom (18);

    // GE-7: Level slider on the right, set apart from the bands like on the pedal
    if (shownBands == 7)
    {
        const int colW7 = area.getWidth() / 9;
        auto levelArea  = area.removeFromRight (colW7);
        level7.slider->setBounds (levelArea);
        level7.label->setBounds (levelArea.getX() - 2, labels.getY(), levelArea.getWidth() + 4, labels.getHeight());
        area.removeFromRight (colW7 / 2);
        levelDivider = juce::Rectangle<int> (area.getRight() + colW7 / 4, area.getY() + 8, 1, area.getHeight() - 16);
    }
    else
    {
        levelDivider = {};
    }

    const float colW = (float) area.getWidth() / (float) list.size();

    for (size_t i = 0; i < list.size(); ++i)
    {
        const int x0 = area.getX() + juce::roundToInt (colW * (float) i);
        const int x1 = area.getX() + juce::roundToInt (colW * (float) (i + 1));
        list[i].slider->setBounds (x0, area.getY(), x1 - x0, area.getHeight());
        list[i].label->setBounds (x0 - 2, labels.getY(), x1 - x0 + 4, labels.getHeight());
    }
}

void GraphicEqEditor::updateVisibleBands()
{
    const int n = processor.currentNumBands();
    if (n == shownBands)
        return;

    shownBands = n;
    for (int layout : { 7, 10, 31 })
        for (auto& b : bandsFor (layout))
        {
            b.slider->setVisible (n == layout);
            b.label->setVisible (n == layout);
        }

    level7.slider->setVisible (n == 7);
    level7.label->setVisible (n == 7);
    resized();
    repaint();
}

void GraphicEqEditor::updateCurve()
{
    const int    n       = processor.currentNumBands();
    const double fs      = processor.currentSampleRate();
    const bool   precise = processor.isPrecise();
    const bool   bypass  = processor.apvts.getRawParameterValue ("bypass")->load() > 0.5f;

    double sliders[geq::kMaxBands] {};
    processor.readSliderValues (n, sliders);

    // only recompute when something changed
    std::vector<double> snapshot (sliders, sliders + n);
    snapshot.push_back (n);
    snapshot.push_back (fs);
    snapshot.push_back (precise ? 1.0 : 0.0);
    snapshot.push_back (bypass ? 1.0 : 0.0);
    if (snapshot == lastSnapshot)
        return;
    lastSnapshot = snapshot;

    if (designBands != n || designFs != fs)
    {
        design.configure (n, fs);
        designBands = n;
        designFs    = fs;
    }

    double gains[geq::kMaxBands] {};
    design.filterGains (sliders, precise, gains);

    std::vector<juce::Point<float>> curvePts, bandPts;
    constexpr int numPoints = 400;
    const double  maxF      = juce::jmin ((double) ResponseCurve::maxFreq, fs * 0.49);
    for (int i = 0; i < numPoints; ++i)
    {
        const double f = ResponseCurve::minFreq * std::pow (maxF / ResponseCurve::minFreq, i / (double) (numPoints - 1));
        curvePts.push_back ({ (float) f, (float) (bypass ? 0.0 : design.responseDb (gains, f)) });
    }
    for (int i = 0; i < n; ++i)
        bandPts.push_back ({ (float) design.matchFrequency (i), (float) sliders[i] });

    curve.setData (std::move (curvePts), std::move (bandPts), bypass);
}

void GraphicEqEditor::resetBands()
{
    const int n = processor.currentNumBands();

    juce::StringArray ids;
    for (int i = 0; i < n; ++i)
        ids.add (GraphicEqProcessor::bandParamId (n, i));
    if (n == 7)
        ids.add ("level7");

    for (auto& id : ids)
    {
        if (auto* param = processor.apvts.getParameter (id))
        {
            param->beginChangeGesture();
            param->setValueNotifyingHost (param->convertTo0to1 (0.0f));
            param->endChangeGesture();
        }
    }
}

void GraphicEqEditor::timerCallback()
{
    updateVisibleBands();
    updateCurve();
}
