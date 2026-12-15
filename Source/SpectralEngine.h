#pragma once
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <complex>
#include <vector>

namespace recolor
{
constexpr int kCurvePoints = 2048;   // curve resolution = largest band count; the UI shows one dot per band

struct FrameParams
{
    int   lfoShape = 2;        // 0 saw, 1 triangle, 2 sine
    int   motion   = 0;        // 0 = curve is a phase offset, 1 = curve scrolls
    float gate     = 0.f;      // 0..1
    float skew     = 1.f;      // frequency axis warp
    bool  glitchy  = false;    // no interpolation when reading the curve
    bool  morph    = false;    // sidechain vocoder
    float attackFrames = 0.f;
    float decayFrames  = 0.f;
    double lfoIncPerHop = 0.0; // signed phase increment per hop
    float lfoOffset = 0.f;     // "LFO position" 0..1
    const float* curve = nullptr; // kCurvePoints values 0..1
};

// Stereo STFT (Hann analysis + synthesis) with a per-bin gain mask built from a phasor LFO and a drawn curve.
class SpectralEngine
{
public:
    SpectralEngine (int bins, int overlap);

    int  getFftSize() const noexcept { return fftSize; }
    int  getLatency() const noexcept { return fftSize; }
    int  getHop() const noexcept     { return hop; }
    void setOverlap (int newOverlap);
    void reset();
    void resetPhase() noexcept { lfoPhase = 0.0; }
    double getLfoPhase() const noexcept { return lfoPhase; }
    void setParams (const FrameParams& p) noexcept { params = p; }
    void setMaskOut (std::atomic<float>* out) noexcept { maskOut = out; } // kCurvePoints values, for the UI

    // sc may be nullptr
    void process (const float* inL, const float* inR, const float* sc,
                  float* outL, float* outR, int numSamples);

    // gain mask (0..1 per band) for the given LFO phase: shared by the audio engine and the UI preview
    static void computeMask (const FrameParams& p, double lfoPhase, int bins, const float* scAmp, float* out);

private:
    void runFrame();
    void buildMask();

    int bins, fftSize, overlap, hop;
    juce::dsp::FFT fft;
    std::vector<float> window;
    float ola = 1.f;

    std::vector<float> inRing[3];   // L, R, SC
    std::vector<float> acc[2];
    std::vector<std::complex<float>> timeBuf, specBuf;
    std::vector<float> scAmp, mask, smooth;
    int pos = 0, hopCount = 0;
    double lfoPhase = 0.0;
    FrameParams params;
    std::atomic<float>* maskOut = nullptr;
};
}
