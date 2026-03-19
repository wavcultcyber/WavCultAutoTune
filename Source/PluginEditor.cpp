#include "PluginEditor.h"
#include "BinaryData.h"

static const juce::Colour kBgColour       (0xFF0D0D0D);
static const juce::Colour kSectionBg      (0xFF1A1A1A);
static const juce::Colour kSectionBorder  (0xFF333333);
static const juce::Colour kTextColour     (0xFFCCCCCC);
static const juce::Colour kAccentColour   (0xFF00E5FF);   // Cyan/Teal
static const juce::Colour kPitchOk        (0xFF4CAF50);   // Green — on pitch
static const juce::Colour kPitchOff       (0xFFFF5252);   // Red — off pitch

WavCultAutoTuneEditor::WavCultAutoTuneEditor(WavCultAutoTuneProcessor& p)
    : AudioProcessorEditor(&p), processor(p)
{
    setLookAndFeel(&lnf);
    setSize(520, 420);

    // Load logo
    logoImage = juce::ImageCache::getFromMemory(BinaryData::wavcult_logo_png,
                                                 BinaryData::wavcult_logo_pngSize);

    auto& apvts = processor.getAPVTS();

    // Key selector
    keyBox.addItemList({"C", "C#", "D", "D#", "E", "F",
                        "F#", "G", "G#", "A", "A#", "B"}, 1);
    keyBox.setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xFF2A2A2A));
    keyBox.setColour(juce::ComboBox::textColourId, kAccentColour);
    addAndMakeVisible(keyBox);
    keyAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        apvts, "key", keyBox);

    // Scale selector
    scaleBox.addItemList({"Chromatic", "Major", "Natural Minor", "Harmonic Minor",
                          "Dorian", "Mixolydian", "Penta Major", "Penta Minor"}, 1);
    scaleBox.setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xFF2A2A2A));
    scaleBox.setColour(juce::ComboBox::textColourId, kAccentColour);
    addAndMakeVisible(scaleBox);
    scaleAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
        apvts, "scale", scaleBox);

    // Knobs
    setupKnob(retuneSpeed, "retuneSpeed", "RETUNE", kAccentColour);
    setupKnob(mix,         "mix",         "MIX",    kAccentColour);
    setupKnob(inputGain,   "inputGain",   "INPUT",  kTextColour);
    setupKnob(outputGain,  "outputGain",  "OUTPUT", kTextColour);

    startTimerHz(30);
}

WavCultAutoTuneEditor::~WavCultAutoTuneEditor()
{
    setLookAndFeel(nullptr);
}

void WavCultAutoTuneEditor::setupKnob(LabeledKnob& knob, const juce::String& paramId,
                                       const juce::String& name, juce::Colour colour)
{
    knob.slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    knob.slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 60, 14);
    knob.slider.setColour(juce::Slider::rotarySliderFillColourId, colour);
    knob.slider.setColour(juce::Slider::textBoxTextColourId, kTextColour);
    knob.slider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    addAndMakeVisible(knob.slider);

    knob.label.setText(name, juce::dontSendNotification);
    knob.label.setJustificationType(juce::Justification::centred);
    knob.label.setColour(juce::Label::textColourId, colour.withAlpha(0.8f));
    knob.label.setFont(juce::FontOptions(10.0f, juce::Font::bold));
    addAndMakeVisible(knob.label);

    knob.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        processor.getAPVTS(), paramId, knob.slider);
}

juce::String WavCultAutoTuneEditor::midiNoteToName(float midiNote)
{
    if (midiNote <= 0.0f) return "---";

    static const char* noteNames[] = { "C", "C#", "D", "D#", "E", "F",
                                        "F#", "G", "G#", "A", "A#", "B" };
    int rounded = (int)std::round(midiNote);
    int note = ((rounded % 12) + 12) % 12;
    int octave = (rounded / 12) - 1;
    return juce::String(noteNames[note]) + juce::String(octave);
}

juce::String WavCultAutoTuneEditor::midiNoteToCentsString(float midiNote)
{
    if (midiNote <= 0.0f) return "";

    int rounded = (int)std::round(midiNote);
    float cents = (midiNote - (float)rounded) * 100.0f;
    if (cents >= 0.0f)
        return "+" + juce::String((int)cents) + "ct";
    else
        return juce::String((int)cents) + "ct";
}

void WavCultAutoTuneEditor::paint(juce::Graphics& g)
{
    g.fillAll(kBgColour);

    // Logo
    if (logoImage.isValid())
    {
        int logoSize = 28;
        float logoAspect = (float)logoImage.getWidth() / (float)logoImage.getHeight();
        int logoW = (int)((float)logoSize * logoAspect);
        g.setOpacity(0.9f);
        g.drawImage(logoImage, 12, 6, logoW, logoSize,
                     0, 0, logoImage.getWidth(), logoImage.getHeight());
        g.setOpacity(1.0f);
    }

    // Title
    g.setColour(juce::Colours::white);
    g.setFont(juce::FontOptions(18.0f, juce::Font::bold));
    g.drawText("WAVCULT AUTOTUNE", 0, 4, getWidth(), 24, juce::Justification::centred);

    g.setFont(juce::FontOptions(9.0f));
    g.setColour(juce::Colour(0xFF666666));
    g.drawText("PITCH CORRECTION", 0, 22, getWidth(), 14, juce::Justification::centred);

    // --- Key/Scale section background ---
    g.setColour(kSectionBg);
    g.fillRoundedRectangle(12.0f, 44.0f, 496.0f, 50.0f, 6.0f);
    g.setColour(kSectionBorder);
    g.drawRoundedRectangle(12.0f, 44.0f, 496.0f, 50.0f, 6.0f, 1.0f);
    g.setColour(kAccentColour);
    g.fillRoundedRectangle(14.0f, 45.0f, 492.0f, 2.0f, 1.0f);

    g.setColour(kTextColour);
    g.setFont(juce::FontOptions(10.0f, juce::Font::bold));
    g.drawText("KEY", 24, 52, 30, 14, juce::Justification::centredLeft);
    g.drawText("SCALE", 195, 52, 40, 14, juce::Justification::centredLeft);

    // --- Controls section background ---
    g.setColour(kSectionBg);
    g.fillRoundedRectangle(12.0f, 102.0f, 496.0f, 130.0f, 6.0f);
    g.setColour(kSectionBorder);
    g.drawRoundedRectangle(12.0f, 102.0f, 496.0f, 130.0f, 6.0f, 1.0f);
    g.setColour(kAccentColour);
    g.fillRoundedRectangle(14.0f, 103.0f, 492.0f, 2.0f, 1.0f);

    g.setColour(kAccentColour);
    g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
    g.drawText("CONTROLS", 12, 106, 496, 16, juce::Justification::centred);

    // --- Pitch Display section ---
    g.setColour(kSectionBg);
    g.fillRoundedRectangle(12.0f, 240.0f, 496.0f, 168.0f, 6.0f);
    g.setColour(kSectionBorder);
    g.drawRoundedRectangle(12.0f, 240.0f, 496.0f, 168.0f, 6.0f, 1.0f);
    g.setColour(kAccentColour);
    g.fillRoundedRectangle(14.0f, 241.0f, 492.0f, 2.0f, 1.0f);

    g.setColour(kAccentColour);
    g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
    g.drawText("PITCH MONITOR", 12, 244, 496, 16, juce::Justification::centred);

    // --- Pitch display content ---
    int pitchY = 268;

    // Detected note (large)
    juce::String detectedNote = midiNoteToName(meterDetectedMidi);
    juce::String detectedCents = midiNoteToCentsString(meterDetectedMidi);
    juce::String targetNote = midiNoteToName(meterTargetMidi);

    // Big detected note display
    g.setFont(juce::FontOptions(48.0f, juce::Font::bold));
    if (meterConfidence > 0.3f)
    {
        float absCorrection = std::abs(meterCorrectionCents);
        if (absCorrection < 10.0f)
            g.setColour(kPitchOk);
        else if (absCorrection < 30.0f)
            g.setColour(kAccentColour);
        else
            g.setColour(kPitchOff);
    }
    else
    {
        g.setColour(juce::Colour(0xFF444444));
    }
    g.drawText(detectedNote, 40, pitchY, 200, 56, juce::Justification::centredLeft);

    // Cents display
    g.setFont(juce::FontOptions(20.0f));
    g.drawText(detectedCents, 200, pitchY + 12, 80, 30, juce::Justification::centredLeft);

    // Detected frequency
    g.setFont(juce::FontOptions(12.0f));
    g.setColour(kTextColour.withAlpha(0.6f));
    if (meterDetectedPitch > 0.0f)
        g.drawText(juce::String(meterDetectedPitch, 1) + " Hz",
                   40, pitchY + 58, 150, 16, juce::Justification::centredLeft);
    else
        g.drawText("--- Hz", 40, pitchY + 58, 150, 16, juce::Justification::centredLeft);

    // Target note display
    g.setColour(kTextColour);
    g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
    g.drawText("TARGET", 340, pitchY, 80, 14, juce::Justification::centred);

    g.setFont(juce::FontOptions(32.0f, juce::Font::bold));
    g.setColour(kAccentColour);
    g.drawText(targetNote, 320, pitchY + 14, 120, 42, juce::Justification::centred);

    // Correction amount bar
    int barY = pitchY + 90;
    int barW = 400;
    int barH = 16;
    int barX = (getWidth() - barW) / 2;

    // Background
    g.setColour(juce::Colour(0xFF1A1A1A));
    g.fillRoundedRectangle((float)barX, (float)barY, (float)barW, (float)barH, 3.0f);

    // Center line
    g.setColour(juce::Colour(0xFF333333));
    g.drawLine((float)(barX + barW / 2), (float)barY,
               (float)(barX + barW / 2), (float)(barY + barH), 1.0f);

    // Correction indicator
    if (meterConfidence > 0.3f)
    {
        float cents = juce::jlimit(-50.0f, 50.0f, meterCorrectionCents);
        float normPos = cents / 50.0f;  // -1 to 1
        int indicatorX = barX + barW / 2 + (int)(normPos * (float)(barW / 2));
        int indicatorW = 6;

        float absC = std::abs(cents);
        juce::Colour barCol = absC < 10.0f ? kPitchOk : (absC < 30.0f ? kAccentColour : kPitchOff);
        g.setColour(barCol);
        g.fillRoundedRectangle((float)(indicatorX - indicatorW / 2), (float)barY + 1.0f,
                                (float)indicatorW, (float)barH - 2.0f, 2.0f);
    }

    // Cent labels
    g.setColour(kTextColour.withAlpha(0.4f));
    g.setFont(juce::FontOptions(9.0f));
    g.drawText("-50ct", barX, barY + barH + 1, 40, 12, juce::Justification::centredLeft);
    g.drawText("0", barX + barW / 2 - 8, barY + barH + 1, 16, 12, juce::Justification::centred);
    g.drawText("+50ct", barX + barW - 40, barY + barH + 1, 40, 12, juce::Justification::centredRight);

    // Confidence indicator
    g.setFont(juce::FontOptions(9.0f));
    g.setColour(kTextColour.withAlpha(0.5f));
    juce::String confStr = "Confidence: " + juce::String((int)(meterConfidence * 100.0f)) + "%";
    g.drawText(confStr, barX, barY + barH + 14, barW, 12, juce::Justification::centred);
}

void WavCultAutoTuneEditor::resized()
{
    int knobW = 70;
    int knobH = 70;
    int labelH = 14;

    auto placeKnob = [&](LabeledKnob& knob, int x, int y) {
        knob.slider.setBounds(x, y, knobW, knobH);
        knob.label.setBounds(x, y + knobH, knobW, labelH);
    };

    // Key & Scale dropdowns
    keyBox.setBounds(58, 50, 120, 24);
    scaleBox.setBounds(240, 50, 140, 24);

    // Knobs row
    int knobY = 124;
    int startX = 40;
    int spacing = 115;

    placeKnob(retuneSpeed, startX, knobY);
    placeKnob(mix, startX + spacing, knobY);
    placeKnob(inputGain, startX + spacing * 2, knobY);
    placeKnob(outputGain, startX + spacing * 3, knobY);
}

void WavCultAutoTuneEditor::timerCallback()
{
    meterDetectedPitch = processor.getDetectedPitch();
    meterDetectedMidi = processor.getDetectedMidiNote();
    meterTargetMidi = processor.getTargetMidiNote();
    meterCorrectionCents = processor.getCorrectionCents();
    meterConfidence = processor.getConfidence();
    repaint();
}

juce::AudioProcessorEditor* WavCultAutoTuneProcessor::createEditor()
{
    return new WavCultAutoTuneEditor(*this);
}
