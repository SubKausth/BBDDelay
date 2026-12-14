#include "PluginEditor.h"

//==============================================================================
juce::Font BBDLookAndFeel::makeFont (float height, bool bold)
{
   #if JUCE_MAJOR_VERSION >= 8
    return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain));
   #else
    return juce::Font (height, bold ? juce::Font::bold : juce::Font::plain);
   #endif
}

BBDLookAndFeel::BBDLookAndFeel()
{
    const juce::Colour text { 0xffe9e4d8 };

    setColour (juce::Slider::textBoxTextColourId, text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, text);

    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff141918));
    setColour (juce::ComboBox::textColourId, text);
    setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff3a4442));
    setColour (juce::ComboBox::arrowColourId, accent);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff141918));
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, accent.withAlpha (0.85f));
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colour (0xff141918));
}

void BBDLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                                       float startAngle, float endAngle, juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (6.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto c = bounds.getCentre();
    const float angle = startAngle + sliderPos * (endAngle - startAngle);
    const float alpha = slider.isEnabled() ? 1.0f : 0.3f;

    // trilho + arco de valor
    const float trackR = radius - 2.0f;
    juce::Path track;
    track.addCentredArc (c.x, c.y, trackR, trackR, 0.0f, startAngle, endAngle, true);
    g.setColour (juce::Colour (0xff2e3534).withAlpha (alpha));
    g.strokePath (track, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path value;
    value.addCentredArc (c.x, c.y, trackR, trackR, 0.0f, startAngle, angle, true);
    g.setColour (accent.withAlpha (alpha));
    g.strokePath (value, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // corpo do knob
    const float bodyR = radius - 9.0f;
    juce::ColourGradient grad (juce::Colour (0xff565c5a).withAlpha (alpha), c.x - bodyR * 0.5f, c.y - bodyR * 0.8f,
                               juce::Colour (0xff151918).withAlpha (alpha), c.x + bodyR * 0.6f, c.y + bodyR, false);
    g.setGradientFill (grad);
    g.fillEllipse (c.x - bodyR, c.y - bodyR, bodyR * 2.0f, bodyR * 2.0f);
    g.setColour (juce::Colour (0xff0a0c0b).withAlpha (alpha));
    g.drawEllipse (c.x - bodyR, c.y - bodyR, bodyR * 2.0f, bodyR * 2.0f, 1.5f);

    // ponteiro
    juce::Path pointer;
    pointer.addRoundedRectangle (-1.8f, -bodyR + 4.0f, 3.6f, bodyR * 0.55f, 1.5f);
    g.setColour (accent.withAlpha (alpha));
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (c.x, c.y));
}

void BBDLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();

    g.setColour (on ? accent : juce::Colour (0xff141918));
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (on ? accent.brighter (0.2f) : juce::Colour (highlighted ? 0xff5b6664 : 0xff3a4442));
    g.drawRoundedRectangle (r, 6.0f, 1.2f);

    g.setColour (on ? juce::Colour (0xff141918) : juce::Colour (0xffe9e4d8));
    g.setFont (makeFont (13.0f, true));
    g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred);
}

//==============================================================================
BBDDelayAudioProcessorEditor::BBDDelayAudioProcessorEditor (BBDDelayAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    setLookAndFeel (&lnf);

    setupKnob (time,     "time",     "TIME");
    setupKnob (feedback, "feedback", "FEEDBACK");
    setupKnob (mix,      "mix",      "MIX");
    setupKnob (tone,     "tone",     "TONE");
    setupKnob (drive,    "drive",    "DRIVE");
    setupKnob (noise,    "noise",    "NOISE");
    setupKnob (modRate,  "modRate",  "MOD RATE");
    setupKnob (modDepth, "modDepth", "MOD DEPTH");
    setupKnob (width,    "width",    "WIDTH");
    setupKnob (output,   "output",   "OUTPUT");

    chipLabel.setText ("CHIP", juce::dontSendNotification);
    chipLabel.setFont (BBDLookAndFeel::makeFont (13.0f, true));
    chipLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (chipLabel);

    chipBox.addItemList (juce::StringArray { "1024 (curto)", "2048 (medio)", "4096 (longo)" }, 1);
    divisionBox.addItemList (juce::StringArray { "1/16", "1/8T", "1/8", "1/8.", "1/4T", "1/4", "1/4.", "1/2" }, 1);
    addAndMakeVisible (chipBox);
    addAndMakeVisible (divisionBox);
    addAndMakeVisible (syncButton);
    addAndMakeVisible (pingPongButton);

    chipAttachment     = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, "chip", chipBox);
    divisionAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, "division", divisionBox);
    syncAttachment     = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "sync", syncButton);
    pingPongAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "pingpong", pingPongButton);

    setSize (780, 500);

    lastSync = ! syncButton.getToggleState();   // forca a primeira atualizacao
    timerCallback();
    startTimerHz (15);
}

BBDDelayAudioProcessorEditor::~BBDDelayAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void BBDDelayAudioProcessorEditor::setupKnob (Knob& k, const juce::String& paramId, const juce::String& name)
{
    k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 84, 18);
    k.slider.setDoubleClickReturnValue (true, processor.apvts.getParameter (paramId)->convertFrom0to1 (
                                                  processor.apvts.getParameter (paramId)->getDefaultValue()));
    addAndMakeVisible (k.slider);

    k.label.setText (name, juce::dontSendNotification);
    k.label.setFont (BBDLookAndFeel::makeFont (12.5f, true));
    k.label.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (k.label);

    k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (processor.apvts, paramId, k.slider);
}

void BBDDelayAudioProcessorEditor::placeKnob (Knob& k, juce::Rectangle<int> cell)
{
    k.label.setBounds (cell.removeFromTop (18));
    k.slider.setBounds (cell);
}

void BBDDelayAudioProcessorEditor::timerCallback()
{
    const bool sync = syncButton.getToggleState();
    if (sync == lastSync)
        return;

    lastSync = sync;
    divisionBox.setEnabled (sync);
    time.slider.setEnabled (! sync);
    time.label.setAlpha (sync ? 0.35f : 1.0f);
}

void BBDDelayAudioProcessorEditor::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff0f3d38), 0.0f, 0.0f,
                                             juce::Colour (0xff09211f), 0.0f, bounds.getHeight(), false));
    g.fillAll();

    // titulo
    g.setColour (BBDLookAndFeel::accent);
    g.setFont (BBDLookAndFeel::makeFont (36.0f, true));
    g.drawText ("BBD DELAY", 24, 14, 360, 44, juce::Justification::centredLeft);
    g.setColour (juce::Colour (0xffa9b8b4));
    g.setFont (BBDLookAndFeel::makeFont (12.0f));
    g.drawText ("BUCKET-BRIGADE ANALOG DELAY", 26, 54, 360, 16, juce::Justification::centredLeft);

    // "fila de baldes" decorativa
    const int numBuckets = 18;
    const float x0 = bounds.getWidth() - 24.0f - numBuckets * 14.0f;
    for (int i = 0; i < numBuckets; ++i)
    {
        const float a = 0.25f + 0.75f * (float) i / (float) (numBuckets - 1);
        g.setColour (BBDLookAndFeel::accent.withAlpha (a));
        g.fillRoundedRectangle (x0 + (float) i * 14.0f, 22.0f + (i % 2) * 5.0f, 9.0f, 12.0f, 2.0f);
    }
    g.setColour (juce::Colour (0xff3a4442));
    g.drawLine (x0, 40.0f, x0 + numBuckets * 14.0f - 5.0f, 40.0f, 1.0f);

    // paineis
    g.setColour (BBDLookAndFeel::panel);
    g.fillRoundedRectangle (bigPanel.toFloat(), 12.0f);
    g.fillRoundedRectangle (smallPanel.toFloat(), 12.0f);
    g.setColour (juce::Colour (0xff2f3836));
    g.drawRoundedRectangle (bigPanel.toFloat().reduced (0.5f), 12.0f, 1.0f);
    g.drawRoundedRectangle (smallPanel.toFloat().reduced (0.5f), 12.0f, 1.0f);
}

void BBDDelayAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (24, 0);
    area.removeFromTop (78);

    // barra de controles
    auto bar = area.removeFromTop (30);
    chipLabel.setBounds (bar.removeFromLeft (44));
    bar.removeFromLeft (6);
    chipBox.setBounds (bar.removeFromLeft (140));
    bar.removeFromLeft (28);
    syncButton.setBounds (bar.removeFromLeft (80));
    bar.removeFromLeft (8);
    divisionBox.setBounds (bar.removeFromLeft (90));
    bar.removeFromLeft (28);
    pingPongButton.setBounds (bar.removeFromLeft (110));

    area.removeFromTop (14);

    // linha grande: TIME / FEEDBACK / MIX
    bigPanel = area.removeFromTop (190);
    {
        auto r = bigPanel.reduced (16, 10);
        const int w = r.getWidth() / 3;
        placeKnob (time,     r.removeFromLeft (w));
        placeKnob (feedback, r.removeFromLeft (w));
        placeKnob (mix,      r);
    }

    area.removeFromTop (12);

    // linha pequena: 7 knobs
    smallPanel = area.removeFromTop (150);
    {
        auto r = smallPanel.reduced (12, 8);
        const int w = r.getWidth() / 7;
        placeKnob (tone,     r.removeFromLeft (w));
        placeKnob (drive,    r.removeFromLeft (w));
        placeKnob (noise,    r.removeFromLeft (w));
        placeKnob (modRate,  r.removeFromLeft (w));
        placeKnob (modDepth, r.removeFromLeft (w));
        placeKnob (width,    r.removeFromLeft (w));
        placeKnob (output,   r);
    }
}
