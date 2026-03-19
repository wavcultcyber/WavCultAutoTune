#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

/**
 * Custom look-and-feel for the AutoTune plugin.
 * Dark aesthetic with cyan/teal accent — distinct from the Strip's gold.
 */
class AutoTuneLookAndFeel : public juce::LookAndFeel_V4
{
public:
    AutoTuneLookAndFeel()
    {
        setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xFF00E5FF));
        setColour(juce::Slider::rotarySliderOutlineColourId, juce::Colour(0xFF2A2A2A));
        setColour(juce::Slider::thumbColourId, juce::Colour(0xFFFFFFFF));
    }

    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                          juce::Slider& slider) override
    {
        auto radius = (float)juce::jmin(width / 2, height / 2) - 4.0f;
        auto centreX = (float)x + (float)width * 0.5f;
        auto centreY = (float)y + (float)height * 0.5f;
        auto angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

        // Background circle
        g.setColour(juce::Colour(0xFF1A1A1A));
        g.fillEllipse(centreX - radius, centreY - radius, radius * 2.0f, radius * 2.0f);

        // Outline
        g.setColour(juce::Colour(0xFF3A3A3A));
        g.drawEllipse(centreX - radius, centreY - radius, radius * 2.0f, radius * 2.0f, 1.5f);

        // Arc (value indicator)
        auto arcRadius = radius - 3.0f;
        juce::Path arc;
        arc.addCentredArc(centreX, centreY, arcRadius, arcRadius, 0.0f,
                          rotaryStartAngle, angle, true);
        auto colour = slider.findColour(juce::Slider::rotarySliderFillColourId);
        g.setColour(colour);
        g.strokePath(arc, juce::PathStrokeType(3.0f, juce::PathStrokeType::curved,
                                                juce::PathStrokeType::rounded));

        // Pointer
        juce::Path pointer;
        auto pointerLength = radius * 0.6f;
        auto pointerThickness = 2.5f;
        pointer.addRectangle(-pointerThickness * 0.5f, -pointerLength, pointerThickness, pointerLength);
        pointer.applyTransform(juce::AffineTransform::rotation(angle).translated(centreX, centreY));
        g.setColour(juce::Colour(0xFFDDDDDD));
        g.fillPath(pointer);
    }

    void drawComboBox(juce::Graphics& g, int width, int height, bool,
                      int, int, int, int, juce::ComboBox& box) override
    {
        g.setColour(juce::Colour(0xFF2A2A2A));
        g.fillRoundedRectangle(0.0f, 0.0f, (float)width, (float)height, 4.0f);
        g.setColour(juce::Colour(0xFF3A3A3A));
        g.drawRoundedRectangle(0.5f, 0.5f, (float)width - 1.0f, (float)height - 1.0f, 4.0f, 1.0f);

        // Arrow
        juce::Path arrow;
        float arrowX = (float)width - 18.0f;
        float arrowY = (float)height * 0.5f - 2.0f;
        arrow.addTriangle(arrowX, arrowY, arrowX + 8.0f, arrowY, arrowX + 4.0f, arrowY + 6.0f);
        g.setColour(box.findColour(juce::ComboBox::textColourId).withAlpha(0.6f));
        g.fillPath(arrow);
    }
};

class WavCultAutoTuneEditor : public juce::AudioProcessorEditor,
                               private juce::Timer
{
public:
    WavCultAutoTuneEditor(WavCultAutoTuneProcessor&);
    ~WavCultAutoTuneEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    WavCultAutoTuneProcessor& processor;
    AutoTuneLookAndFeel lnf;

    void timerCallback() override;

    struct LabeledKnob {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    // Logo
    juce::Image logoImage;

    // Key & Scale selectors
    juce::ComboBox keyBox, scaleBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> keyAtt, scaleAtt;

    // Knobs
    LabeledKnob retuneSpeed, mix, inputGain, outputGain;

    // Metering state
    float meterDetectedPitch = 0.0f;
    float meterDetectedMidi = 0.0f;
    float meterTargetMidi = 0.0f;
    float meterCorrectionCents = 0.0f;
    float meterConfidence = 0.0f;

    void setupKnob(LabeledKnob& knob, const juce::String& paramId,
                   const juce::String& name, juce::Colour colour);

    // Note name helper
    static juce::String midiNoteToName(float midiNote);
    static juce::String midiNoteToCentsString(float midiNote);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(WavCultAutoTuneEditor)
};
