#pragma once
#include <JuceHeader.h>

/**
 * Phase Vocoder Pitch Shifter
 *
 * STFT-based pitch shifting using the phase vocoder technique:
 * - 2048-sample FFT with 4x overlap (hop = 512)
 * - Phase-locked frequency estimation per bin
 * - Bin redistribution for pitch shifting
 * - Smooth overlap-add synthesis
 *
 * Based on the Bernsee pitch shifting algorithm.
 * Latency: fftSize - hopSize = 1536 samples (~35ms at 44.1kHz)
 */
class PitchShifter
{
public:
    PitchShifter();

    void prepare(double sampleRate, int maxBlockSize, int numChannels);
    void reset();

    // Process a block of audio with the given pitch shift ratio
    // ratio > 1.0 = shift up, ratio < 1.0 = shift down, 1.0 = no shift
    void process(juce::AudioBuffer<float>& buffer, float shiftRatio);

    int getLatencySamples() const { return fftSize - hopSize; }

private:
    static constexpr int fftOrder = 11;
    static constexpr int fftSize = 1 << fftOrder;  // 2048
    static constexpr int overlapFactor = 4;
    static constexpr int hopSize = fftSize / overlapFactor;  // 512

    double sr = 44100.0;
    int numCh = 1;

    juce::dsp::FFT fft;

    // Hann analysis window
    std::array<float, fftSize> windowFunc {};

    // Per-channel STFT state
    struct ChannelState
    {
        std::array<float, fftSize>         inFIFO {};
        std::array<float, fftSize>         outFIFO {};
        std::array<float, 2 * fftSize>     outputAccum {};
        std::array<float, fftSize / 2 + 1> lastInputPhase {};
        std::array<float, fftSize / 2 + 1> sumPhase {};
        int rover = 0;
    };

    static constexpr int maxChannels = 2;
    std::array<ChannelState, maxChannels> channels {};

    // Shared working buffers (single-threaded use only)
    std::array<float, 2 * fftSize>     fftWorkspace {};
    std::array<float, fftSize / 2 + 1> analysisMag {};
    std::array<float, fftSize / 2 + 1> analysisFreq {};
    std::array<float, fftSize / 2 + 1> synthMag {};
    std::array<float, fftSize / 2 + 1> synthFreq {};

    void processFrame(ChannelState& state, float shiftRatio);
    void createWindow();
};
