#pragma once
#include <JuceHeader.h>
#include "DSP/AutoTuneEngine.h"

class WavCultAutoTuneProcessor : public juce::AudioProcessor
{
public:
    WavCultAutoTuneProcessor();
    ~WavCultAutoTuneProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getAPVTS() { return apvts; }

    // Metering
    float getDetectedPitch() const { return engine.getDetectedPitch(); }
    float getDetectedMidiNote() const { return engine.getDetectedMidiNote(); }
    float getTargetMidiNote() const { return engine.getTargetMidiNote(); }
    float getCorrectionCents() const { return engine.getCorrectionCents(); }
    float getConfidence() const { return engine.getConfidence(); }

private:
    AutoTuneEngine engine;
    juce::AudioProcessorValueTreeState apvts;
    juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void updateParameters();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(WavCultAutoTuneProcessor)
};
