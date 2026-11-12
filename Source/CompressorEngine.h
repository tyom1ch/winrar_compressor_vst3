#pragma once
#include <JuceHeader.h>
#include <array>
#include <cmath>

namespace WinRARDSP
{
enum class Detector { peak = 0, rms = 1, solid = 2 };

inline constexpr int numMethods = 6;

// Detector window per "dictionary size" (see Parameters.h for display names).
inline float dictionaryWindowMs (int index) noexcept
{
    static constexpr std::array<float, 7> ms { 1.25f, 2.5f, 5.0f, 10.0f, 20.0f, 40.0f, 80.0f };
    return ms[static_cast<size_t> (juce::jlimit (0, 6, index))];
}

inline float dbToGain (float db) noexcept { return std::exp (db * 0.11512925464970229f); }
inline float gainToDb (float g) noexcept  { return 8.685889638065035f * std::log (std::max (g, 1.0e-9f)); }

// Static gain computer with a quadratic soft knee. Returns gain change in dB (<= 0).
inline float staticGainReduction (float levelDb, float thresholdDb, float ratio, float kneeDb) noexcept
{
    const float slope = ratio >= 19.995f ? 1.0f : 1.0f - 1.0f / std::max (1.0f, ratio);
    const float over = levelDb - thresholdDb;
    if (kneeDb > 1.0e-3f && 2.0f * std::abs (over) <= kneeDb) {
        const float t = over + 0.5f * kneeDb;
        return -slope * t * t / (2.0f * kneeDb);
    }
    return over > 0.0f ? -slope * over : 0.0f;
}

// Auto make-up: half of the static reduction a 0 dBFS signal would receive.
inline float autoMakeupDb (float thresholdDb, float ratio, float kneeDb) noexcept
{
    return -0.5f * staticGainReduction (0.0f, thresholdDb, ratio, kneeDb);
}

struct CompressorSettings
{
    float thresholdDb = -18.0f, ratio = 4.0f, attackMs = 10.0f, releaseMs = 100.0f, kneeDb = 6.0f;
    Detector detector = Detector::rms;
    int dictionary = 3;
    bool vintage = false;
    int method = 0;
};

// Per-method "archiver" character. Index 0 ("store") is a clean compressor.
struct MethodTraits { float gainStepDb, stepSmoothMs, lossDepth, minBits, maxHold; };
inline MethodTraits methodTraits (int method) noexcept
{
    static constexpr std::array<MethodTraits, numMethods> table { {
        { 0.0f, 0.0f,  0.0f,  16.0f, 0.0f },   // Без сжатия
        { 0.5f, 0.6f,  0.35f, 12.0f, 1.0f },   // Скоростной
        { 1.0f, 0.4f,  0.5f,  10.0f, 2.0f },   // Быстрый
        { 1.5f, 0.25f, 0.7f,  8.0f,  3.0f },   // Обычный
        { 2.0f, 0.12f, 0.85f, 6.0f,  5.0f },   // Хороший
        { 3.0f, 0.0f,  1.0f,  4.0f,  8.0f },   // Максимальный
    } };
    return table[static_cast<size_t> (juce::jlimit (0, numMethods - 1, method))];
}

// Linked-stereo feed-forward compressor sidechain. Produces a gain-reduction
// envelope in dB; audio is not touched here. No allocation after prepare().
class CompressorEngine
{
public:
    void prepare (double newSampleRate)
    {
        sampleRate = newSampleRate;
        reset();
    }

    void reset() noexcept
    {
        meanSquare = 0.0f; envDb = 0.0f; quantSmoothDb = 0.0f; levelDb = -120.0f;
    }

    void setSettings (const CompressorSettings& s) noexcept
    {
        settings = s;
        attackCoeff = timeCoeff (s.attackMs);
        releaseCoeff = timeCoeff (s.releaseMs);
        rmsCoeff = timeCoeff (dictionaryWindowMs (s.dictionary));
        const auto traits = methodTraits (s.method);
        stepDb = traits.gainStepDb;
        stepCoeff = traits.stepSmoothMs > 0.0f ? timeCoeff (traits.stepSmoothMs) : 0.0f;
    }

    // Feed one frame (all channels) and get the gain reduction to apply in dB.
    float processFrame (const float* frame, int numChannels) noexcept
    {
        float peak = 0.0f, sumSquares = 0.0f;
        for (int ch = 0; ch < numChannels; ++ch) {
            const float x = frame[ch];
            peak = std::max (peak, std::abs (x));
            sumSquares += x * x;
        }
        const float ms = sumSquares / static_cast<float> (std::max (1, numChannels));
        meanSquare = ms + rmsCoeff * (meanSquare - ms);

        const float peakDb = gainToDb (peak);
        const float rmsDb = 0.5f * gainToDb (std::max (meanSquare, 1.0e-18f)) + 3.0103f; // sine RMS reads as peak
        switch (settings.detector) {
            case Detector::peak:  levelDb = peakDb; break;
            case Detector::rms:   levelDb = rmsDb; break;
            case Detector::solid: levelDb = std::max (rmsDb, peakDb - 6.0f); break;
        }

        const float target = staticGainReduction (levelDb, settings.thresholdDb, settings.ratio, settings.kneeDb);
        if (target < envDb) {
            envDb = target + attackCoeff * (envDb - target);
        } else {
            float rc = releaseCoeff;
            if (settings.vintage) // program dependent: deep reduction releases slower (opto-like)
                rc = timeCoeff (settings.releaseMs * (1.0f + 2.0f * std::min (1.0f, -envDb / 12.0f)));
            envDb = target + rc * (envDb - target);
        }

        if (stepDb <= 0.0f) { quantSmoothDb = envDb; return envDb; }
        const float stepped = stepDb * std::round (envDb / stepDb);
        quantSmoothDb = stepped + stepCoeff * (quantSmoothDb - stepped);
        return quantSmoothDb;
    }

    float getEnvelopeDb() const noexcept { return envDb; }
    float getLevelDb() const noexcept { return levelDb; }

private:
    float timeCoeff (float ms) const noexcept
    {
        return static_cast<float> (std::exp (-1.0 / (std::max (0.01, static_cast<double> (ms)) * 0.001 * sampleRate)));
    }

    double sampleRate = 44100.0;
    CompressorSettings settings;
    float attackCoeff = 0, releaseCoeff = 0, rmsCoeff = 0, stepCoeff = 0, stepDb = 0;
    float meanSquare = 0, envDb = 0, quantSmoothDb = 0, levelDb = -120.0f;
};
}
