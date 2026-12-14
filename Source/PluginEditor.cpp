#include "PluginEditor.h"
using namespace juce;

//==============================================================================
CurveEditor::CurveEditor (RecolorProcessor& p) : proc (p)
{
    startTimerHz (60);
}

float CurveEditor::zoomFraction() const
{
    return jlimit (0.01f, 1.f, proc.apvts.getRawParameterValue ("zoom")->load() / 100.f);
}

void CurveEditor::timerCallback()
{
    const int n = recolor::kCurvePoints;
    const float z = zoomFraction();
    const float w = (float) getWidth();
    for (int i = 0; i < n; ++i)
    {
        shown[i] += (proc.curve[(size_t) i].load() - shown[i]) * 0.35f;
        live[i]  += (proc.maskView[(size_t) i].load() - live[i]) * 0.5f;

        float target = 1.f;
        if (hovering)
        {
            const float x = ((float) i + 0.5f) / (float) n / z * w;
            const float d = (x - hoverX) / 26.f;
            target = 1.f + 2.4f * std::exp (-d * d);
        }
        dotScale[i] += (target - dotScale[i]) * 0.3f;
    }
    repaint();
}

void CurveEditor::paint (Graphics& g)
{
    const int n = recolor::kCurvePoints;
    const float z = zoomFraction();
    auto area = getLocalBounds().toFloat();
    const float baseY = area.getBottom() - 3.f;
    const float top = area.getY() + 6.f;
    const float colW = area.getWidth() / ((float) n * z);

    for (int i = 0; i < n; ++i)
    {
        const float xn = ((float) i + 0.5f) / (float) n / z;
        if (xn > 1.f) break;
        const float x = area.getX() + xn * area.getWidth();

        // gate line: gaps where the band is muted
        const float m = proc.maskView[(size_t) i].load();
        if (m > 0.001f)
        {
            g.setColour (ui::amber.withAlpha (0.45f + 0.55f * jmin (1.f, live[i])));
            g.fillRect (x - colW * 0.5f, baseY - 1.f, colW + 0.5f, 2.f);
        }

        // drawn curve
        const float y = baseY - 4.f - shown[i] * (baseY - 4.f - top);
        const float rad = 1.7f * dotScale[i];
        g.setColour (ui::teal.withAlpha (jlimit (0.45f, 1.f, 0.55f + 0.2f * dotScale[i])));
        g.fillEllipse (x - rad, y - rad, rad * 2.f, rad * 2.f);

        // animated live gain
        if (m > 0.001f)
        {
            const float yl = baseY - 4.f - jlimit (0.f, 1.f, live[i]) * (baseY - 4.f - top);
            g.setColour (ui::cream.withAlpha (0.85f));
            g.fillEllipse (x - 1.2f, yl - 1.2f, 2.4f, 2.4f);
        }
    }
}

void CurveEditor::paintAt (const MouseEvent& e)
{
    const int n = recolor::kCurvePoints;
    const float z = zoomFraction();
    auto area = getLocalBounds().toFloat();
    const int idx = jlimit (0, n - 1, (int) (e.position.x / area.getWidth() * z * (float) n));
    const float top = area.getY() + 6.f, bottom = area.getBottom() - 7.f;
    float v = jlimit (0.f, 1.f, (bottom - e.position.y) / (bottom - top));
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
}

void CurveEditor::fillShape (int kind)
{
    const float f = 0.01f + 159.99f * proc.apvts.getRawParameterValue ("shapeFreq")->load();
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
}

//==============================================================================
static String pct (float v) { return String (roundToInt (v)) + " %"; }

RecolorEditor::RecolorEditor (RecolorProcessor& p)
    : AudioProcessorEditor (&p), proc (p), curve (p),
      mix (par ("mix"), "Mix", pct, ParamText::Inline, 38),
      out (par ("gain"), "Out", [] (float v) { return String (v, 1) + " dB"; }, ParamText::Inline, 34),
      attack (par ("attack"), "Attack", [this] (float f) {
                  return String ((double) f * proc.hopSamples.load() / proc.sampleRateHz.load() * 1000.0, 2) + " ms"; },
              ParamText::Inline, 56),
      decay (par ("decay"), "Decay", [this] (float f) {
                 return String ((double) f * proc.hopSamples.load() / proc.sampleRateHz.load() * 1000.0, 2) + " ms"; },
             ParamText::Inline, 50),
      zoom (par ("zoom"), "Zoom", pct, ParamText::Inline, 44),
      skew (par ("skew"), "Time Skew", [] (float v) { return String (roundToInt (v * 100.f)) + " %"; }, ParamText::Stacked),
      drawMode (par ("glitchy"), "Draw Mode", { "Normal", "Glitchy" }, 56, true),
      bands (par ("bands"), "Bands", { "256", "512", "1024" }, 44),
      morph (par ("morph"), "Morph", { "Off", "On" }, false, 50),
      quality (par ("quality"), "Quality", { "Low", "High" }, false, 56),
      direction (par ("reverse"), "Direction", { "Forward", "Reverse" }, true),
      timing (par ("sync"), "Timing", { "Free", "Sync" }, true, 70, Justification::centredRight),
      gate (par ("gate"), "Spectral Gate", [] (float v) { return String (roundToInt (v * 100.f)) + "%"; }),
      position (par ("position"), "LFO Position", [] (float v) { return String (roundToInt (v * 100.f)) + "%"; }),
      shapeFreq (par ("shapeFreq"), "Shape Freq", [] (float v) { return String (roundToInt (v * 100.f)) + "%"; }),
      speed (par ("speed"), "Speed", [this] (float v) -> String {
                 if (proc.apvts.getRawParameterValue ("sync")->load() > 0.5f)
                     return String (recolor::kSyncLabels[recolor::syncIndex (v)]);
                 return String (v, 2) + " Hz"; }),
      lfoAtt (par ("lfoShape"), [this] (float v) {
                  const int i = roundToInt (v);   // 0 saw, 1 triangle, 2 sine
                  lfoTri.setSelected (i == 1); lfoSaw.setSelected (i == 0); lfoSine.setSelected (i == 2); }),
      motionAtt (par ("motion"), [this] (float v) {
                  motionDown.setSelected (v < 0.5f); motionRight.setSelected (v >= 0.5f); }),
      syncWatch (par ("sync"), [this] (float) { speed.repaint(); })
{
    for (Component* c : std::initializer_list<Component*> { &curve, &mix, &out, &attack, &decay, &zoom, &skew, &drawMode, &bands,
                                                              &morph, &quality, &direction, &timing, &gate, &position, &shapeFreq, &speed,
                                                              &lfoTri, &lfoSaw, &lfoSine, &motionDown, &motionRight,
                                                              &shSine, &shSaw, &shSquare, &shNoise, &shReset, &save, &load })
        addAndMakeVisible (c);

    lfoTri.onClick  = [this] { lfoAtt.setValueAsCompleteGesture (1.f); };
    lfoSaw.onClick  = [this] { lfoAtt.setValueAsCompleteGesture (0.f); };
    lfoSine.onClick = [this] { lfoAtt.setValueAsCompleteGesture (2.f); };
    motionDown.onClick  = [this] { motionAtt.setValueAsCompleteGesture (0.f); };
    motionRight.onClick = [this] { motionAtt.setValueAsCompleteGesture (1.f); };
    lfoAtt.sendInitialUpdate();
    motionAtt.sendInitialUpdate();

    shSine.onClick   = [this] { curve.fillShape (0); };
    shSaw.onClick    = [this] { curve.fillShape (1); };
    shSquare.onClick = [this] { curve.fillShape (2); };
    shNoise.onClick  = [this] { curve.fillShape (3); };
    shReset.onClick  = [this] { curve.fillShape (4); };
    save.onClick = [this] { saveShape(); };
    load.onClick = [this] { loadShape(); };

    setSize (640, 510);
}

void RecolorEditor::saveShape()
{
    chooser = std::make_unique<FileChooser> ("Save shape", File::getSpecialLocation (File::userDocumentsDirectory), "*.rcshape");
    chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting,
                          [this] (const FileChooser& fc)
                          {
                              auto f = fc.getResult();
                              if (f == File()) return;
                              f = f.withFileExtension ("rcshape");
                              String s;
                              for (auto& c : proc.curve) s << String (c.load(), 5) << "\n";
                              f.replaceWithText (s);
                          });
}

void RecolorEditor::loadShape()
{
    chooser = std::make_unique<FileChooser> ("Load shape", File::getSpecialLocation (File::userDocumentsDirectory), "*.rcshape");
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                          [this] (const FileChooser& fc)
                          {
                              auto f = fc.getResult();
                              if (! f.existsAsFile()) return;
                              StringArray lines;
                              lines.addLines (f.loadFileAsString());
                              std::vector<float> v;
                              for (auto& l : lines) if (l.trim().isNotEmpty()) v.push_back (l.getFloatValue());
                              proc.setCurveFromVector (v);
                          });
}

void RecolorEditor::paint (Graphics& g)
{
    g.setGradientFill (ColourGradient (ui::bg1, 0.f, 0.f, ui::bg2, 0.f, (float) getHeight(), false));
    g.fillAll();

    g.setColour (ui::text);
    g.setFont (ui::font (26.f, true));
    g.drawText ("re/color", 18, 10, 200, 34, Justification::centredLeft);

    g.setColour (ui::text);
    g.setFont (ui::font (15.f, true));
    g.drawText ("Frequency Bands", 18, 54, 140, 20, Justification::centredLeft);

    g.setColour (ui::dim);
    g.setFont (ui::font (17.f));
    g.drawText ("LFO Shape", lblLfo, Justification::centred);
    g.drawText ("Shape", lblShape, Justification::centredLeft);
    g.drawText ("Motion", lblMotion, Justification::centred);
}

void RecolorEditor::resized()
{
    const int L = 18, R = getWidth() - 18;

    out.setBounds (R - 100, 14, 100, 26);
    mix.setBounds (R - 100 - 20 - 110, 14, 110, 26);

    attack.setBounds (160, 54, 118, 20);
    decay.setBounds (290, 54, 112, 20);
    drawMode.setBounds (R - 210, 54, 210, 20);

    curve.setBounds (L, 84, R - L, 138);

    zoom.setBounds (L, 230, 120, 20);
    morph.setBounds (180, 230, 100, 20);
    quality.setBounds (292, 230, 112, 20);
    bands.setBounds (R - 200, 230, 200, 20);

    const int colW = 188, gap = (R - L - 3 * colW) / 2;
    const int x0 = L, x1 = L + colW + gap, x2 = L + 2 * (colW + gap);
    const int rowY[3] = { 266, 344, 422 };

    // row A
    gate.setBounds (x0, rowY[0], colW, 44);
    position.setBounds (x2, rowY[0], colW, 44);
    // row C
    shapeFreq.setBounds (x0, rowY[2], colW, 44);
    speed.setBounds (x2, rowY[2], colW, 44);

    // LFO shape icons (centre column)
    const int bs = 38, bg = 8;
    auto centreRow = [&] (int y, std::initializer_list<IconButton*> btns)
    {
        const int total = (int) btns.size() * bs + ((int) btns.size() - 1) * bg;
        int x = x1 + (colW - total) / 2;
        for (auto* b : btns) { b->setBounds (x, y, bs, bs); x += bs + bg; }
    };
    centreRow (rowY[0] + 26, { &lfoTri, &lfoSaw, &lfoSine });
    centreRow (rowY[2] + 26, { &motionDown, &motionRight });
    lblLfo = { x1, rowY[0] - 2, colW, 24 };
    lblMotion = { x1, rowY[2] - 2, colW, 24 };
    lblShape = { x0, rowY[1], 80, 22 };
    skew.setBounds (x1, rowY[1] - 2, colW, 58);

    // shape row (left)
    {
        const int bw = 34, g2 = 4;
        int x = x0;
        for (auto* b : { &shSine, &shSaw, &shSquare, &shNoise, &shReset })
        {
            b->setBounds (x, rowY[1] + 26, bw, bw);
            x += bw + g2;
        }
        load.setBounds (x0 + colW - 40, rowY[1], 40, 22);
        save.setBounds (x0 + colW - 40 - 46, rowY[1], 44, 22);
    }

    // direction / timing (right)
    direction.setBounds (x2, rowY[1] - 2, colW / 2 + 6, 58);
    timing.setBounds (x2 + colW / 2 + 6, rowY[1] - 2, colW - colW / 2 - 6, 58);
}
