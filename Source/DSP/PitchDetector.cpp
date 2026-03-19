#include "PitchDetector.h"
#include <cmath>

PitchDetector::PitchDetector() {}

void PitchDetector::prepare(double sampleRate, int /*maxBlockSize*/)
{
    sr = sampleRate;
    reset();
}

void PitchDetector::reset()
{
    inputBuffer.fill(0.0f);
    yinBuffer.fill(0.0f);
    inputWritePos = 0;
    samplesSinceLastAnalysis = 0;
    lastPitch = 0.0f;
    lastConfidence = 0.0f;
}

float PitchDetector::processSamples(const float* samples, int numSamples)
{
    for (int i = 0; i < numSamples; ++i)
    {
        inputBuffer[(size_t)inputWritePos] = samples[i];
        inputWritePos = (inputWritePos + 1) % analysisSize;
        ++samplesSinceLastAnalysis;

        if (samplesSinceLastAnalysis >= hopSize)
        {
            samplesSinceLastAnalysis = 0;
            lastPitch = runYIN();
        }
    }
    return lastPitch;
}

float PitchDetector::runYIN()
{
    const int halfSize = analysisSize / 2;

    // Step 1 & 2: Difference function + cumulative mean normalization
    float runningSum = 0.0f;
    yinBuffer[0] = 1.0f;

    for (int tau = 1; tau < halfSize; ++tau)
    {
        float diff = 0.0f;
        for (int j = 0; j < halfSize; ++j)
        {
            int idx1 = (inputWritePos + j) % analysisSize;
            int idx2 = (inputWritePos + j + tau) % analysisSize;
            float d = inputBuffer[(size_t)idx1] - inputBuffer[(size_t)idx2];
            diff += d * d;
        }

        runningSum += diff;
        yinBuffer[(size_t)tau] = (runningSum > 0.0f)
            ? diff * (float)tau / runningSum
            : 1.0f;
    }

    // Step 3: Absolute threshold — find first dip below threshold
    int maxLag = juce::jmin((int)(sr / minFreq), halfSize - 1);
    int minLag = juce::jmax((int)(sr / maxFreq), 2);

    int tauEstimate = -1;
    for (int tau = minLag; tau < maxLag; ++tau)
    {
        if (yinBuffer[(size_t)tau] < yinThreshold)
        {
            // Walk to the local minimum
            while (tau + 1 < maxLag && yinBuffer[(size_t)(tau + 1)] < yinBuffer[(size_t)tau])
                ++tau;
            tauEstimate = tau;
            break;
        }
    }

    if (tauEstimate < 0)
    {
        lastConfidence = 0.0f;
        return 0.0f;  // Unvoiced
    }

    // Step 4: Parabolic interpolation for sub-sample accuracy
    float betterTau;
    if (tauEstimate > 0 && tauEstimate < halfSize - 1)
    {
        float s0 = yinBuffer[(size_t)(tauEstimate - 1)];
        float s1 = yinBuffer[(size_t)tauEstimate];
        float s2 = yinBuffer[(size_t)(tauEstimate + 1)];
        float denom = 2.0f * s1 - s0 - s2;
        float adjustment = (denom > 1e-10f) ? (s2 - s0) / (2.0f * denom) : 0.0f;
        betterTau = (float)tauEstimate + adjustment;
    }
    else
    {
        betterTau = (float)tauEstimate;
    }

    lastConfidence = 1.0f - yinBuffer[(size_t)tauEstimate];
    return (float)(sr / (double)betterTau);
}
