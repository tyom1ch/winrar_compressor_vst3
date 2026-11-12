#pragma once

#include <JuceHeader.h>
#include <atomic>
#include "DspChain.h"
#include "EditorLayout.h"
#include "PresetManager.h"

class WinRARCompressorAudioProcessor final : public juce::AudioProcessor
{
public:
    WinRARCompressorAudioProcessor();
    ~WinRARCompressorAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    using juce::AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlockBypassed;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    juce::AudioProcessorParameter* getBypassParameter() const override;

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.1; }

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    PresetManager presets { apvts };

    // Live values for the editor (written on the audio thread).
    struct Meters
    {
        std::atomic<float> inPeak { 0 }, outPeak { 0 }, grDb { 0 }, levelDb { -120 }, loss { 0 }, limiterDb { 0 };
        std::atomic<int> corruptEvents { 0 };
    } meters;

    float getEditorScale() const noexcept { return editorScale.load(); }
    void setEditorScale (float value) noexcept { editorScale.store (WinUI::validScale (value)); }
    bool isNagEnabled() const noexcept { return nagEnabled.load(); }
    void setNagEnabled (bool on) noexcept { nagEnabled.store (on); }
    int getLatency() const noexcept { return getLatencySamples(); }
    double getCurrentSampleRate() const noexcept { return currentRate.load(); }

    // "Найти": measure the loudest detector level for a few seconds.
    void startLearning() noexcept { learnRequest.store (true); }
    bool isLearning() const noexcept { return learning.load() || learnRequest.load(); }
    float takeLearnResultDb() noexcept { learnDone.store (false); return learnResult.load(); }
    bool hasLearnResult() const noexcept { return learnDone.load(); }

private:
    WinRARDSP::ChainSettings readSettings() const;
    void processAudio (juce::AudioBuffer<float>&, bool hostBypass);

    WinRARDSP::Chain chain;
    std::atomic<float> editorScale { WinUI::defaultScale };
    std::atomic<bool> nagEnabled { true };
    std::atomic<double> currentRate { 44100.0 };
    std::atomic<bool> learnRequest { false }, learning { false }, learnDone { false };
    std::atomic<float> learnResult { -120.0f };
    int64_t learnSamplesLeft = 0;
    std::array<std::atomic<float>*, 17> raw {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WinRARCompressorAudioProcessor)
};
