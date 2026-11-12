#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Parameters.h"

namespace P = WinRARParams;

namespace
{
constexpr std::array<const char*, 17> parameterOrder {
    P::threshold, P::ratio, P::attack, P::release, P::knee, P::autogain, P::limiter, P::vintage,
    P::oversampling, P::detector, P::method, P::dictionary, P::corruption, P::recovery, P::mix,
    P::output, P::bypass
};
enum Index { iThreshold, iRatio, iAttack, iRelease, iKnee, iAutogain, iLimiter, iVintage,
             iOversampling, iDetector, iMethod, iDictionary, iCorruption, iRecovery, iMix, iOutput, iBypass };
}

WinRARCompressorAudioProcessor::WinRARCompressorAudioProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", P::createLayout())
{
    for (size_t i = 0; i < parameterOrder.size(); ++i)
        raw[i] = apvts.getRawParameterValue (parameterOrder[i]);
}

WinRARDSP::ChainSettings WinRARCompressorAudioProcessor::readSettings() const
{
    const auto v = [this] (int i) { return raw[static_cast<size_t> (i)]->load(); };
    WinRARDSP::ChainSettings s;
    s.comp.thresholdDb = v (iThreshold);
    s.comp.ratio = v (iRatio);
    s.comp.attackMs = v (iAttack);
    s.comp.releaseMs = v (iRelease);
    s.comp.kneeDb = v (iKnee);
    s.comp.detector = static_cast<WinRARDSP::Detector> (juce::jlimit (0, 2, juce::roundToInt (v (iDetector))));
    s.comp.method = juce::jlimit (0, WinRARDSP::numMethods - 1, juce::roundToInt (v (iMethod)));
    s.comp.dictionary = juce::jlimit (0, 6, juce::roundToInt (v (iDictionary)));
    s.comp.vintage = v (iVintage) > 0.5f;
    s.autogain = v (iAutogain) > 0.5f;
    s.limiter = v (iLimiter) > 0.5f;
    s.oversampling = v (iOversampling) > 0.5f;
    s.bypass = v (iBypass) > 0.5f;
    s.corruption = v (iCorruption);
    s.recovery = v (iRecovery);
    s.mix = v (iMix);
    s.outputDb = v (iOutput);
    return s;
}

void WinRARCompressorAudioProcessor::prepareToPlay (double sampleRate, int)
{
    currentRate.store (sampleRate);
    chain.setSettings (readSettings());
    chain.prepare (sampleRate, juce::jmax (1, getTotalNumInputChannels()));
    setLatencySamples (chain.getLatency());
}

void WinRARCompressorAudioProcessor::releaseResources() {}

bool WinRARCompressorAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    return in == layouts.getMainOutputChannelSet()
        && (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
}

void WinRARCompressorAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    processAudio (buffer, false);
}

void WinRARCompressorAudioProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    processAudio (buffer, true);
}

void WinRARCompressorAudioProcessor::processAudio (juce::AudioBuffer<float>& buffer, bool hostBypass)
{
    juce::ScopedNoDenormals noDenormals;
    if (buffer.getNumSamples() == 0) return;
    const int channels = juce::jmin (getTotalNumInputChannels(), buffer.getNumChannels());
    for (int ch = channels; ch < buffer.getNumChannels(); ++ch) buffer.clear (ch, 0, buffer.getNumSamples());

    if (learnRequest.exchange (false)) {
        chain.resetMaxDetectorLevel();
        learnSamplesLeft = static_cast<int64_t> (3.0 * getSampleRate());
        learning.store (true);
    }

    chain.setSettings (readSettings());
    chain.process (buffer, hostBypass);

    if (learning.load()) {
        learnSamplesLeft -= buffer.getNumSamples();
        if (learnSamplesLeft <= 0) {
            learnResult.store (chain.getMaxDetectorLevelDb());
            learning.store (false);
            learnDone.store (true);
        }
    }

    // Peak-hold meters: the editor decays them at its own frame rate.
    const auto hold = [] (std::atomic<float>& a, float v) { if (v > a.load()) a.store (v); };
    hold (meters.inPeak, chain.getInputPeak());
    hold (meters.outPeak, chain.getOutputPeak());
    meters.grDb.store (chain.getGainReductionDb());
    meters.levelDb.store (chain.getDetectorLevelDb());
    meters.loss.store (chain.getLossiness());
    meters.limiterDb.store (chain.getLimiterReductionDb());
    meters.corruptEvents.store (chain.getCorruptionEvents());
}

int WinRARCompressorAudioProcessor::getNumPrograms()
{
    return static_cast<int> (WinRARPresets::factory.size());
}

int WinRARCompressorAudioProcessor::getCurrentProgram()
{
    const int index = presets.indexOf (presets.getCurrentName());
    return juce::isPositiveAndBelow (index, getNumPrograms()) ? index : 0;
}

void WinRARCompressorAudioProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, getNumPrograms())) return;
    if (juce::MessageManager::getInstanceWithoutCreating() != nullptr
        && juce::MessageManager::getInstance()->isThisTheMessageThread())
        presets.loadFactory (index);
    else
        juce::MessageManager::callAsync ([this, index] { presets.loadFactory (index); });
}

const juce::String WinRARCompressorAudioProcessor::getProgramName (int index)
{
    if (! juce::isPositiveAndBelow (index, getNumPrograms())) return {};
    return juce::String::fromUTF8 (WinRARPresets::factory[static_cast<size_t> (index)].name);
}

void WinRARCompressorAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("uiScale", getEditorScale(), nullptr);
    state.setProperty ("nag", isNagEnabled(), nullptr);
    state.setProperty ("preset", presets.getCurrentName(), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void WinRARCompressorAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType())) {
            auto restored = juce::ValueTree::fromXml (*xml);
            setEditorScale (static_cast<float> (restored.getProperty ("uiScale", WinUI::defaultScale)));
            setNagEnabled (static_cast<bool> (restored.getProperty ("nag", true)));
            presets.setCurrentName (restored.getProperty ("preset", presets.getCurrentName()).toString());
            apvts.replaceState (restored);
        }
}

juce::AudioProcessorParameter* WinRARCompressorAudioProcessor::getBypassParameter() const
{
    return apvts.getParameter (P::bypass);
}

juce::AudioProcessorEditor* WinRARCompressorAudioProcessor::createEditor()
{
    return new WinRARCompressorAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new WinRARCompressorAudioProcessor();
}
