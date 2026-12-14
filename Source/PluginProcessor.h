#pragma once

#include <juce_audio_utils/juce_audio_utils.h>

#include "BBDDelay.h"

class BBDDelayAudioProcessor : public juce::AudioProcessor
{
public:
    BBDDelayAudioProcessor();
    ~BBDDelayAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    juce::AudioProcessorValueTreeState apvts;

private:
    float currentBpm() const;

    bbd::DelayEngine engine;

    std::atomic<float>* pTime     = nullptr;
    std::atomic<float>* pSync     = nullptr;
    std::atomic<float>* pDivision = nullptr;
    std::atomic<float>* pFeedback = nullptr;
    std::atomic<float>* pTone     = nullptr;
    std::atomic<float>* pDrive    = nullptr;
    std::atomic<float>* pNoise    = nullptr;
    std::atomic<float>* pModRate  = nullptr;
    std::atomic<float>* pModDepth = nullptr;
    std::atomic<float>* pWidth    = nullptr;
    std::atomic<float>* pChip     = nullptr;
    std::atomic<float>* pPingPong = nullptr;
    std::atomic<float>* pMix      = nullptr;
    std::atomic<float>* pOutput   = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BBDDelayAudioProcessor)
};
