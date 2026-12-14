#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
// Divisoes de tempo (em batidas; 1 batida = semínima)
constexpr float kDivisionBeats[] = { 0.25f, 1.0f / 3.0f, 0.5f, 0.75f, 2.0f / 3.0f, 1.0f, 1.5f, 2.0f };
constexpr int kStageCounts[]     = { 1024, 2048, 4096 };

juce::AudioParameterFloatAttributes fmt (const juce::String& suffix, int decimals)
{
    return juce::AudioParameterFloatAttributes()
        .withLabel (suffix.trim())
        .withStringFromValueFunction ([suffix, decimals] (float v, int) { return juce::String (v, decimals) + suffix; })
        .withValueFromStringFunction ([] (const juce::String& t) { return t.getFloatValue(); });
}
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout BBDDelayAudioProcessor::createParameterLayout()
{
    using APF = juce::AudioParameterFloat;
    using APB = juce::AudioParameterBool;
    using APC = juce::AudioParameterChoice;
    using Range = juce::NormalisableRange<float>;
    using ID = juce::ParameterID;

    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<APF> (ID { "time", 1 }, "Time", Range (5.0f, 600.0f, 0.01f, 0.45f), 250.0f, fmt (" ms", 0)));
    layout.add (std::make_unique<APB> (ID { "sync", 1 }, "Sync", false));
    layout.add (std::make_unique<APC> (ID { "division", 1 }, "Division",
                                       juce::StringArray { "1/16", "1/8T", "1/8", "1/8.", "1/4T", "1/4", "1/4.", "1/2" }, 2));
    layout.add (std::make_unique<APF> (ID { "feedback", 1 }, "Feedback", Range (0.0f, 110.0f, 0.1f), 40.0f, fmt (" %", 0)));
    layout.add (std::make_unique<APF> (ID { "tone", 1 }, "Tone", Range (400.0f, 12000.0f, 1.0f, 0.4f), 4500.0f, fmt (" Hz", 0)));
    layout.add (std::make_unique<APF> (ID { "drive", 1 }, "Drive", Range (0.0f, 100.0f, 0.1f), 20.0f, fmt (" %", 0)));
    layout.add (std::make_unique<APF> (ID { "noise", 1 }, "Noise", Range (0.0f, 100.0f, 0.1f), 20.0f, fmt (" %", 0)));
    layout.add (std::make_unique<APF> (ID { "modRate", 1 }, "Mod Rate", Range (0.05f, 8.0f, 0.01f, 0.45f), 0.6f, fmt (" Hz", 2)));
    layout.add (std::make_unique<APF> (ID { "modDepth", 1 }, "Mod Depth", Range (0.0f, 100.0f, 0.1f), 25.0f, fmt (" %", 0)));
    layout.add (std::make_unique<APF> (ID { "width", 1 }, "Width", Range (0.0f, 100.0f, 0.1f), 50.0f, fmt (" %", 0)));
    layout.add (std::make_unique<APC> (ID { "chip", 1 }, "Chip",
                                       juce::StringArray { "1024 (curto)", "2048 (medio)", "4096 (longo)" }, 2));
    layout.add (std::make_unique<APB> (ID { "pingpong", 1 }, "Ping-Pong", false));
    layout.add (std::make_unique<APF> (ID { "mix", 1 }, "Mix", Range (0.0f, 100.0f, 0.1f), 35.0f, fmt (" %", 0)));
    layout.add (std::make_unique<APF> (ID { "output", 1 }, "Output", Range (-24.0f, 12.0f, 0.1f), 0.0f, fmt (" dB", 1)));

    return layout;
}

BBDDelayAudioProcessor::BBDDelayAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createParameterLayout())
{
    pTime     = apvts.getRawParameterValue ("time");
    pSync     = apvts.getRawParameterValue ("sync");
    pDivision = apvts.getRawParameterValue ("division");
    pFeedback = apvts.getRawParameterValue ("feedback");
    pTone     = apvts.getRawParameterValue ("tone");
    pDrive    = apvts.getRawParameterValue ("drive");
    pNoise    = apvts.getRawParameterValue ("noise");
    pModRate  = apvts.getRawParameterValue ("modRate");
    pModDepth = apvts.getRawParameterValue ("modDepth");
    pWidth    = apvts.getRawParameterValue ("width");
    pChip     = apvts.getRawParameterValue ("chip");
    pPingPong = apvts.getRawParameterValue ("pingpong");
    pMix      = apvts.getRawParameterValue ("mix");
    pOutput   = apvts.getRawParameterValue ("output");
}

void BBDDelayAudioProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate);
}

bool BBDDelayAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& in  = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();

    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;

    return in == out;
}

float BBDDelayAudioProcessor::currentBpm() const
{
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto bpm = pos->getBpm())
                if (*bpm > 20.0 && *bpm < 400.0)
                    return (float) *bpm;

    return 120.0f;
}

void BBDDelayAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numIn  = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    const int numSamples = buffer.getNumSamples();

    for (int ch = numIn; ch < numOut; ++ch)
        buffer.clear (ch, 0, numSamples);

    bbd::Params p;
    p.stages = kStageCounts[juce::jlimit (0, 2, (int) pChip->load())];

    if (pSync->load() > 0.5f)
    {
        // Tempo sincronizado ao BPM do host; se nao couber no chip, dobra/divide (oitava de tempo)
        const float minMs = bbd::DelayEngine::minDelayMs (p.stages);
        const float maxMs = bbd::DelayEngine::maxDelayMs (p.stages);
        const int div = juce::jlimit (0, 7, (int) pDivision->load());
        float ms = kDivisionBeats[div] * 60000.0f / currentBpm();

        while (ms > maxMs && ms > 1.0f) ms *= 0.5f;
        while (ms < minMs)              ms *= 2.0f;
        p.timeMs = ms;
    }
    else
    {
        p.timeMs = pTime->load();
    }

    p.feedback = pFeedback->load() * 0.01f;
    p.toneHz   = pTone->load();
    p.drive    = pDrive->load() * 0.01f;
    p.noise    = pNoise->load() * 0.01f;
    p.modRate  = pModRate->load();
    p.modDepth = pModDepth->load() * 0.01f;
    p.width    = pWidth->load() * 0.01f;
    p.mix      = pMix->load() * 0.01f;
    p.outputDb = pOutput->load();
    p.pingPong = pPingPong->load() > 0.5f;

    engine.setParams (p);

    float* const* data = buffer.getArrayOfWritePointers();
    engine.process (data, data, juce::jmin (numIn, buffer.getNumChannels()), numSamples);
}

juce::AudioProcessorEditor* BBDDelayAudioProcessor::createEditor()
{
    return new BBDDelayAudioProcessorEditor (*this);
}

void BBDDelayAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void BBDDelayAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new BBDDelayAudioProcessor();
}
