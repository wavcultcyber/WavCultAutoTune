#include "PitchShifter.h"
#include <cmath>
#include <cstring>

PitchShifter::PitchShifter() : fft(fftOrder)
{
    createWindow();
}

void PitchShifter::createWindow()
{
    for (int i = 0; i < fftSize; ++i)
        windowFunc[(size_t)i] = 0.5f * (1.0f - std::cos(2.0f * juce::MathConstants<float>::pi
                                                          * (float)i / (float)fftSize));
}

void PitchShifter::prepare(double sampleRate, int /*maxBlockSize*/, int numChannels)
{
    sr = sampleRate;
    numCh = juce::jmin(numChannels, maxChannels);
    reset();
}

void PitchShifter::reset()
{
    for (auto& ch : channels)
    {
        ch.inFIFO.fill(0.0f);
        ch.outFIFO.fill(0.0f);
        ch.outputAccum.fill(0.0f);
        ch.lastInputPhase.fill(0.0f);
        ch.sumPhase.fill(0.0f);
        ch.rover = fftSize - hopSize;  // Start with latency pre-filled
    }
}

void PitchShifter::process(juce::AudioBuffer<float>& buffer, float shiftRatio)
{
    const int numSamples = buffer.getNumSamples();
    const int chCount = juce::jmin(buffer.getNumChannels(), numCh);

    for (int ch = 0; ch < chCount; ++ch)
    {
        auto* data = buffer.getWritePointer(ch);
        auto& state = channels[(size_t)ch];

        for (int i = 0; i < numSamples; ++i)
        {
            // Push sample into input FIFO
            state.inFIFO[(size_t)state.rover] = data[i];

            // Read from output FIFO (latency-compensated)
            data[i] = state.outFIFO[(size_t)(state.rover - (fftSize - hopSize))];

            state.rover++;

            // When FIFO is full, process one STFT frame
            if (state.rover >= fftSize)
            {
                state.rover = fftSize - hopSize;

                processFrame(state, shiftRatio);

                // Shift input FIFO: keep the overlap portion
                std::memmove(state.inFIFO.data(),
                             state.inFIFO.data() + hopSize,
                             (size_t)(fftSize - hopSize) * sizeof(float));

                // Copy processed output from accumulator to output FIFO
                std::memcpy(state.outFIFO.data(),
                            state.outputAccum.data(),
                            (size_t)fftSize * sizeof(float));

                // Shift output accumulator
                std::memmove(state.outputAccum.data(),
                             state.outputAccum.data() + hopSize,
                             (size_t)fftSize * sizeof(float));
                std::memset(state.outputAccum.data() + fftSize, 0,
                            (size_t)fftSize * sizeof(float));
            }
        }
    }
}

void PitchShifter::processFrame(ChannelState& state, float shiftRatio)
{
    const float freqPerBin = (float)sr / (float)fftSize;
    const float expectedPhaseStep = 2.0f * juce::MathConstants<float>::pi
                                    * (float)hopSize / (float)fftSize;
    const int halfPlusOne = fftSize / 2 + 1;

    // === PREPARE FFT INPUT ===
    // Real data in first fftSize elements, zeros in second half
    for (int k = 0; k < fftSize; ++k)
        fftWorkspace[(size_t)k] = state.inFIFO[(size_t)k] * windowFunc[(size_t)k];
    for (int k = fftSize; k < 2 * fftSize; ++k)
        fftWorkspace[(size_t)k] = 0.0f;

    // === FORWARD FFT ===
    // Output: interleaved complex [re0, im0, re1, im1, ...]
    fft.performRealOnlyForwardTransform(fftWorkspace.data(), false);

    // === ANALYSIS: extract magnitude and true frequency per bin ===
    for (int k = 0; k < halfPlusOne; ++k)
    {
        float re = fftWorkspace[(size_t)(2 * k)];
        float im = fftWorkspace[(size_t)(2 * k + 1)];

        float mag = 2.0f * std::sqrt(re * re + im * im);
        float phase = std::atan2(im, re);

        // Phase difference from last frame
        float phaseDiff = phase - state.lastInputPhase[(size_t)k];
        state.lastInputPhase[(size_t)k] = phase;

        // Subtract expected phase advance for this bin
        phaseDiff -= (float)k * expectedPhaseStep;

        // Wrap to [-pi, pi]
        long qpd = (long)(phaseDiff / juce::MathConstants<float>::pi);
        if (qpd >= 0) qpd += qpd & 1;
        else          qpd -= qpd & 1;
        phaseDiff -= juce::MathConstants<float>::pi * (float)qpd;

        // True frequency of this bin
        float trueFreq = (float)k * freqPerBin
                        + phaseDiff * freqPerBin / expectedPhaseStep;

        analysisMag[(size_t)k] = mag;
        analysisFreq[(size_t)k] = trueFreq;
    }

    // === PITCH SHIFTING: redistribute bins ===
    synthMag.fill(0.0f);
    synthFreq.fill(0.0f);

    for (int k = 0; k < halfPlusOne; ++k)
    {
        int destBin = (int)((float)k * shiftRatio);
        if (destBin >= 0 && destBin < halfPlusOne)
        {
            synthMag[(size_t)destBin]  += analysisMag[(size_t)k];
            synthFreq[(size_t)destBin]  = analysisFreq[(size_t)k] * shiftRatio;
        }
    }

    // === SYNTHESIS: reconstruct complex spectrum ===
    // Zero the workspace
    fftWorkspace.fill(0.0f);

    for (int k = 0; k < halfPlusOne; ++k)
    {
        float mag = synthMag[(size_t)k];
        float trueFreq = synthFreq[(size_t)k];

        // Convert true frequency back to phase increment
        float phaseDiff = trueFreq - (float)k * freqPerBin;
        phaseDiff *= expectedPhaseStep / freqPerBin;

        // Add expected phase advance
        phaseDiff += (float)k * expectedPhaseStep;

        // Accumulate output phase
        state.sumPhase[(size_t)k] += phaseDiff;
        float outPhase = state.sumPhase[(size_t)k];

        // Positive frequency bins
        fftWorkspace[(size_t)(2 * k)]     = mag * std::cos(outPhase);
        fftWorkspace[(size_t)(2 * k + 1)] = mag * std::sin(outPhase);
    }

    // Fill in negative frequency bins (conjugate mirror)
    for (int k = 1; k < fftSize / 2; ++k)
    {
        fftWorkspace[(size_t)(2 * (fftSize - k))]     =  fftWorkspace[(size_t)(2 * k)];
        fftWorkspace[(size_t)(2 * (fftSize - k) + 1)] = -fftWorkspace[(size_t)(2 * k + 1)];
    }

    // === INVERSE FFT ===
    fft.performRealOnlyInverseTransform(fftWorkspace.data());

    // === WINDOW + OVERLAP-ADD ===
    // After IFFT: real output in fftWorkspace[0..fftSize-1]
    // Normalization: 2.0 / (fftSize * overlapFactor) for unity gain
    constexpr float normFactor = 2.0f / ((float)fftSize * (float)overlapFactor);

    for (int k = 0; k < fftSize; ++k)
    {
        float sample = fftWorkspace[(size_t)k] * windowFunc[(size_t)k] * normFactor;
        state.outputAccum[(size_t)k] += sample;
    }
}
