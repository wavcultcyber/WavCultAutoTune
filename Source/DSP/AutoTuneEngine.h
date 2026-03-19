#pragma once
#include <JuceHeader.h>
#include "PitchDetector.h"
#include "PitchShifter.h"

/**
 * Auto-Tune Engine
 *
 * Combines YIN pitch detection with phase vocoder pitch shifting:
 * - Detects current pitch from mono sum
 * - Quantizes to nearest note in the selected key/scale
 * - Smoothly corrects pitch based on retune speed
 * - Handles unvoiced sections (pass-through)
 *
 * Signal chain:
 *   Input -> Pitch Detection (mono) -> Target Computation -> Pitch Shift -> Output
 */
class AutoTuneEngine
{
public:
    enum Scale
    {
        Chromatic = 0,
        Major,
        NaturalMinor,
        HarmonicMinor,
        Dorian,
        Mixolydian,
        PentatonicMajor,
        PentatonicMinor,
        NumScales
    };

    AutoTuneEngine();

    void prepare(double sampleRate, int maxBlockSize, int numChannels);
    void process(juce::AudioBuffer<float>& buffer);
    void reset();

    int getLatencySamples() const { return shifter.getLatencySamples(); }

    // Parameters
    void setKey(int rootNote);              // 0=C, 1=C#, ..., 11=B
    void setScale(Scale scale);
    void setRetuneSpeed(float ms);          // 0 = instant, 400 = slow
    void setMix(float pct);                 // 0–100
    void setInputGain(float dB);
    void setOutputGain(float dB);

    // Metering
    float getDetectedPitch() const { return detectedPitch; }
    float getDetectedMidiNote() const { return detectedMidiNote; }
    float getTargetMidiNote() const { return targetMidiNote; }
    float getCorrectionCents() const { return correctionCents; }
    float getConfidence() const { return detector.getConfidence(); }

private:
    double sr = 44100.0;
    int numCh = 1;

    PitchDetector detector;
    PitchShifter shifter;

    // Delay line for dry signal (latency compensation)
    juce::AudioBuffer<float> dryDelay;
    int dryDelayWritePos = 0;

    // Pre-allocated mono buffer (avoid allocations on audio thread)
    std::vector<float> monoBuffer;

    // Parameters
    int rootKey = 0;
    Scale currentScale = Chromatic;
    float retuneSpeedMs = 0.0f;
    float mixPct = 100.0f;
    float inputGaindB = 0.0f;
    float outputGaindB = 0.0f;

    // Smoothing state
    float smoothedMidiNote = 0.0f;
    bool smoothingInitialized = false;

    // Metering state
    float detectedPitch = 0.0f;
    float detectedMidiNote = 0.0f;
    float targetMidiNote = 0.0f;
    float correctionCents = 0.0f;

    // Scale note tables (relative to root)
    static constexpr int scaleNotes[NumScales][12] = {
        { 1,1,1,1,1,1,1,1,1,1,1,1 },  // Chromatic
        { 1,0,1,0,1,1,0,1,0,1,0,1 },  // Major
        { 1,0,1,1,0,1,0,1,1,0,1,0 },  // Natural Minor
        { 1,0,1,1,0,1,0,1,1,0,0,1 },  // Harmonic Minor
        { 1,0,1,1,0,1,0,1,0,1,1,0 },  // Dorian
        { 1,0,1,0,1,1,0,1,0,1,1,0 },  // Mixolydian
        { 1,0,1,0,1,0,0,1,0,1,0,0 },  // Pentatonic Major
        { 1,0,0,1,0,1,0,1,0,0,1,0 },  // Pentatonic Minor
    };

    bool isNoteInScale(int midiNoteNumber) const;
    float quantizeToScale(float midiNote) const;
    float freqToMidi(float hz) const;
    float midiToFreq(float midi) const;
};
