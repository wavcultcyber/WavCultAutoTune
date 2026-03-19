#include "AutoTuneEngine.h"
#include <cmath>
#include <cstring>

// Static member definition
constexpr int AutoTuneEngine::scaleNotes[NumScales][12];

AutoTuneEngine::AutoTuneEngine() {}

void AutoTuneEngine::prepare(double sampleRate, int maxBlockSize, int numChannels)
{
    sr = sampleRate;
    numCh = numChannels;

    detector.prepare(sampleRate, maxBlockSize);
    shifter.prepare(sampleRate, maxBlockSize, numChannels);

    // Dry signal delay buffer for latency compensation
    int latency = shifter.getLatencySamples();
    dryDelay.setSize(numChannels, latency + maxBlockSize);
    dryDelay.clear();
    dryDelayWritePos = 0;

    // Pre-allocate mono buffer (audio-thread safe)
    monoBuffer.resize((size_t)maxBlockSize, 0.0f);

    smoothingInitialized = false;
    smoothedMidiNote = 0.0f;
}

void AutoTuneEngine::reset()
{
    detector.reset();
    shifter.reset();
    dryDelay.clear();
    dryDelayWritePos = 0;
    smoothingInitialized = false;
    smoothedMidiNote = 0.0f;
    detectedPitch = 0.0f;
    detectedMidiNote = 0.0f;
    targetMidiNote = 0.0f;
    correctionCents = 0.0f;
}

void AutoTuneEngine::setKey(int rootNote)        { rootKey = rootNote % 12; }
void AutoTuneEngine::setScale(Scale scale)       { currentScale = scale; }
void AutoTuneEngine::setRetuneSpeed(float ms)    { retuneSpeedMs = ms; }
void AutoTuneEngine::setMix(float pct)           { mixPct = pct; }
void AutoTuneEngine::setInputGain(float dB)      { inputGaindB = dB; }
void AutoTuneEngine::setOutputGain(float dB)     { outputGaindB = dB; }

bool AutoTuneEngine::isNoteInScale(int midiNoteNumber) const
{
    int degree = ((midiNoteNumber % 12) - rootKey + 12) % 12;
    return scaleNotes[currentScale][degree] != 0;
}

float AutoTuneEngine::quantizeToScale(float midiNote) const
{
    int nearest = (int)std::round(midiNote);

    // If the nearest semitone is in scale, snap to it
    if (isNoteInScale(nearest))
        return (float)nearest;

    // Search outward for the nearest scale note
    for (int offset = 1; offset <= 6; ++offset)
    {
        if (isNoteInScale(nearest + offset))
            return (float)(nearest + offset);
        if (isNoteInScale(nearest - offset))
            return (float)(nearest - offset);
    }

    // Fallback (chromatic — shouldn't reach here)
    return (float)nearest;
}

float AutoTuneEngine::freqToMidi(float hz) const
{
    if (hz <= 0.0f) return 0.0f;
    return 69.0f + 12.0f * std::log2(hz / 440.0f);
}

float AutoTuneEngine::midiToFreq(float midi) const
{
    return 440.0f * std::pow(2.0f, (midi - 69.0f) / 12.0f);
}

void AutoTuneEngine::process(juce::AudioBuffer<float>& buffer)
{
    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();

    // --- Input gain ---
    if (std::abs(inputGaindB) > 0.01f)
    {
        float inGain = juce::Decibels::decibelsToGain(inputGaindB);
        buffer.applyGain(inGain);
    }

    // --- Store dry signal in delay buffer for wet/dry mix ---
    const int latency = shifter.getLatencySamples();
    const int delayBufSize = dryDelay.getNumSamples();

    // Temporary buffer for delayed dry signal (stack-allocated, small)
    juce::AudioBuffer<float> dryDelayed(numChannels, numSamples);

    for (int ch = 0; ch < juce::jmin(numChannels, dryDelay.getNumChannels()); ++ch)
    {
        auto* dryWrite = dryDelay.getWritePointer(ch);
        const auto* dryRead = dryDelay.getReadPointer(ch);
        const auto* input = buffer.getReadPointer(ch);
        auto* delayedOut = dryDelayed.getWritePointer(ch);

        for (int i = 0; i < numSamples; ++i)
        {
            // Write current sample
            dryWrite[(dryDelayWritePos + i) % delayBufSize] = input[i];

            // Read delayed sample (latency samples behind)
            int readPos = (dryDelayWritePos + i - latency + delayBufSize) % delayBufSize;
            delayedOut[i] = dryRead[readPos];
        }
    }
    dryDelayWritePos = (dryDelayWritePos + numSamples) % delayBufSize;

    // --- Pitch detection on mono sum ---
    if (numChannels == 1)
    {
        std::memcpy(monoBuffer.data(), buffer.getReadPointer(0),
                     (size_t)numSamples * sizeof(float));
    }
    else
    {
        const auto* L = buffer.getReadPointer(0);
        const auto* R = buffer.getReadPointer(juce::jmin(1, numChannels - 1));
        for (int i = 0; i < numSamples; ++i)
            monoBuffer[(size_t)i] = (L[i] + R[i]) * 0.5f;
    }

    float detFreq = detector.processSamples(monoBuffer.data(), numSamples);
    float confidence = detector.getConfidence();

    // --- Compute pitch shift ratio ---
    float shiftRatio = 1.0f;

    if (detFreq > 0.0f && confidence > 0.3f)
    {
        float midiNote = freqToMidi(detFreq);
        float target = quantizeToScale(midiNote);

        detectedPitch = detFreq;
        detectedMidiNote = midiNote;
        targetMidiNote = target;
        correctionCents = (target - midiNote) * 100.0f;

        // Apply retune speed smoothing
        if (!smoothingInitialized)
        {
            smoothedMidiNote = midiNote;
            smoothingInitialized = true;
        }

        if (retuneSpeedMs < 0.5f)
        {
            // Instant correction
            smoothedMidiNote = target;
        }
        else
        {
            // Exponential smoothing toward target
            float retuneSeconds = retuneSpeedMs / 1000.0f;
            float detectionRate = (float)sr / (float)PitchDetector::kHopSize;
            float alpha = std::exp(-1.0f / (retuneSeconds * detectionRate));
            smoothedMidiNote = smoothedMidiNote * alpha + target * (1.0f - alpha);
        }

        float smoothedFreq = midiToFreq(smoothedMidiNote);
        shiftRatio = smoothedFreq / detFreq;

        // Clamp to reasonable range (max 1 octave shift)
        shiftRatio = juce::jlimit(0.5f, 2.0f, shiftRatio);
    }
    else
    {
        // Unvoiced — no correction
        detectedPitch = 0.0f;
        correctionCents = 0.0f;
    }

    // --- Pitch shift (always process for consistent latency) ---
    shifter.process(buffer, shiftRatio);

    // --- Wet/Dry mix ---
    if (mixPct < 99.9f)
    {
        float wet = mixPct / 100.0f;
        float dry = 1.0f - wet;

        for (int ch = 0; ch < juce::jmin(numChannels, dryDelayed.getNumChannels()); ++ch)
        {
            auto* out = buffer.getWritePointer(ch);
            const auto* drySignal = dryDelayed.getReadPointer(ch);

            for (int i = 0; i < numSamples; ++i)
                out[i] = out[i] * wet + drySignal[i] * dry;
        }
    }

    // --- Output gain ---
    if (std::abs(outputGaindB) > 0.01f)
    {
        float outGain = juce::Decibels::decibelsToGain(outputGaindB);
        buffer.applyGain(outGain);
    }
}
