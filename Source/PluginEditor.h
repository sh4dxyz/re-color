#pragma once
#include "PluginProcessor.h"

namespace ui
{
// original palette: warm graphite + amber / teal (deliberately no purple)
const juce::Colour bg      { 0xff15181b };
const juce::Colour panel   { 0xff1f2428 };
const juce::Colour edge    { 0xff343c42 };
const juce::Colour text    { 0xffe8e4da };
const juce::Colour dim     { 0xff8a9299 };
const juce::Colour accent  { 0xffffa91f };   // amber
const juce::Colour accent2 { 0xff2fd0b5 };   // teal
}

class CurveEditor : public juce::Component, private juce::Timer
{
public:
    explicit CurveEditor (RecolorProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { lastIdx = -1; }
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void fillShape (int kind);

private:
    void timerCallback() override { repaint(); }
    void paintAt (const juce::MouseEvent&);
    RecolorProcessor& proc;
    int lastIdx = -1;
    float lastVal = 0.f;
};

class RecolorEditor : public juce::AudioProcessorEditor
{
public:
    explicit RecolorEditor (RecolorProcessor&);
    ~RecolorEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct LabelledSlider
    {
        juce::Slider slider { juce::Slider::LinearBar, juce::Slider::NoTextBox };
        juce::Label label;
        std::unique_ptr<juce::SliderParameterAttachment> att;
    };
    void addSlider (LabelledSlider&, const juce::String& id, const juce::String& name, const juce::String& suffix = {});
    void addToggle (juce::TextButton&, std::unique_ptr<juce::ButtonParameterAttachment>&, const juce::String& id, const juce::String& name);
    void addCombo (juce::ComboBox&, std::unique_ptr<juce::ComboBoxParameterAttachment>&, const juce::String& id, const juce::StringArray& items);

    RecolorProcessor& proc;
    struct LNF : juce::LookAndFeel_V4 { LNF(); void drawLinearSlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider::SliderStyle, juce::Slider&) override; } lnf;

    CurveEditor curve;
    LabelledSlider speed, position, skew, gate, attack, decay, gain, mix, shapeFreq;
    juce::TextButton sync, reverse, motion, glitchy, morph, snap;
    juce::TextButton bSine { "Sine" }, bSaw { "Saw" }, bSquare { "Square" }, bNoise { "Noise" }, bReset { "Reset" };
    juce::ComboBox bands, quality, lfoShape;
    std::unique_ptr<juce::ButtonParameterAttachment> aSync, aReverse, aMotion, aGlitchy, aMorph, aSnap;
    std::unique_ptr<juce::ComboBoxParameterAttachment> aBands, aQuality, aShape;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RecolorEditor)
};
