#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Shared.h"

using namespace juce;

static const int kBands[4] = { 256, 512, 1024, 2048 };
static const int kOverlap[2] = { 2, 4 };

AudioProcessorValueTreeState::ParameterLayout RecolorProcessor::createLayout()
{
    using P = AudioParameterFloat;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    p.push_back (std::make_unique<P> (ParameterID { "speed", 1 }, "LFO Speed", NormalisableRange<float> (0.99f, 12.f), 7.5f));
    p.push_back (std::make_unique<P> (ParameterID { "position", 1 }, "LFO Position", NormalisableRange<float> (0.f, 1.f), 1.f));
    p.push_back (std::make_unique<P> (ParameterID { "skew", 1 }, "Skew", NormalisableRange<float> (0.01f, 4.f, 0.f, 0.5f), 1.f));
    p.push_back (std::make_unique<P> (ParameterID { "gate", 1 }, "Spectral Gate", NormalisableRange<float> (0.f, 1.f), 0.f));
    p.push_back (std::make_unique<P> (ParameterID { "attack", 1 }, "Smoothing Attack", NormalisableRange<float> (0.f, 100.f), 0.f));
    p.push_back (std::make_unique<P> (ParameterID { "decay", 1 }, "Smoothing Decay", NormalisableRange<float> (0.f, 100.f), 0.f));
    p.push_back (std::make_unique<P> (ParameterID { "gain", 1 }, "Gain", NormalisableRange<float> (-24.f, 24.f), 0.f));
    p.push_back (std::make_unique<P> (ParameterID { "mix", 1 }, "Mix", NormalisableRange<float> (0.f, 100.f), 100.f));
    p.push_back (std::make_unique<P> (ParameterID { "shapeFreq", 1 }, "Shape Frequency", NormalisableRange<float> (0.f, 1.f), 0.47f));
    p.push_back (std::make_unique<P> (ParameterID { "zoom", 1 }, "Zoom", NormalisableRange<float> (1.f, 100.f), 100.f));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "bands", 1 }, "Bands", StringArray { "256", "512", "1024", "2048" }, 0));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "quality", 1 }, "Quality", StringArray { "2x", "4x" }, 1));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "lfoShape", 1 }, "LFO Shape", StringArray { "Saw", "Triangle", "Sine" }, 1));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "sync", 1 }, "Sync", true));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "reverse", 1 }, "Direction", false));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "motion", 1 }, "Motion", false));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "glitchy", 1 }, "Draw Mode Glitchy", false));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "morph", 1 }, "Morph (Sidechain)", false));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "snap", 1 }, "Snap", false));
    return { p.begin(), p.end() };
}

RecolorProcessor::RecolorProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", AudioChannelSet::stereo(), true)
                          .withInput ("Sidechain", AudioChannelSet::stereo(), false)
                          .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    for (auto& c : curve) c.store (0.f);
    for (auto& m : maskView) m.store (0.f);
    for (int b = 0; b < 4; ++b)
        for (int q = 0; q < 2; ++q)
            engines[b][q] = std::make_unique<recolor::SpectralEngine> (kBands[b], kOverlap[q]);
}

bool RecolorProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    if (l.getMainOutputChannelSet() != AudioChannelSet::stereo()) return false;
    if (l.getMainInputChannelSet() != AudioChannelSet::stereo()) return false;
    auto sc = l.getChannelSet (true, 1);
    return sc.isDisabled() || sc == AudioChannelSet::stereo() || sc == AudioChannelSet::mono();
}

int RecolorProcessor::bandsIndex() const
{
    return juce::jlimit (0, 3, (int) *apvts.getRawParameterValue ("bands"));
}

void RecolorProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    sampleRateHz.store (sampleRate);
    for (auto& row : engines)
        for (auto& e : row) e->reset();
    for (auto& r : dryRing) r.assign (16384, 0.f);
    dryPos = 0;
    wetL.assign ((size_t) samplesPerBlock + 64, 0.f);
    wetR.assign ((size_t) samplesPerBlock + 64, 0.f);
    scMono.assign ((size_t) samplesPerBlock + 64, 0.f);
    activeBands = activeQuality = -1;
    prevGain = 1.f; prevMix = 1.f;
    setLatencySamples (kBands[bandsIndex()] * 2);
}

void RecolorProcessor::handleAsyncUpdate()
{
    setLatencySamples (kBands[bandsIndex()] * 2);
}

void RecolorProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if ((int) wetL.size() < n) { wetL.assign ((size_t) n, 0.f); wetR.assign ((size_t) n, 0.f); scMono.assign ((size_t) n, 0.f); }

    const int bi = bandsIndex();
    const int qi = (int) *apvts.getRawParameterValue ("quality");
    if (bi != activeBands || qi != activeQuality)
    {
        engines[bi][qi]->reset();
        if (bi != activeBands) triggerAsyncUpdate();
        activeBands = bi; activeQuality = qi;
        std::fill (dryRing[0].begin(), dryRing[0].end(), 0.f);
        std::fill (dryRing[1].begin(), dryRing[1].end(), 0.f);
    }
    auto& eng = *engines[bi][qi];

    for (int i = 0; i < recolor::kCurvePoints; ++i) curveCopy[(size_t) i] = curve[(size_t) i].load();

    // host info
    double bpm = 120.0; bool playing = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            playing = pos->getIsPlaying();
        }
    if (playing && ! wasPlaying) eng.resetPhase();
    wasPlaying = playing;

    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };

    recolor::FrameParams fp;
    fp.lfoShape = (int) get ("lfoShape");
    fp.motion = get ("motion") > 0.5f ? 1 : 0;
    fp.gate = get ("gate");
    fp.skew = get ("skew");
    fp.glitchy = false;   // Draw Mode only changes how the curve is drawn
    fp.morph = get ("morph") > 0.5f && getBusesLayout().getChannelSet (true, 1).size() > 0;
    fp.attackFrames = get ("attack");
    fp.decayFrames = get ("decay");
    fp.lfoOffset = get ("position");
    fp.curve = curveCopy.data();

    double rateHz;
    const float speed = get ("speed");
    if (get ("sync") > 0.5f)
        rateHz = (bpm / 60.0 / 4.0) * recolor::kSyncMult[recolor::syncIndex (speed)];
    else
        rateHz = recolor::freeRateHz (speed);
    const double dir = get ("reverse") > 0.5f ? -1.0 : 1.0;
    fp.lfoIncPerHop = dir * rateHz * (double) eng.getHop() / sr;
    eng.setParams (fp);
    eng.setMaskOut (maskView.data());
    hopSamples.store (eng.getHop());

    const float* inL = buffer.getReadPointer (0);
    const float* inR = buffer.getReadPointer (juce::jmin (1, buffer.getNumChannels() - 1));

    const float* sc = nullptr;
    auto scBuf = getBusBuffer (buffer, true, 1);
    if (fp.morph && scBuf.getNumChannels() > 0)
    {
        for (int i = 0; i < n; ++i)
        {
            float v = scBuf.getSample (0, i);
            if (scBuf.getNumChannels() > 1) v = 0.5f * (v + scBuf.getSample (1, i));
            scMono[(size_t) i] = v;
        }
        sc = scMono.data();
    }

    // dry delay line (latency = FFT size)
    const int latency = eng.getLatency();
    const int ringSize = (int) dryRing[0].size();
    std::vector<float>& dL = dryRing[0];
    std::vector<float>& dR = dryRing[1];
    float* outL = buffer.getWritePointer (0);
    float* outR = buffer.getWritePointer (juce::jmin (1, buffer.getNumChannels() - 1));

    // copy inputs first: in-place output
    std::vector<float>& tmpL = wetL;
    std::vector<float>& tmpR = wetR;
    eng.process (inL, inR, sc, tmpL.data(), tmpR.data(), n);
    lfoPhaseView.store ((float) eng.getLfoPhase());

    const float gainT = Decibels::decibelsToGain (get ("gain")) * (1.f + 4.f * (get ("attack") / 100.f));
    const float mixT = get ("mix") / 100.f;
    const float g0 = prevGain, m0 = prevMix;

    for (int i = 0; i < n; ++i)
    {
        const float a = (float) i / (float) n;
        const float g = g0 + (gainT - g0) * a;
        const float m = m0 + (mixT - m0) * a;

        dL[(size_t) dryPos] = inL[i];
        dR[(size_t) dryPos] = inR[i];
        const int rp = (dryPos - latency + ringSize) % ringSize;
        const float dl = dL[(size_t) rp], dr = dR[(size_t) rp];
        dryPos = (dryPos + 1) % ringSize;

        outL[i] = dl + (tmpL[(size_t) i] * g - dl) * m;
        outR[i] = dr + (tmpR[(size_t) i] * g - dr) * m;
    }
    prevGain = gainT; prevMix = mixT;
}

void RecolorProcessor::setCurveFromVector (const std::vector<float>& v)
{
    const int K = recolor::kCurvePoints, n = (int) v.size();
    if (n == 0) return;
    for (int i = 0; i < K; ++i)
    {
        // resample (old presets / shapes may hold fewer points)
        const float f = n == 1 ? 0.f : (float) i / (float) (K - 1) * (float) (n - 1);
        const int i0 = jlimit (0, n - 1, (int) f), i1 = jmin (i0 + 1, n - 1);
        const float t = f - (float) i0;
        curve[(size_t) i].store (jlimit (0.f, 1.f, v[(size_t) i0] + (v[(size_t) i1] - v[(size_t) i0]) * t));
    }
}

AudioProcessorEditor* RecolorProcessor::createEditor() { return new RecolorEditor (*this); }

void RecolorProcessor::getStateInformation (MemoryBlock& dest)
{
    auto state = apvts.copyState();
    String s;
    for (auto& c : curve) s << String (c.load(), 4) << " ";
    state.setProperty ("curve", s.trim(), nullptr);
    state.setProperty ("shapeKind", shapeKind.load(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void RecolorProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto vt = ValueTree::fromXml (*xml);
            apvts.replaceState (vt);
            StringArray t = StringArray::fromTokens (vt.getProperty ("curve").toString(), " ", "");
            std::vector<float> v;
            for (auto& tok : t) v.push_back (tok.getFloatValue());
            if (! v.empty()) setCurveFromVector (v);
            shapeKind.store ((int) vt.getProperty ("shapeKind", -1));
        }
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RecolorProcessor(); }
