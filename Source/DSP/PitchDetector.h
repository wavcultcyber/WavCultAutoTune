#pragma once
#include <JuceHeader.h>

/**
 * YIN Pitch Detector
 *
 * Monophonic pitch detection using the YIN algorithm:
 * - Autocorrelation-based with cumulative mean normalization
 * - Parabolic interpolation for sub-sample accuracy
 * - Reliable for vocals in the 65 Hz – 1000 Hz range
 * - Confidence output for voiced/unvoiced detection
 */
class PitchDetector
{
public:
    PitchDetector();

    void prepare(double sampleRate, int maxBlockSize);
    void reset();

    // Feed mono samples; returns latest detected pitch in Hz (0 = unvoiced)
    float processSamples(const float* samples, int numSamples);

    float getLastDetectedPitch() const { return lastPitch; }
    float getConfidence() const { return lastConfidence; }

    void setMinFrequency(float hz) { minFreq = hz; }
    void setMaxFrequency(float hz) { maxFreq = hz; }
    void setThreshold(float t) { yinThreshold = t; }

    // Public constants for external access (e.g., retune speed smoothing)
    static constexpr int kAnalysisSize = 2048;
    static constexpr int kHopSize = 512;

private:
    double sr = 44100.0;
    float minFreq = 65.0f;    // C2
    float maxFreq = 1000.0f;  // B5
    float yinThreshold = 0.15f;

    float lastPitch = 0.0f;
    float lastConfidence = 0.0f;

    // Input accumulation (circular buffer)
    static constexpr int analysisSize = kAnalysisSize;
    static constexpr int hopSize = kHopSize;
    std::array<float, analysisSize> inputBuffer {};
    int inputWritePos = 0;
    int samplesSinceLastAnalysis = 0;

    // YIN working buffer
    std::array<float, analysisSize / 2> yinBuffer {};

    float runYIN();
};
