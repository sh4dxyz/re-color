#include "SpectralEngine.h"
#include <cmath>

namespace recolor
{
static inline float wrap01 (float x) noexcept { return x - std::floor (x); }

static inline float lfoShapeFn (float p, int shape) noexcept
{
    p = wrap01 (p);
    switch (shape)
    {
        case 0:  return p;                                              // saw
        case 1:  return 1.f - std::abs (2.f * p - 1.f);                 // triangle
        default: return 0.5f * (std::sin (juce::MathConstants<float>::twoPi * p) + 1.f); // sine
    }
}

SpectralEngine::SpectralEngine (int b, int ov)
    : bins (b), fftSize (b * 2), overlap (ov), hop (b * 2 / ov),
      fft (juce::roundToInt (std::log2 ((double) b * 2)))
{
    window.resize ((size_t) fftSize);
    for (int n = 0; n < fftSize; ++n)
        window[(size_t) n] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) n / (float) fftSize);

    for (auto& r : inRing) r.assign ((size_t) fftSize, 0.f);
    for (auto& a : acc)    a.assign ((size_t) fftSize, 0.f);
    timeBuf.resize ((size_t) fftSize);
    specBuf.resize ((size_t) fftSize);
    scAmp.assign ((size_t) bins, 0.f);
    mask.assign ((size_t) bins, 0.f);
    smooth.assign ((size_t) bins, 0.f);
    setOverlap (ov);
}

void SpectralEngine::setOverlap (int newOverlap)
{
    overlap = newOverlap;
    hop = fftSize / overlap;
    // average overlap-add sum of window^2 -> unity gain normalisation
    double total = 0.0;
    for (int h = 0; h < hop; ++h)
        for (int k = 0; k < overlap; ++k)
            total += (double) window[(size_t) (h + k * hop)] * window[(size_t) (h + k * hop)];
    ola = (float) (hop / total);
    hopCount = 0;
}

void SpectralEngine::reset()
{
    for (auto& r : inRing) std::fill (r.begin(), r.end(), 0.f);
    for (auto& a : acc)    std::fill (a.begin(), a.end(), 0.f);
    std::fill (smooth.begin(), smooth.end(), 0.f);
    pos = 0; hopCount = 0;
}

static float readCurveImpl (const FrameParams& p, float x) noexcept
{
    const float* c = p.curve;
    if (c == nullptr) return 0.f;
    x = juce::jlimit (0.f, 0.99999f, x);
    float v;
    if (p.glitchy)
    {
        v = c[(int) (x * (float) kCurvePoints)];
    }
    else
    {
        const float f = x * (float) (kCurvePoints - 1);
        const int i0 = (int) f;
        const int i1 = juce::jmin (i0 + 1, kCurvePoints - 1);
        const float t = f - (float) i0;
        v = c[i0] + (c[i1] - c[i0]) * t;
    }
    // "Time Skew" in the original = exponent applied to the drawn values (scale 0 1 0 1 skew)
    return p.skew != 1.f ? std::pow (juce::jmax (v, 0.f), p.skew) : v;
}

void SpectralEngine::computeMask (const FrameParams& p, double lfoPhase, int bins, const float* scAmp, float* out)
{
    const float lfo = (float) lfoPhase + p.lfoOffset;
    const float scNorm = 1.f / ((float) bins * (bins > 1000 ? 0.0425f : 0.0625f));
    const float invBins = 1.f / (float) bins;
    // the gen~ phasor keeps running across the bins of a frame: small phase gradient along the spectrum
    const float binInc = (float) (p.lfoIncPerHop / (double) bins);

    for (int i = 0; i < bins; ++i)
    {
        const float x = (float) i * invBins;
        const float li = lfo + (float) i * binInc;

        float m;
        if (p.morph)
            m = (scAmp != nullptr ? scAmp[i] : 0.f) * scNorm * readCurveImpl (p, x);
        else if (p.motion == 0)
            m = lfoShapeFn (li + readCurveImpl (p, x), p.lfoShape);
        else
        {
            const float q = std::fmod ((float) i + lfoShapeFn (li, p.lfoShape) * (float) bins, (float) (bins - 1));
            m = readCurveImpl (p, q * invBins);
        }
        out[i] = (m > p.gate) ? m : 0.f;
    }
}

void SpectralEngine::buildMask()
{
    computeMask (params, lfoPhase, bins, scAmp.data(), mask.data());

    if (maskOut != nullptr)
        for (int j = 0; j < kCurvePoints; ++j)
            maskOut[j].store (mask[(size_t) (j * bins / kCurvePoints)], std::memory_order_relaxed);

    // vectral~ style rampsmooth: linear slew, N frames to cross 0..1
    const float upStep   = params.attackFrames > 0.5f ? 1.f / params.attackFrames : 1e9f;
    const float downStep = params.decayFrames  > 0.5f ? 1.f / params.decayFrames  : 1e9f;
    for (int i = 0; i < bins; ++i)
    {
        float& s = smooth[(size_t) i];
        const float t = mask[(size_t) i];
        if (t > s) s = juce::jmin (t, s + upStep);
        else       s = juce::jmax (t, s - downStep);
    }
}

void SpectralEngine::runFrame()
{
    // advance LFO
    lfoPhase += params.lfoIncPerHop;
    lfoPhase -= std::floor (lfoPhase);

    if (params.morph)
    {
        for (int n = 0; n < fftSize; ++n)
            timeBuf[(size_t) n] = { inRing[2][(size_t) ((pos + n) % fftSize)] * window[(size_t) n], 0.f };
        fft.perform (timeBuf.data(), specBuf.data(), false);
        for (int k = 0; k < bins; ++k)
            scAmp[(size_t) k] = std::abs (specBuf[(size_t) k]);
    }

    buildMask();

    for (int c = 0; c < 2; ++c)
    {
        for (int n = 0; n < fftSize; ++n)
            timeBuf[(size_t) n] = { inRing[c][(size_t) ((pos + n) % fftSize)] * window[(size_t) n], 0.f };

        fft.perform (timeBuf.data(), specBuf.data(), false);

        specBuf[0] *= smooth[0];
        for (int k = 1; k < bins; ++k)
        {
            const float g = smooth[(size_t) k];
            specBuf[(size_t) k] *= g;
            specBuf[(size_t) (fftSize - k)] *= g;
        }
        specBuf[(size_t) bins] *= smooth[(size_t) (bins - 1)];

        fft.perform (specBuf.data(), timeBuf.data(), true);

        for (int n = 0; n < fftSize; ++n)
            acc[c][(size_t) ((pos + n) % fftSize)] += timeBuf[(size_t) n].real() * window[(size_t) n] * ola;
    }
}

void SpectralEngine::process (const float* inL, const float* inR, const float* sc,
                              float* outL, float* outR, int numSamples)
{
    for (int s = 0; s < numSamples; ++s)
    {
        outL[s] = acc[0][(size_t) pos]; acc[0][(size_t) pos] = 0.f;
        outR[s] = acc[1][(size_t) pos]; acc[1][(size_t) pos] = 0.f;
        inRing[0][(size_t) pos] = inL[s];
        inRing[1][(size_t) pos] = inR[s];
        inRing[2][(size_t) pos] = sc != nullptr ? sc[s] : 0.f;

        pos = (pos + 1) % fftSize;
        if (++hopCount >= hop)
        {
            hopCount = 0;
            runFrame();
        }
    }
}
}
