#include "PluginEditor.h"
using namespace juce;

//==============================================================================
CurveEditor::CurveEditor (RecolorProcessor& p) : proc (p) { startTimerHz (30); }

void CurveEditor::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (ui::panel);
    g.fillRoundedRectangle (r, 4.f);
    g.setColour (ui::edge);
    g.drawRoundedRectangle (r.reduced (0.5f), 4.f, 1.f);

    auto area = r.reduced (4.f);
    const int n = recolor::kCurvePoints;
    const float w = area.getWidth() / (float) n;
    Path line;
    for (int i = 0; i < n; ++i)
    {
        const float v = proc.curve[(size_t) i].load();
        const float h = v * area.getHeight();
        auto bar = Rectangle<float> (area.getX() + i * w, area.getBottom() - h, jmax (1.f, w - 0.5f), h);
        g.setColour (ui::accent.withAlpha (0.28f));
        g.fillRect (bar);
        const float y = area.getBottom() - h;
        if (i == 0) line.startNewSubPath (area.getX(), y); else line.lineTo (area.getX() + i * w, y);
    }
    g.setColour (ui::accent);
    g.strokePath (line, PathStrokeType (1.6f));
}

void CurveEditor::paintAt (const MouseEvent& e)
{
    auto area = getLocalBounds().toFloat().reduced (4.f);
    const int n = recolor::kCurvePoints;
    const int idx = jlimit (0, n - 1, (int) ((e.position.x - area.getX()) / area.getWidth() * (float) n));
    float v = jlimit (0.f, 1.f, 1.f - (e.position.y - area.getY()) / area.getHeight());
    if (proc.apvts.getRawParameterValue ("snap")->load() > 0.5f)
        v = std::round (v * 16.f) / 16.f;

    const int from = lastIdx < 0 ? idx : lastIdx;
    const float v0 = lastIdx < 0 ? v : lastVal;
    const int lo = jmin (from, idx), hi = jmax (from, idx);
    for (int i = lo; i <= hi; ++i)
    {
        const float t = hi == lo ? 1.f : (float) (i - from) / (float) (idx - from);
        proc.curve[(size_t) i].store (v0 + (v - v0) * jlimit (0.f, 1.f, t));
    }
    lastIdx = idx; lastVal = v;
    repaint();
}

void CurveEditor::mouseDown (const MouseEvent& e) { lastIdx = -1; paintAt (e); }
void CurveEditor::mouseDrag (const MouseEvent& e) { paintAt (e); }
void CurveEditor::mouseDoubleClick (const MouseEvent&) { fillShape (4); }

void CurveEditor::fillShape (int kind)
{
    const float f = proc.apvts.getRawParameterValue ("shapeFreq")->load();
    const bool snap = proc.apvts.getRawParameterValue ("snap")->load() > 0.5f;
    Random rng;
    for (int i = 0; i < recolor::kCurvePoints; ++i)
    {
        const float x = (float) i / (float) recolor::kCurvePoints * f;
        const float fr = x - std::floor (x);
        float v = 0.f;
        switch (kind)
        {
            case 0: v = 0.5f + 0.5f * std::sin (MathConstants<float>::twoPi * x); break;
            case 1: v = fr; break;
            case 2: v = fr < 0.5f ? 1.f : 0.f; break;
            case 3: v = rng.nextFloat(); break;
            default: v = 0.f; break;
        }
        if (snap) v = std::round (v * 16.f) / 16.f;
        proc.curve[(size_t) i].store (v);
    }
    repaint();
}

//==============================================================================
RecolorEditor::LNF::LNF()
{
    setColour (Label::textColourId, ui::text);
    setColour (TextButton::buttonColourId, ui::panel);
    setColour (TextButton::buttonOnColourId, ui::accent);
    setColour (TextButton::textColourOffId, ui::text);
    setColour (TextButton::textColourOnId, ui::bg);
    setColour (ComboBox::backgroundColourId, ui::panel);
    setColour (ComboBox::textColourId, ui::text);
    setColour (ComboBox::outlineColourId, ui::edge);
    setColour (ComboBox::arrowColourId, ui::accent);
    setColour (PopupMenu::backgroundColourId, ui::panel);
    setColour (PopupMenu::textColourId, ui::text);
    setColour (PopupMenu::highlightedBackgroundColourId, ui::accent);
    setColour (PopupMenu::highlightedTextColourId, ui::bg);
}

void RecolorEditor::LNF::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                           Slider::SliderStyle, Slider& s)
{
    auto r = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (0.f, 3.f);
    g.setColour (ui::panel);
    g.fillRoundedRectangle (r, 3.f);
    g.setColour (s.isEnabled() ? ui::accent2 : ui::dim);
    g.fillRoundedRectangle (r.withWidth (jmax (3.f, pos - r.getX())), 3.f);
    g.setColour (ui::edge);
    g.drawRoundedRectangle (r.reduced (0.5f), 3.f, 1.f);
    g.setColour (ui::text);
    g.setFont (Font (FontOptions (11.f)));
    g.drawText (s.getTextFromValue (s.getValue()), r.reduced (6.f, 0.f), Justification::centredRight);
}

void RecolorEditor::addSlider (LabelledSlider& ls, const String& id, const String& name, const String& suffix)
{
    ls.slider.setLookAndFeel (&lnf);
    ls.slider.setPopupDisplayEnabled (false, false, nullptr);
    ls.slider.setTextValueSuffix (suffix);
    ls.slider.setNumDecimalPlacesToDisplay (2);
    addAndMakeVisible (ls.slider);
    ls.label.setText (name, dontSendNotification);
    ls.label.setFont (Font (FontOptions (11.f)));
    ls.label.setColour (Label::textColourId, ui::dim);
    ls.label.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (ls.label);
    ls.att = std::make_unique<SliderParameterAttachment> (*proc.apvts.getParameter (id), ls.slider);
}

void RecolorEditor::addToggle (TextButton& b, std::unique_ptr<ButtonParameterAttachment>& a, const String& id, const String& name)
{
    b.setButtonText (name);
    b.setClickingTogglesState (true);
    b.setLookAndFeel (&lnf);
    addAndMakeVisible (b);
    a = std::make_unique<ButtonParameterAttachment> (*proc.apvts.getParameter (id), b);
}

void RecolorEditor::addCombo (ComboBox& c, std::unique_ptr<ComboBoxParameterAttachment>& a, const String& id, const StringArray& items)
{
    c.addItemList (items, 1);
    c.setLookAndFeel (&lnf);
    addAndMakeVisible (c);
    a = std::make_unique<ComboBoxParameterAttachment> (*proc.apvts.getParameter (id), c);
}

RecolorEditor::RecolorEditor (RecolorProcessor& p)
    : AudioProcessorEditor (&p), proc (p), curve (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (curve);

    addSlider (speed, "speed", "Speed");
    addSlider (position, "position", "Position");
    addSlider (skew, "skew", "Skew");
    addSlider (gate, "gate", "Gate");
    addSlider (attack, "attack", "Attack");
    addSlider (decay, "decay", "Decay");
    addSlider (gain, "gain", "Gain", " dB");
    addSlider (mix, "mix", "Mix", " %");
    addSlider (shapeFreq, "shapeFreq", "Shape Freq");

    addToggle (sync, aSync, "sync", "Sync");
    addToggle (reverse, aReverse, "reverse", "Reverse");
    addToggle (motion, aMotion, "motion", "Scroll");
    addToggle (glitchy, aGlitchy, "glitchy", "Glitchy");
    addToggle (morph, aMorph, "morph", "Morph");
    addToggle (snap, aSnap, "snap", "Snap");

    addCombo (bands, aBands, "bands", { "256", "512", "1024" });
    addCombo (quality, aQuality, "quality", { "2x", "4x" });
    addCombo (lfoShape, aShape, "lfoShape", { "Saw", "Triangle", "Sine" });

    for (auto* b : { &bSine, &bSaw, &bSquare, &bNoise, &bReset })
    {
        b->setLookAndFeel (&lnf);
        addAndMakeVisible (*b);
    }
    bSine.onClick   = [this] { curve.fillShape (0); };
    bSaw.onClick    = [this] { curve.fillShape (1); };
    bSquare.onClick = [this] { curve.fillShape (2); };
    bNoise.onClick  = [this] { curve.fillShape (3); };
    bReset.onClick  = [this] { curve.fillShape (4); };

    setSize (620, 330);
}

RecolorEditor::~RecolorEditor()
{
    for (auto* s : { &speed, &position, &skew, &gate, &attack, &decay, &gain, &mix, &shapeFreq })
        s->slider.setLookAndFeel (nullptr);
    for (auto* b : { &sync, &reverse, &motion, &glitchy, &morph, &snap, &bSine, &bSaw, &bSquare, &bNoise, &bReset })
        b->setLookAndFeel (nullptr);
    for (auto* c : { &bands, &quality, &lfoShape }) c->setLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

void RecolorEditor::paint (Graphics& g)
{
    g.fillAll (ui::bg);
    g.setColour (ui::accent);
    g.setFont (Font (FontOptions (16.f, Font::bold)));
    g.drawText ("re/color", 12, 6, 120, 24, Justification::centredLeft);
    g.setColour (ui::dim);
    g.setFont (Font (FontOptions (10.f)));
    g.drawText ("spectral phaser / vocoder", 90, 8, 200, 20, Justification::centredLeft);
}

void RecolorEditor::resized()
{
    auto r = getLocalBounds().reduced (10);
    auto top = r.removeFromTop (26);
    top.removeFromLeft (200);
    for (auto* b : { &sync, &reverse, &motion, &glitchy, &morph })
        b->setBounds (top.removeFromLeft (62).reduced (2));
    lfoShape.setBounds (top.removeFromRight (80).reduced (2));
    quality.setBounds (top.removeFromRight (50).reduced (2));
    bands.setBounds (top.removeFromRight (62).reduced (2));

    curve.setBounds (r.removeFromTop (130));
    r.removeFromTop (6);

    auto shapes = r.removeFromTop (24);
    for (auto* b : { &bSine, &bSaw, &bSquare, &bNoise, &bReset })
        b->setBounds (shapes.removeFromLeft (62).reduced (2));
    snap.setBounds (shapes.removeFromLeft (56).reduced (2));
    shapeFreq.label.setBounds (shapes.removeFromLeft (70));
    shapeFreq.slider.setBounds (shapes.reduced (2));
    r.removeFromTop (8);

    const int colW = r.getWidth() / 2;
    auto left = r.removeFromLeft (colW).reduced (4, 0);
    auto right = r.reduced (4, 0);
    LabelledSlider* L[] = { &speed, &position, &skew, &gate };
    LabelledSlider* R[] = { &attack, &decay, &gain, &mix };
    for (int i = 0; i < 4; ++i)
    {
        auto a = left.removeFromTop (28);
        L[i]->label.setBounds (a.removeFromLeft (64));
        L[i]->slider.setBounds (a);
        auto b = right.removeFromTop (28);
        R[i]->label.setBounds (b.removeFromLeft (64));
        R[i]->slider.setBounds (b);
    }
}
