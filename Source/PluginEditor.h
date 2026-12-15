#pragma once
#include "PluginProcessor.h"
#include "Shared.h"

namespace ui
{
// original palette: warm graphite + amber / teal (deliberately no purple)
const juce::Colour bg1     { 0xff1b1f24 };
const juce::Colour bg2     { 0xff0e1114 };
const juce::Colour panel   { 0xff262c32 };
const juce::Colour edge    { 0xff3a434b };
const juce::Colour text    { 0xfff0ece2 };
const juce::Colour dim     { 0xff8b949b };
const juce::Colour amber   { 0xffffa91f };
const juce::Colour amberHi { 0xffffd27a };
const juce::Colour amberLo { 0xffe8641a };
const juce::Colour teal    { 0xff2fd0b5 };
const juce::Colour cream   { 0xfffff1d6 };

inline juce::Font font (float h, bool bold = false)
{
    return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain));
}

enum class Icon { Triangle, Saw, Sine, Square, Noise, Cross, ArrowDown, ArrowRight };

inline void drawIcon (juce::Graphics& g, Icon ic, juce::Rectangle<float> r, juce::Colour c)
{
    r = r.reduced (r.getWidth() * 0.26f, r.getHeight() * 0.29f);
    auto P = [&r] (float x, float y) { return juce::Point<float> (r.getX() + x * r.getWidth(), r.getY() + y * r.getHeight()); };
    juce::Path p;
    switch (ic)
    {
        case Icon::Triangle:
            p.startNewSubPath (P (0, .5f)); p.lineTo (P (.25f, 0)); p.lineTo (P (.75f, 1)); p.lineTo (P (1, .5f)); break;
        case Icon::Saw:
            p.startNewSubPath (P (0, 1)); p.lineTo (P (.5f, 0)); p.lineTo (P (.5f, 1)); p.lineTo (P (1, 0)); break;
        case Icon::Sine:
            for (int i = 0; i <= 32; ++i)
            {
                const float x = (float) i / 32.f;
                const auto pt = P (x, 0.5f - 0.5f * std::sin (juce::MathConstants<float>::twoPi * x));
                if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
            }
            break;
        case Icon::Square:
            p.startNewSubPath (P (0, 1)); p.lineTo (P (0, 0)); p.lineTo (P (.5f, 0));
            p.lineTo (P (.5f, 1)); p.lineTo (P (1, 1)); p.lineTo (P (1, 0)); break;
        case Icon::Noise:
        {
            const float h[7] = { .3f, .9f, .5f, .75f, .2f, .85f, .45f };
            for (int k = 0; k < 7; ++k)
            {
                const float x = (float) k / 6.f;
                p.startNewSubPath (P (x, 0.5f + h[k] * 0.5f)); p.lineTo (P (x, 0.5f - h[k] * 0.5f));
            }
            break;
        }
        case Icon::Cross:
            p.startNewSubPath (P (0, 0)); p.lineTo (P (1, 1)); p.startNewSubPath (P (0, 1)); p.lineTo (P (1, 0)); break;
        case Icon::ArrowDown:
            p.startNewSubPath (P (.5f, 0)); p.lineTo (P (.5f, 1));
            p.startNewSubPath (P (.12f, .6f)); p.lineTo (P (.5f, 1)); p.lineTo (P (.88f, .6f)); break;
        case Icon::ArrowRight:
            p.startNewSubPath (P (0, .5f)); p.lineTo (P (1, .5f));
            p.startNewSubPath (P (.6f, .12f)); p.lineTo (P (1, .5f)); p.lineTo (P (.6f, .88f)); break;
    }
    g.setColour (c);
    g.strokePath (p, juce::PathStrokeType (1.9f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

// keeps a parameter value in sync with a component
struct Bound
{
    Bound (juce::RangedAudioParameter& p, juce::Component& owner)
        : param (p), att (p, [this, &owner] (float v) { value = v; owner.repaint(); })
    {
        att.sendInitialUpdate();
    }
    float value = 0.f;
    juce::RangedAudioParameter& param;
    juce::ParameterAttachment att;
    float norm() const { return param.convertTo0to1 (value); }
    float denorm (float n) const { return param.convertFrom0to1 (juce::jlimit (0.f, 1.f, n)); }
    float defaultValue() const { return param.convertFrom0to1 (param.getDefaultValue()); }
};

using Formatter = std::function<juce::String (float)>;
}

//==============================================================================
// Title + value above a gradient bar
class BarSlider : public juce::Component
{
public:
    BarSlider (juce::RangedAudioParameter& p, juce::String n, ui::Formatter f)
        : b (p, *this), name (std::move (n)), fmt (std::move (f)) {}

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        auto top = r.removeFromTop (22.f);
        g.setFont (ui::font (15.f));
        g.setColour (ui::dim);
        g.drawText (name, top, juce::Justification::centredLeft);
        g.setColour (ui::text);
        g.drawText (fmt (b.value), top, juce::Justification::centredRight);

        auto bar = juce::Rectangle<float> (r.getX(), top.getBottom() + 5.f, r.getWidth(), 11.f);
        g.setColour (ui::panel);
        g.fillRoundedRectangle (bar, 5.5f);
        auto fill = bar.withWidth (juce::jmax (11.f, bar.getWidth() * b.norm()));
        g.setGradientFill (juce::ColourGradient (ui::amberLo, bar.getX(), 0.f, ui::amberHi, bar.getRight(), 0.f, false));
        g.fillRoundedRectangle (fill, 5.5f);
    }
    void mouseDown (const juce::MouseEvent& e) override { b.att.beginGesture(); setFrom (e); }
    void mouseDrag (const juce::MouseEvent& e) override { setFrom (e); }
    void mouseUp (const juce::MouseEvent&) override { b.att.endGesture(); }
    void mouseDoubleClick (const juce::MouseEvent&) override { b.att.setValueAsCompleteGesture (b.defaultValue()); }

private:
    void setFrom (const juce::MouseEvent& e)
    {
        b.att.setValueAsPartOfGesture (b.denorm (e.position.x / (float) getWidth()));
    }
    ui::Bound b;
    juce::String name;
    ui::Formatter fmt;
};

// "Name  value" text, drag to change, double-click to reset
class ParamText : public juce::Component
{
public:
    enum Style { Inline, Stacked };
    ParamText (juce::RangedAudioParameter& p, juce::String n, ui::Formatter f, Style s = Inline, int nameW = 60,
               juce::Justification just = juce::Justification::centredLeft)
        : b (p, *this), name (std::move (n)), fmt (std::move (f)), style (s), nameWidth (nameW), justification (just) {}

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        if (style == Stacked)
        {
            g.setFont (ui::font (17.f)); g.setColour (ui::dim);
            g.drawText (name, r.removeFromTop (r.getHeight() * 0.42f), juce::Justification::centred);
            g.setFont (ui::font (27.f)); g.setColour (ui::text);
            g.drawText (fmt (b.value), r, juce::Justification::centred);
            return;
        }
        g.setFont (ui::font (15.f)); g.setColour (ui::dim);
        g.drawText (name, r.removeFromLeft ((float) nameWidth), justification);
        g.setColour (ui::text);
        g.drawText (fmt (b.value), r, justification);
    }
    void mouseDown (const juce::MouseEvent&) override { b.att.beginGesture(); startNorm = b.norm(); }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        const float d = (float) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY());
        b.att.setValueAsPartOfGesture (b.denorm (startNorm + d / (e.mods.isShiftDown() ? 1200.f : 240.f)));
    }
    void mouseUp (const juce::MouseEvent&) override { b.att.endGesture(); }
    void mouseDoubleClick (const juce::MouseEvent&) override { b.att.setValueAsCompleteGesture (b.defaultValue()); }

private:
    ui::Bound b;
    juce::String name;
    ui::Formatter fmt;
    Style style;
    int nameWidth;
    juce::Justification justification;
    float startNorm = 0.f;
};

// "Prefix  opt1 opt2 opt3" with the selected option underlined, bound to a choice parameter
class OptionRow : public juce::Component
{
public:
    OptionRow (juce::RangedAudioParameter& p, juce::String pre, juce::StringArray opts, int optW, bool pencilIcon = false)
        : b (p, *this), prefix (std::move (pre)), options (std::move (opts)), optWidth (optW), pencil (pencilIcon) {}

    void paint (juce::Graphics& g) override
    {
        const int n = options.size();
        const int firstX = getWidth() - n * optWidth;
        g.setFont (ui::font (15.f));
        g.setColour (ui::dim);
        g.drawText (prefix, juce::Rectangle<int> (0, 0, firstX - 6, getHeight()), juce::Justification::centredRight);
        if (pencil)
        {
            const float x = (float) firstX - 6.f - ui::font (15.f).getStringWidthFloat (prefix) - 18.f, y = (float) getHeight() * 0.5f;
            g.drawLine (x, y + 5.f, x + 9.f, y - 4.f, 2.2f);
            g.drawLine (x - 1.f, y + 6.f, x, y + 5.f, 1.4f);
        }
        const int sel = juce::roundToInt (b.value);
        for (int i = 0; i < n; ++i)
        {
            auto cell = juce::Rectangle<int> (firstX + i * optWidth, 0, optWidth, getHeight());
            g.setColour (i == sel ? ui::text : ui::dim);
            g.drawText (options[i], cell, juce::Justification::centred);
            if (i == sel)
            {
                g.setColour (ui::amber);
                g.fillRect (cell.getCentreX() - 10, getHeight() - 3, 20, 2);
            }
        }
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        const int n = options.size();
        const int i = (e.x - (getWidth() - n * optWidth)) / optWidth;
        if (e.x >= getWidth() - n * optWidth && i >= 0 && i < n)
            b.att.setValueAsCompleteGesture ((float) i);
    }

private:
    ui::Bound b;
    juce::String prefix;
    juce::StringArray options;
    int optWidth;
    bool pencil;
};

// click to flip between two states (bool or 2-item choice)
class ToggleText : public juce::Component
{
public:
    ToggleText (juce::RangedAudioParameter& p, juce::String pre, juce::StringArray st, bool largeStyle, int prefixW = 70,
                juce::Justification just = juce::Justification::centredLeft)
        : b (p, *this), prefix (std::move (pre)), states (std::move (st)), large (largeStyle), prefixWidth (prefixW), justification (just) {}

    void paint (juce::Graphics& g) override
    {
        const juce::String state = states[b.value > 0.5f ? 1 : 0];
        auto r = getLocalBounds().toFloat();
        if (large)
        {
            g.setFont (ui::font (17.f)); g.setColour (ui::dim);
            g.drawText (prefix, r.removeFromTop (r.getHeight() * 0.4f), justification);
            g.setFont (ui::font (27.f)); g.setColour (ui::text);
            g.drawText (state, r, justification);
            return;
        }
        g.setFont (ui::font (15.f)); g.setColour (ui::dim);
        g.drawText (prefix, r.removeFromLeft ((float) prefixWidth), justification);
        g.setColour (ui::text);
        g.drawText (state, r, justification);
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (getLocalBounds().contains (e.getPosition()))
            b.att.setValueAsCompleteGesture (b.value > 0.5f ? 0.f : 1.f);
    }

private:
    ui::Bound b;
    juce::String prefix;
    juce::StringArray states;
    bool large;
    int prefixWidth;
    juce::Justification justification;
};

class IconButton : public juce::Component
{
public:
    explicit IconButton (ui::Icon i) : icon (i) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void setSelected (bool s) { if (selected != s) { selected = s; repaint(); } }
    std::function<void()> onClick;

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (1.f);
        g.setColour (selected ? ui::amber : (isMouseOver() ? ui::edge : ui::panel));
        g.fillRoundedRectangle (r, 6.f);
        ui::drawIcon (g, icon, r, selected ? ui::bg2 : ui::text);
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (getLocalBounds().contains (e.getPosition()) && onClick) onClick();
    }

private:
    ui::Icon icon;
    bool selected = false;
};

// small on/off word (e.g. "snap"): dim when off, bright when on
class SwitchText : public juce::Component
{
public:
    SwitchText (juce::RangedAudioParameter& p, juce::String t) : b (p, *this), label (std::move (t)) {}
    void paint (juce::Graphics& g) override
    {
        g.setFont (ui::font (15.f));
        g.setColour (b.value > 0.5f ? ui::amber : ui::dim);
        g.drawText (label, getLocalBounds(), juce::Justification::centredLeft);
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (getLocalBounds().contains (e.getPosition()))
            b.att.setValueAsCompleteGesture (b.value > 0.5f ? 0.f : 1.f);
    }
private:
    ui::Bound b;
    juce::String label;
};

class ClickText : public juce::Component
{
public:
    explicit ClickText (juce::String t) : label (std::move (t)) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    std::function<void()> onClick;
    void paint (juce::Graphics& g) override
    {
        g.setFont (ui::font (16.f));
        g.setColour (isMouseOver() ? ui::amber : ui::dim);
        g.drawText (label, getLocalBounds(), juce::Justification::centredRight);
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseUp (const juce::MouseEvent& e) override { if (getLocalBounds().contains (e.getPosition()) && onClick) onClick(); }

private:
    juce::String label;
};

//==============================================================================
// the drawing area: drawn curve (teal dots) + live animated gain per band (cream dots) + band gate line
class CurveEditor : public juce::Component, private juce::Timer
{
public:
    explicit CurveEditor (RecolorProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent& e) override { lastIdx = -1; hover (e); paintAt (e); }
    void mouseDrag (const juce::MouseEvent& e) override { hover (e); paintAt (e); }
    void mouseMove (const juce::MouseEvent& e) override { hover (e); }
    void mouseExit (const juce::MouseEvent&) override { hovering = false; }
    void mouseUp (const juce::MouseEvent&) override { lastIdx = -1; }
    void mouseDoubleClick (const juce::MouseEvent&) override { fillShape (4); }
    void fillShape (int kind);
    void regenerate() { const int k = proc.shapeKind.load(); if (k >= 0) fillShape (k); }

private:
    int numBands() const;
    void updatePreview();
    void timerCallback() override;
    void hover (const juce::MouseEvent& e) { hovering = true; hoverX = e.position.x; hoverY = e.position.y; }
    void paintAt (const juce::MouseEvent&);
    float zoomFraction() const;

    RecolorProcessor& proc;
    int lastIdx = -1;
    float lastVal = 0.f;
    bool hovering = false;
    float hoverX = 0.f, hoverY = 0.f;
    int lastBands = -1;
    juce::Random rng;
    float preview[recolor::kCurvePoints] {};
    float shown[recolor::kCurvePoints] {}, live[recolor::kCurvePoints] {}, dotScale[recolor::kCurvePoints] {};
};

//==============================================================================
class RecolorEditor : public juce::AudioProcessorEditor
{
public:
    explicit RecolorEditor (RecolorProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void saveShape();
    void loadShape();
    juce::RangedAudioParameter& par (const char* id) { return *proc.apvts.getParameter (id); }

    RecolorProcessor& proc;
    CurveEditor curve;

    ParamText mix, out, attack, decay, zoom, skew;
    OptionRow drawMode, bands;
    ToggleText morph, quality, direction, timing;
    BarSlider gate, position, shapeFreq, speed;
    IconButton lfoTri { ui::Icon::Triangle }, lfoSaw { ui::Icon::Saw }, lfoSine { ui::Icon::Sine };
    IconButton motionDown { ui::Icon::ArrowDown }, motionRight { ui::Icon::ArrowRight };
    IconButton shSine { ui::Icon::Sine }, shSaw { ui::Icon::Saw }, shSquare { ui::Icon::Square }, shNoise { ui::Icon::Noise }, shReset { ui::Icon::Cross };
    ClickText save { "Save" }, load { "Load" };
    SwitchText snap;
    juce::ParameterAttachment lfoAtt, motionAtt, syncWatch, shapeWatch;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Rectangle<int> lblLfo, lblShape, lblMotion;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RecolorEditor)
};
