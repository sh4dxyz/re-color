#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include <memory>
#include "SpectralEngine.h"

class RecolorProcessor : public juce::AudioProcessor,
                         private juce::AsyncUpdater
{
public:
    RecolorProcessor();
    ~RecolorProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Recolor"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;

    // the drawn curve (shared with the editor)
    std::array<std::atomic<float>, recolor::kCurvePoints> curve;
    void setCurveFromVector (const std::vector<float>& v);
    std::atomic<int> shapeKind { -1 };   // last preset shape (sine/saw/square/noise) Shape Freq re-generates; -1 = hand drawn

    // live data for the UI
    std::array<std::atomic<float>, recolor::kCurvePoints> maskView;
    std::atomic<float> lfoPhaseView { 0.f };
    std::atomic<int> hopSamples { 512 };
    std::atomic<double> sampleRateHz { 44100.0 };

private:
    void handleAsyncUpdate() override;
    int bandsIndex() const;

    std::unique_ptr<recolor::SpectralEngine> engines[4][2]; // [bands][quality]
    int activeBands = -1, activeQuality = -1;

    std::array<float, recolor::kCurvePoints> curveCopy {};
    std::vector<float> dryRing[2];
    int dryPos = 0;
    std::vector<float> wetL, wetR, scMono;
    bool wasPlaying = false;
    double sr = 44100.0;
    float prevGain = 1.f, prevMix = 1.f;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RecolorProcessor)
};
