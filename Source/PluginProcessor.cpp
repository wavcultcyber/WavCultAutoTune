#include "PluginProcessor.h"
#include "PluginEditor.h"

WavCultAutoTuneProcessor::WavCultAutoTuneProcessor()
    : AudioProcessor(BusesProperties()
        .withInput("Input",  juce::AudioChannelSet::stereo(), true)
        .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PARAMETERS", createParameterLayout())
{
}

WavCultAutoTuneProcessor::~WavCultAutoTuneProcessor() {}

juce::AudioProcessorValueTreeState::ParameterLayout WavCultAutoTuneProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    // === KEY ===
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID("key", 1), "Key",
        juce::StringArray{ "C", "C#", "D", "D#", "E", "F",
                           "F#", "G", "G#", "A", "A#", "B" }, 0));

    // === SCALE ===
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID("scale", 1), "Scale",
        juce::StringArray{ "Chromatic", "Major", "Natural Minor", "Harmonic Minor",
                           "Dorian", "Mixolydian", "Penta Major", "Penta Minor" }, 0));

    // === RETUNE SPEED ===
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("retuneSpeed", 1), "Retune Speed",
        juce::NormalisableRange<float>(0.0f, 400.0f, 0.1f, 0.5f), 20.0f));

    // === MIX ===
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("mix", 1), "Mix",
        juce::NormalisableRange<float>(0.0f, 100.0f, 1.0f), 100.0f));

    // === INPUT / OUTPUT ===
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("inputGain", 1), "Input Gain",
        juce::NormalisableRange<float>(-24.0f, 24.0f, 0.1f), 0.0f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("outputGain", 1), "Output Gain",
        juce::NormalisableRange<float>(-24.0f, 24.0f, 0.1f), 0.0f));

    return { params.begin(), params.end() };
}

void WavCultAutoTuneProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    engine.prepare(sampleRate, samplesPerBlock, getTotalNumInputChannels());
    setLatencySamples(engine.getLatencySamples());
}

void WavCultAutoTuneProcessor::releaseResources()
{
    engine.reset();
}

bool WavCultAutoTuneProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
        && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
        return false;

    return true;
}

void WavCultAutoTuneProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    updateParameters();
    engine.process(buffer);
}

void WavCultAutoTuneProcessor::updateParameters()
{
    engine.setKey((int)apvts.getRawParameterValue("key")->load());
    engine.setScale(static_cast<AutoTuneEngine::Scale>(
        (int)apvts.getRawParameterValue("scale")->load()));
    engine.setRetuneSpeed(apvts.getRawParameterValue("retuneSpeed")->load());
    engine.setMix(apvts.getRawParameterValue("mix")->load());
    engine.setInputGain(apvts.getRawParameterValue("inputGain")->load());
    engine.setOutputGain(apvts.getRawParameterValue("outputGain")->load());
}

void WavCultAutoTuneProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void WavCultAutoTuneProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new WavCultAutoTuneProcessor();
}
