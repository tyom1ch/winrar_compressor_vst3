#pragma once
#include "CompressorEngine.h"
#include <array>
#include <vector>

namespace WinRARDSP
{
// Linked lookahead brickwall limiter. Latency is fixed (lookahead) and reported
// even when the limiter is switched off, so toggling never shifts timing.
class Limiter
{
public:
    static constexpr float ceilingDb = -0.3f;

    void prepare (double sampleRate)
    {
        lookahead = std::max (1, static_cast<int> (std::round (0.0015 * sampleRate)));
        window = static_cast<size_t> (lookahead + 1);
        for (auto& d : delay) d.assign (static_cast<size_t> (lookahead), 0.0f);
        holdValues.assign (window + 1, 1.0f); // one spare slot: head == tail means empty
        holdIndices.assign (window + 1, 0);
        boxValues.assign (window, 1.0f);
        releaseCoeff = static_cast<float> (std::exp (-1.0 / (0.06 * sampleRate)));
        ceiling = dbToGain (ceilingDb);
        reset();
    }

    void reset() noexcept
    {
        for (auto& d : delay) std::fill (d.begin(), d.end(), 0.0f);
        std::fill (boxValues.begin(), boxValues.end(), 1.0f);
        head = tail = 0; counter = 0; boxSum = static_cast<double> (boxValues.size());
        boxPos = 0; delayPos = 0; gain = 1.0f; lastGainReductionDb = 0.0f;
    }

    int getLatency() const noexcept { return lookahead; }
    float getGainReductionDb() const noexcept { return lastGainReductionDb; }

    // amount 0..1 blends the limiting gain in (smoothed by the caller).
    void processFrame (float* frame, int numChannels, float amount) noexcept
    {
        float peak = 0.0f;
        for (int ch = 0; ch < numChannels; ++ch) peak = std::max (peak, std::abs (frame[ch]));
        const float required = peak > ceiling ? ceiling / peak : 1.0f;

        // Sliding minimum over lookahead + 1 samples (monotonic deque in fixed arrays).
        const auto n = holdValues.size();
        while (head != tail && holdValues[(tail + n - 1) % n] >= required) tail = (tail + n - 1) % n;
        holdValues[tail] = required; holdIndices[tail] = counter; tail = (tail + 1) % n;
        while (holdIndices[head] + static_cast<int64_t> (window) <= counter) head = (head + 1) % n;
        const float held = holdValues[head];
        ++counter;

        // Box average reaches the held minimum exactly when the delayed peak arrives.
        boxSum += static_cast<double> (held) - static_cast<double> (boxValues[boxPos]);
        boxValues[boxPos] = held; boxPos = (boxPos + 1) % boxValues.size();
        const float smoothed = std::min (1.0f, static_cast<float> (boxSum / static_cast<double> (window)));
        gain = smoothed < gain ? smoothed : smoothed + releaseCoeff * (gain - smoothed);

        const float g = 1.0f + amount * (gain - 1.0f);
        lastGainReductionDb = gainToDb (g);
        for (int ch = 0; ch < numChannels; ++ch) {
            auto& line = delay[static_cast<size_t> (ch)];
            const float delayed = line[delayPos];
            line[delayPos] = frame[ch];
            float y = delayed * g;
            if (amount > 0.999f) y = std::clamp (y, -ceiling, ceiling); // safety for rounding
            frame[ch] = y;
        }
        delayPos = (delayPos + 1) % static_cast<size_t> (lookahead);
    }

private:
    int lookahead = 1;
    std::array<std::vector<float>, 2> delay;
    std::vector<float> holdValues, boxValues;
    std::vector<int64_t> holdIndices;
    size_t window = 2, head = 0, tail = 0, boxPos = 0, delayPos = 0;
    int64_t counter = 0;
    double boxSum = 0;
    float gain = 1.0f, releaseCoeff = 0, ceiling = 1.0f, lastGainReductionDb = 0.0f;
};
}
