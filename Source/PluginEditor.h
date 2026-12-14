#pragma once

#include "PluginProcessor.h"

//==============================================================================
class BBDLookAndFeel : public juce::LookAndFeel_V4
{
public:
    BBDLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos,
                           float rotaryStartAngle, float rotaryEndAngle, juce::Slider&) override;

    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;

    static juce::Font makeFont (float height, bool bold = false);

    static inline const juce::Colour accent { 0xffffb347 };
    static inline const juce::Colour panel  { 0xff1d2322 };
};

//==============================================================================
class BBDDelayAudioProcessorEditor : public juce::AudioProcessorEditor,
                                     private juce::Timer
{
public:
    explicit BBDDelayAudioProcessorEditor (BBDDelayAudioProcessor&);
    ~BBDDelayAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    void setupKnob (Knob& k, const juce::String& paramId, const juce::String& name);
    static void placeKnob (Knob& k, juce::Rectangle<int> cell);

    BBDDelayAudioProcessor& processor;
    BBDLookAndFeel lnf;

    Knob time, feedback, mix, tone, drive, noise, modRate, modDepth, width, output;

    juce::ComboBox chipBox, divisionBox;
    juce::ToggleButton syncButton { "SYNC" }, pingPongButton { "PING-PONG" };
    juce::Label chipLabel;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> chipAttachment, divisionAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> syncAttachment, pingPongAttachment;

    juce::Rectangle<int> bigPanel, smallPanel;
    bool lastSync = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BBDDelayAudioProcessorEditor)
};
