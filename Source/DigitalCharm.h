#pragma once
#include "CompressorEngine.h"
#include <array>
#include <cstdint>
#include <vector>

namespace WinRARDSP
{
// Deterministic tiny PRNG: identical glitch sequences for identical audio.
struct XorShift
{
    uint32_t state = 0x5EED1234u;
    void seed (uint32_t s) noexcept { state = s != 0 ? s : 0x5EED1234u; }
    uint32_t next() noexcept { state ^= state << 13; state ^= state >> 17; state ^= state << 5; return state; }
    float uniform() noexcept { return static_cast<float> (next() >> 8) * (1.0f / 16777216.0f); }
    int range (int lo, int hi) noexcept { return lo + static_cast<int> (next() % static_cast<uint32_t> (hi - lo + 1)); }
};

// "Compression method": the harder the compressor works, the lossier the audio.
// Sample-and-hold decimation plus bit reduction scaled by current gain reduction.
// With method 0 or no gain reduction the signal passes bit-exact.
class LossyCodec
{
public:
    void prepare (double sampleRate) { srScale = static_cast<float> (sampleRate / 44100.0); reset(); }
    void reset() noexcept { phase = 1.0f; held.fill (0.0f); }

    // grDb <= 0. Returns the lossiness amount used (0..1) for display.
    float processFrame (float* frame, int numChannels, int method, float grDb) noexcept
    {
        const auto t = methodTraits (method);
        const float amount = std::clamp (-grDb / 18.0f, 0.0f, 1.0f) * t.lossDepth;
        if (amount <= 1.0e-4f) { phase = 1.0f; return 0.0f; }

        const float holdLength = 1.0f + amount * t.maxHold * srScale;
        phase += 1.0f / holdLength;
        const bool capture = phase >= 1.0f;
        if (capture) phase -= std::floor (phase);

        const float bits = 16.0f - amount * (16.0f - t.minBits);
        const float steps = std::exp2 (bits - 1.0f);
        for (int ch = 0; ch < numChannels; ++ch) {
            auto& h = held[static_cast<size_t> (ch)];
            if (capture) h = std::round (frame[ch] * steps) / steps;
            frame[ch] = h;
        }
        return amount;
    }

private:
    float srScale = 1.0f, phase = 1.0f;
    std::array<float, 2> held {};
};

// "Corrupted archive": rare digital glitches on compressed attacks.
// corruption = 0 never triggers and leaves the signal untouched.
class CorruptArchive
{
public:
    enum class Kind { none, stutter, bitDrop, reverse, gap };

    void prepare (double newSampleRate)
    {
        sampleRate = newSampleRate;
        size_t size = 1;
        while (size < static_cast<size_t> (sampleRate * 0.25)) size <<= 1;
        for (auto& h : history) h.assign (size, 0.0f);
        mask = size - 1;
        fastRelease = coeff (5.0f); slowRelease = coeff (300.0f);
        slowAttack = 1.0f - coeff (30.0f);
        reset();
    }

    void reset() noexcept
    {
        for (auto& h : history) std::fill (h.begin(), h.end(), 0.0f);
        writePos = 0; kind = Kind::none; remaining = 0; cooldown = 0; elapsed = 0;
        fastEnv = slowEnv = 0.0f; rng.seed (0x5EED1234u); events = 0;
    }

    // frame is processed in place. grDb is the current gain reduction (<= 0).
    void processFrame (float* frame, int numChannels, float corruption, float recovery, float grDb) noexcept
    {
        float peak = 0.0f;
        for (int ch = 0; ch < numChannels; ++ch) {
            history[static_cast<size_t> (ch)][writePos] = frame[ch];
            peak = std::max (peak, std::abs (frame[ch]));
        }
        // Transient detector: fast peak envelope against a slow one (linear domain).
        fastEnv = peak > fastEnv ? peak : fastEnv * fastRelease;
        slowEnv = peak > slowEnv ? slowEnv + slowAttack * (peak - slowEnv) : slowEnv * slowRelease;
        const bool transient = fastEnv > 1.0e-4f && fastEnv > 2.0f * std::max (slowEnv, 1.0e-6f); // > 6 dB jump

        if (cooldown > 0) --cooldown;
        if (kind == Kind::none && corruption > 0.0f && cooldown == 0
            && grDb < -1.0f && transient) {
            const float c = corruption * 0.01f;
            if (rng.uniform() < 0.15f + 0.6f * c * c)
                startEvent (c);
            else
                cooldown = samples (120.0f); // one dice roll per attack
        }

        if (kind != Kind::none) {
            const float r = recovery * 0.01f;
            const int fade = std::max (1, samples (0.3f + 7.7f * r));
            const float edge = std::min ({ 1.0f, static_cast<float> (elapsed + 1) / static_cast<float> (fade),
                                           static_cast<float> (remaining) / static_cast<float> (fade) });
            const float wet = edge * (1.0f - 0.7f * r);
            for (int ch = 0; ch < numChannels; ++ch) {
                const float glitch = glitchSample (ch, frame[ch]);
                frame[ch] += wet * (glitch - frame[ch]);
            }
            ++elapsed;
            if (--remaining <= 0) kind = Kind::none;
        }
        writePos = (writePos + 1) & mask;
    }

    int getEventCount() const noexcept { return events; }
    Kind getCurrentKind() const noexcept { return kind; }

private:
    void startEvent (float c) noexcept
    {
        const float pick = rng.uniform();
        kind = pick < 0.45f ? Kind::stutter : pick < 0.7f ? Kind::bitDrop : pick < 0.9f ? Kind::reverse : Kind::gap;
        loopLength = std::max (8, samples (5.0f + 35.0f * rng.uniform()));
        switch (kind) {
            case Kind::stutter: remaining = loopLength * rng.range (2, 4); break;
            case Kind::reverse: remaining = loopLength; break;
            case Kind::bitDrop: remaining = samples (10.0f + 50.0f * rng.uniform()); break;
            case Kind::gap:     remaining = samples (5.0f + 15.0f * rng.uniform()); break;
            case Kind::none:    break;
        }
        // Stutter repeats the block just written; reverse reads it backwards.
        loopStart = (writePos + mask + 1 - static_cast<size_t> (loopLength)) & mask;
        dropBits = static_cast<float> (rng.range (3, 6));
        elapsed = 0;
        cooldown = remaining + samples (800.0f - 720.0f * c);
        ++events;
    }

    float glitchSample (int ch, float x) noexcept
    {
        const auto& h = history[static_cast<size_t> (ch)];
        switch (kind) {
            case Kind::stutter: return h[(loopStart + static_cast<size_t> (elapsed % loopLength)) & mask];
            case Kind::reverse: return h[(loopStart + static_cast<size_t> (loopLength - 1 - elapsed % loopLength)) & mask];
            case Kind::bitDrop: {
                const float steps = std::exp2 (dropBits - 1.0f);
                // Sample drop-outs are deterministic per position, same on both channels.
                if (((static_cast<uint32_t> (elapsed) * 2654435761u) >> 28) < 3u) return 0.0f;
                return std::round (x * steps) / steps;
            }
            case Kind::gap: return 0.0f;
            case Kind::none: break;
        }
        return x;
    }

    int samples (float ms) const noexcept { return std::max (1, static_cast<int> (ms * 0.001 * sampleRate)); }
    float coeff (float ms) const noexcept { return static_cast<float> (std::exp (-1.0 / (ms * 0.001 * sampleRate))); }

    double sampleRate = 44100.0;
    std::array<std::vector<float>, 2> history;
    size_t mask = 0, writePos = 0, loopStart = 0;
    Kind kind = Kind::none;
    int remaining = 0, cooldown = 0, elapsed = 0, loopLength = 8, events = 0;
    float dropBits = 4.0f, fastEnv = 0, slowEnv = 0, fastRelease = 0, slowRelease = 0, slowAttack = 0;
    XorShift rng;
};
}
