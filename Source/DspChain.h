#pragma once
#include "CompressorEngine.h"
#include "DigitalCharm.h"
#include "Limiter.h"
#include <array>
#include <atomic>
#include <memory>
#include <vector>

namespace WinRARDSP
{
// Integer delay, storage allocated only in prepare; independent channel histories.
struct AlignedDelay
{
    std::array<std::vector<float>, 2> data;
    int position = 0, delay = 0;
    void prepare (int samples)
    {
        delay = samples; position = 0;
        for (auto& ch : data) ch.assign (static_cast<size_t> (std::max (1, samples)), 0.0f);
    }
    void reset() { position = 0; for (auto& ch : data) std::fill (ch.begin(), ch.end(), 0.0f); }
    float tick (int ch, float x) noexcept
    {
        if (delay == 0) return x;
        auto& cell = data[static_cast<size_t> (ch)][static_cast<size_t> (position)];
        const float y = cell; cell = x; return y;
    }
    void advance() noexcept { if (delay > 0 && ++position == delay) position = 0; }
};

struct ChainSettings
{
    CompressorSettings comp;
    bool autogain = true, limiter = false, oversampling = true, bypass = false;
    float corruption = 0.0f, recovery = 30.0f, mix = 100.0f, outputDb = 0.0f;
};

// Vintage colour: program-dependent saturation. Only the *difference* from the
// clean signal is DC-blocked and blended, so vintage = 0 is exactly transparent.
struct Colour
{
    static float shape (float x) noexcept
    {
        constexpr float k = 1.8f, b = 0.12f;
        static const float tb = std::tanh (b);
        static const float norm = 1.0f / (k * (1.0f - tb * tb));
        return (std::tanh (k * x + b) - tb) * norm;
    }
};

// Saturation stage with two always-running paths (1x and 2x oversampled),
// crossfaded on toggle. Both paths are aligned to the same fixed latency.
class ColourStage
{
public:
    static constexpr int capacity = 512;

    void prepare (double sampleRate, int channels)
    {
        numChannels = channels;
        os = std::make_unique<juce::dsp::Oversampling<float>> (
            static_cast<size_t> (channels), 1, juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, true);
        os->initProcessing (capacity);
        latency = juce::roundToInt (os->getLatencyInSamples());
        osWork.setSize (channels, capacity);
        directWork.setSize (channels, capacity);
        directDelay.prepare (latency);
        dcR = static_cast<float> (std::exp (-2.0 * juce::MathConstants<double>::pi * 6.0 / sampleRate));
        dcRos = static_cast<float> (std::exp (-2.0 * juce::MathConstants<double>::pi * 6.0 / (2.0 * sampleRate)));
        vintageMix.reset (sampleRate, 0.03);
        osMix.reset (sampleRate, 0.03);
        reset();
    }

    void reset()
    {
        if (os) os->reset();
        directDelay.reset();
        dcState = {}; dcStateOs = {};
    }

    void setTargets (bool vintage, bool oversampled, bool snap = false)
    {
        if (snap) {
            vintageMix.setCurrentAndTargetValue (vintage ? 1.0f : 0.0f);
            osMix.setCurrentAndTargetValue (oversampled ? 1.0f : 0.0f);
        } else {
            vintageMix.setTargetValue (vintage ? 1.0f : 0.0f);
            osMix.setTargetValue (oversampled ? 1.0f : 0.0f);
        }
    }

    int getLatency() const noexcept { return latency; }

    // Processes buffer[offset .. offset+count) in place; count <= capacity.
    void process (juce::AudioBuffer<float>& buffer, int offset, int count) noexcept
    {
        // Snapshot ramps for the block (per-sample values are re-generated below).
        const float vStart = vintageMix.getCurrentValue();
        const bool vintageActive = vStart > 0.0f || vintageMix.isSmoothing() || vintageMix.getTargetValue() > 0.0f;

        for (int ch = 0; ch < numChannels; ++ch) {
            osWork.copyFrom (ch, 0, buffer, ch, offset, count);
            directWork.copyFrom (ch, 0, buffer, ch, offset, count);
        }

        // Oversampled path (always run so the filter history is valid when switched in).
        auto block = juce::dsp::AudioBlock<float> (osWork).getSubBlock (0, static_cast<size_t> (count));
        auto high = os->processSamplesUp (juce::dsp::AudioBlock<const float> (block));
        if (vintageActive) {
            auto ramp = vintageMix;
            for (size_t i = 0; i < high.getNumSamples(); ++i) {
                const float v = (i & 1) == 0 ? ramp.getNextValue() : ramp.getCurrentValue();
                for (size_t ch = 0; ch < high.getNumChannels(); ++ch) {
                    auto& x = high.getChannelPointer (ch)[i];
                    x += v * dcBlock (dcStateOs[ch], Colour::shape (x) - x, dcRos);
                }
            }
        }
        os->processSamplesDown (block);

        // Direct path, delayed to the oversampler latency.
        for (int i = 0; i < count; ++i) {
            const float v = vintageMix.getNextValue();
            for (int ch = 0; ch < numChannels; ++ch) {
                float x = directWork.getSample (ch, i);
                if (vintageActive) x += v * dcBlock (dcState[static_cast<size_t> (ch)], Colour::shape (x) - x, dcR);
                directWork.setSample (ch, i, directDelay.tick (ch, x));
            }
            directDelay.advance();
        }

        for (int i = 0; i < count; ++i) {
            const float m = osMix.getNextValue();
            for (int ch = 0; ch < numChannels; ++ch) {
                const float d = directWork.getSample (ch, i);
                buffer.setSample (ch, offset + i, d + m * (osWork.getSample (ch, i) - d));
            }
        }
    }

private:
    struct DcState { float x = 0, y = 0; };
    static float dcBlock (DcState& s, float in, float r) noexcept
    {
        const float y = 0.5f * (1.0f + r) * (in - s.x) + r * s.y;
        s.x = in; s.y = y; return y;
    }

    int numChannels = 2, latency = 0;
    std::unique_ptr<juce::dsp::Oversampling<float>> os;
    juce::AudioBuffer<float> osWork, directWork;
    AlignedDelay directDelay;
    std::array<DcState, 2> dcState {}, dcStateOs {};
    float dcR = 0.999f, dcRos = 0.999f;
    juce::SmoothedValue<float> vintageMix, osMix;
};

// Complete signal path shared by the plugin and the headless tests.
//   in -> compressor gain -> lossy "method" -> corrupted archive -> colour (1x/2x)
//      -> dry/wet mix -> output gain -> lookahead limiter -> bypass crossfade
class Chain
{
public:
    static constexpr int capacity = ColourStage::capacity;

    void prepare (double newSampleRate, int channels)
    {
        sampleRate = newSampleRate;
        numChannels = std::clamp (channels, 1, 2);
        compressor.prepare (sampleRate);
        lossy.prepare (sampleRate);
        corrupt.prepare (sampleRate);
        colour.prepare (sampleRate, numChannels);
        limiter.prepare (sampleRate);
        latency = colour.getLatency() + limiter.getLatency();
        mixDryDelay.prepare (colour.getLatency());
        bypassDelay.prepare (latency);
        for (auto* s : { &makeup, &mixSmooth, &outputSmooth, &limiterMix, &bypassMix })
            s->reset (sampleRate, 0.03);
        prepared = true;
        applySettings (settings, true);
        reset();
    }

    void reset()
    {
        compressor.reset(); lossy.reset(); corrupt.reset(); colour.reset(); limiter.reset();
        mixDryDelay.reset(); bypassDelay.reset();
        applySettings (settings, true);
    }

    void setSettings (const ChainSettings& s) { applySettings (s, false); }

    int getLatency() const noexcept { return latency; }
    int getCorruptionEvents() const noexcept { return corrupt.getEventCount(); }
    float getGainReductionDb() const noexcept { return lastGrDb; }
    float getLimiterReductionDb() const noexcept { return limiter.getGainReductionDb(); }
    float getDetectorLevelDb() const noexcept { return compressor.getLevelDb(); }
    float getLossiness() const noexcept { return lastLoss; }
    float getInputPeak() const noexcept { return inPeak; }
    float getOutputPeak() const noexcept { return outPeak; }
    float getMaxDetectorLevelDb() const noexcept { return maxLevelDb; }
    void resetMaxDetectorLevel() noexcept { maxLevelDb = -120.0f; }

    void process (juce::AudioBuffer<float>& buffer, bool hostBypass = false) noexcept
    {
        if (! prepared) return;
        const int total = buffer.getNumSamples();
        const int channels = std::min (numChannels, buffer.getNumChannels());
        bypassMix.setTargetValue (hostBypass || settings.bypass ? 1.0f : 0.0f);
        inPeak = outPeak = 0.0f;

        for (int offset = 0; offset < total; offset += capacity) {
            const int count = std::min (capacity, total - offset);
            float frame[2] {};

            // Stage 1: compressor gain, method character and corruption at the base rate.
            for (int i = 0; i < count; ++i) {
                for (int ch = 0; ch < channels; ++ch) {
                    frame[ch] = buffer.getSample (ch, offset + i);
                    inPeak = std::max (inPeak, std::abs (frame[ch]));
                    dryStore[static_cast<size_t> (ch)][static_cast<size_t> (i)] = frame[ch];
                }
                const float grDb = compressor.processFrame (frame, channels);
                maxLevelDb = std::max (maxLevelDb, compressor.getLevelDb());
                lastGrDb = grDb;
                const float g = dbToGain (grDb + makeup.getNextValue());
                for (int ch = 0; ch < channels; ++ch) frame[ch] *= g;
                if (settings.comp.method > 0) lastLoss = lossy.processFrame (frame, channels, settings.comp.method, grDb);
                else lastLoss = 0.0f;
                if (settings.corruption > 0.0f || corrupt.getCurrentKind() != CorruptArchive::Kind::none)
                    corrupt.processFrame (frame, channels, settings.corruption, settings.recovery, grDb);
                for (int ch = 0; ch < channels; ++ch) buffer.setSample (ch, offset + i, frame[ch]);
            }

            // Stage 2: vintage colour (fixed latency, 1x or 2x).
            colour.process (buffer, offset, count);

            // Stage 3: mix, output, limiter and bypass.
            for (int i = 0; i < count; ++i) {
                const float m = mixSmooth.getNextValue(), out = outputSmooth.getNextValue();
                const float lim = limiterMix.getNextValue(), byp = bypassMix.getNextValue();
                float dry[2] {};
                for (int ch = 0; ch < channels; ++ch) {
                    const float source = dryStore[static_cast<size_t> (ch)][static_cast<size_t> (i)];
                    const float alignedDry = mixDryDelay.tick (ch, source);
                    dry[ch] = bypassDelay.tick (ch, source);
                    const float wet = buffer.getSample (ch, offset + i);
                    frame[ch] = (alignedDry + m * (wet - alignedDry)) * out;
                }
                mixDryDelay.advance(); bypassDelay.advance();
                limiter.processFrame (frame, channels, lim);
                for (int ch = 0; ch < channels; ++ch) {
                    const float y = byp >= 1.0f ? dry[ch] : frame[ch] + byp * (dry[ch] - frame[ch]);
                    outPeak = std::max (outPeak, std::abs (y));
                    buffer.setSample (ch, offset + i, y);
                }
            }
        }
    }

private:
    void applySettings (const ChainSettings& s, bool snap)
    {
        settings = s;
        compressor.setSettings (s.comp);
        colour.setTargets (s.comp.vintage, s.oversampling, snap);
        const float makeupDb = s.autogain ? autoMakeupDb (s.comp.thresholdDb, s.comp.ratio, s.comp.kneeDb) : 0.0f;
        const float targets[] { makeupDb, s.mix * 0.01f, dbToGain (s.outputDb), s.limiter ? 1.0f : 0.0f,
                                s.bypass ? 1.0f : 0.0f };
        juce::SmoothedValue<float>* values[] { &makeup, &mixSmooth, &outputSmooth, &limiterMix, &bypassMix };
        for (size_t i = 0; i < 5; ++i) {
            if (snap) values[i]->setCurrentAndTargetValue (targets[i]);
            else if (i != 4) values[i]->setTargetValue (targets[i]); // bypass target is set in process()
        }
    }

    double sampleRate = 44100.0;
    int numChannels = 2, latency = 0;
    bool prepared = false;
    ChainSettings settings;
    CompressorEngine compressor;
    LossyCodec lossy;
    CorruptArchive corrupt;
    ColourStage colour;
    Limiter limiter;
    AlignedDelay mixDryDelay, bypassDelay;
    std::array<std::array<float, capacity>, 2> dryStore {};
    juce::SmoothedValue<float> makeup, mixSmooth, outputSmooth, limiterMix, bypassMix;
    float lastGrDb = 0, lastLoss = 0, inPeak = 0, outPeak = 0, maxLevelDb = -120.0f;
};
}
