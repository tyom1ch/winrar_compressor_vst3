#include "DspChain.h"
#include <cmath>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>

using namespace WinRARDSP;

static int checks = 0;
static void require (bool ok, const std::string& message)
{
    ++checks;
    if (! ok) throw std::runtime_error (message);
}

static juce::AudioBuffer<float> makeSignal (int channels, int samples, const std::function<float (int, int)>& fn)
{
    juce::AudioBuffer<float> b (channels, samples);
    for (int ch = 0; ch < channels; ++ch)
        for (int i = 0; i < samples; ++i) b.setSample (ch, i, fn (ch, i));
    return b;
}

static float sine (int i, float freq, float amp, double sr = 48000.0)
{
    return amp * static_cast<float> (std::sin (2.0 * juce::MathConstants<double>::pi * freq * i / sr));
}

// Drum-like bursts: decaying noise hits every 250 ms.
static float hits (int ch, int i, double sr = 48000.0)
{
    const int period = static_cast<int> (0.25 * sr);
    const int pos = i % period;
    const uint32_t h = static_cast<uint32_t> (i * 1664525 + 1013904223 + ch * 7);
    const float noise = static_cast<float> ((h >> 9) & 0xffff) / 32768.0f - 1.0f;
    return 0.9f * noise * std::exp (-static_cast<float> (pos) / static_cast<float> (0.03 * sr)) + sine (i, 110.0f, 0.2f);
}

static ChainSettings cleanSettings()
{
    ChainSettings s;
    s.comp.thresholdDb = 0.0f; s.comp.ratio = 1.0f; s.comp.kneeDb = 0.0f;
    s.autogain = false; s.limiter = false; s.oversampling = false;
    s.corruption = 0.0f; s.mix = 100.0f; s.outputDb = 0.0f;
    return s;
}

static juce::AudioBuffer<float> run (ChainSettings s, const juce::AudioBuffer<float>& input, int block, double sr = 48000.0,
                                     Chain* chainOut = nullptr)
{
    Chain local;
    Chain& chain = chainOut != nullptr ? *chainOut : local;
    chain.setSettings (s);
    chain.prepare (sr, input.getNumChannels());
    juce::AudioBuffer<float> out; out.makeCopyOf (input);
    for (int offset = 0; offset < out.getNumSamples(); offset += block) {
        const int n = std::min (block, out.getNumSamples() - offset);
        juce::AudioBuffer<float> view (out.getArrayOfWritePointers(), out.getNumChannels(), offset, n);
        chain.process (view);
    }
    return out;
}

static void checkStaticCurve()
{
    require (std::abs (staticGainReduction (-10.0f, -20.0f, 4.0f, 0.0f) + 7.5f) < 1e-5f, "hard knee 4:1");
    require (staticGainReduction (-30.0f, -20.0f, 4.0f, 0.0f) == 0.0f, "below threshold must be untouched");
    require (std::abs (staticGainReduction (-20.0f, -20.0f, 4.0f, 6.0f) + 0.5625f) < 1e-5f, "soft knee centre");
    require (std::abs (staticGainReduction (-17.0f, -20.0f, 4.0f, 6.0f) + 2.25f) < 1e-4f, "soft knee upper edge continuity");
    require (std::abs (staticGainReduction (0.0f, -20.0f, 20.0f, 0.0f) + 20.0f) < 1e-5f, "infinity : 1 at top of range");
    require (std::abs (autoMakeupDb (-20.0f, 4.0f, 0.0f) - 7.5f) < 1e-5f, "auto make-up = half of 0 dBFS reduction");
}

static void checkBallistics()
{
    const double sr = 48000.0;
    CompressorEngine c;
    c.prepare (sr);
    CompressorSettings s;
    s.thresholdDb = -20.0f; s.ratio = 4.0f; s.kneeDb = 0.0f; s.detector = Detector::peak;
    s.attackMs = 10.0f; s.releaseMs = 100.0f;
    c.setSettings (s);
    float frame[2] { 1.0f, 1.0f };
    const float target = -15.0f; // 0 dBFS over -20 dB at 4:1
    int crossed = -1;
    for (int i = 0; i < 48000; ++i) {
        frame[0] = frame[1] = 1.0f;
        const float gr = c.processFrame (frame, 2);
        if (crossed < 0 && gr <= target * (1.0f - std::exp (-1.0f))) crossed = i;
    }
    require (std::abs (crossed - 480) < 10, "attack time constant 10 ms (got " + std::to_string (crossed) + " samples)");
    require (std::abs (c.getEnvelopeDb() - target) < 0.01f, "steady-state reduction");
    int released = -1;
    for (int i = 0; i < 48000; ++i) {
        frame[0] = frame[1] = 0.0f;
        const float gr = c.processFrame (frame, 2);
        if (released < 0 && gr >= target * std::exp (-1.0f)) released = i;
    }
    require (std::abs (released - 4800) < 30, "release time constant 100 ms (got " + std::to_string (released) + ")");

    // RMS detector reads a sine at its peak level (+3 dB correction).
    CompressorEngine r;
    r.prepare (sr);
    s.detector = Detector::rms; s.attackMs = 1.0f;
    r.setSettings (s);
    for (int i = 0; i < 48000; ++i) { frame[0] = frame[1] = sine (i, 1000.0f, 0.5f); r.processFrame (frame, 2); }
    require (std::abs (r.getLevelDb() + 6.02f) < 0.3f, "RMS sine level reads as peak dBFS");
    require (std::abs (r.getEnvelopeDb() + 10.5f) < 0.4f, "RMS steady reduction for -6 dBFS sine");
}

static void checkTransparency()
{
    // Unity settings: output must be the input delayed by the reported latency, bit-exact.
    for (int channels : { 1, 2 }) {
        auto in = makeSignal (channels, 20000, [] (int ch, int i) { return hits (ch, i); });
        Chain chain;
        auto out = run (cleanSettings(), in, 512, 48000.0, &chain);
        const int lat = chain.getLatency();
        require (lat > 0, "latency must be reported");
        for (int ch = 0; ch < channels; ++ch)
            for (int i = lat; i < in.getNumSamples(); ++i)
                require (out.getSample (ch, i) == in.getSample (ch, i - lat), "unity chain must be bit-exact delay");
    }
}

static void checkMethodIsCleanWithoutReduction()
{
    // Below threshold: every compression method passes the signal untouched.
    auto in = makeSignal (2, 24000, [] (int, int i) { return sine (i, 440.0f, 0.05f); });
    auto s = cleanSettings();
    s.comp.thresholdDb = -10.0f; s.comp.ratio = 8.0f;
    auto reference = run (s, in, 256);
    for (int m = 1; m < numMethods; ++m) {
        s.comp.method = m;
        auto out = run (s, in, 256);
        for (int i = 0; i < out.getNumSamples(); ++i)
            require (out.getSample (0, i) == reference.getSample (0, i), "method changed audio without gain reduction");
    }
    // With heavy reduction "Максимальный" must differ audibly from "Без сжатия".
    auto loud = makeSignal (2, 48000, [] (int ch, int i) { return hits (ch, i); });
    s.comp.thresholdDb = -36.0f; s.comp.ratio = 10.0f; s.comp.method = 0;
    auto store = run (s, loud, 512);
    s.comp.method = 5;
    auto best = run (s, loud, 512);
    double diff = 0;
    for (int i = 0; i < best.getNumSamples(); ++i) diff += std::abs (best.getSample (0, i) - store.getSample (0, i));
    require (diff / best.getNumSamples() > 1e-4, "maximum method must add digital character under reduction");
}

static void checkCorruption()
{
    auto in = makeSignal (2, 48000 * 6, [] (int ch, int i) { return hits (ch, i); });
    auto s = cleanSettings();
    s.comp.thresholdDb = -30.0f; s.comp.ratio = 6.0f; s.comp.attackMs = 1.0f; s.comp.detector = Detector::peak;

    Chain zero;
    auto a = run (s, in, 512, 48000.0, &zero);
    require (zero.getCorruptionEvents() == 0, "corruption 0% must never glitch");
    s.recovery = 90.0f;
    auto b = run (s, in, 512);
    for (int i = 0; i < a.getNumSamples(); ++i)
        require (a.getSample (1, i) == b.getSample (1, i), "recovery must do nothing without corruption");

    s.corruption = 100.0f; s.recovery = 0.0f;
    Chain c1, c2;
    auto g1 = run (s, in, 512, 48000.0, &c1);
    auto g2 = run (s, in, 333, 48000.0, &c2);
    require (c1.getCorruptionEvents() >= 4, "corruption 100% must produce glitches (got " + std::to_string (c1.getCorruptionEvents()) + ")");
    require (c1.getCorruptionEvents() == c2.getCorruptionEvents(), "glitches must not depend on block size");
    for (int i = 0; i < g1.getNumSamples(); ++i) {
        require (std::isfinite (g1.getSample (0, i)), "glitch produced NaN/Inf");
        require (std::abs (g1.getSample (0, i) - g2.getSample (0, i)) < 1e-5f, "glitches must be deterministic");
    }
    std::cout << "corruption events (6 s of hits): " << c1.getCorruptionEvents() << "\n";
}

static void checkLimiter()
{
    auto in = makeSignal (2, 48000, [] (int ch, int i) { return sine (i, 220.0f + 30.0f * ch, 2.5f) + 0.3f * hits (ch, i); });
    auto s = cleanSettings();
    s.limiter = true;
    Chain chain;
    auto out = run (s, in, 512, 48000.0, &chain);
    const float ceiling = dbToGain (Limiter::ceilingDb);
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 4800; i < out.getNumSamples(); ++i) // after the limiter switch-on ramp
            require (std::abs (out.getSample (ch, i)) <= ceiling + 1e-6f, "limiter ceiling exceeded");
}

static void checkBlockIndependenceAndSettings()
{
    auto in = makeSignal (2, 30000, [] (int ch, int i) { return hits (ch, i); });
    auto s = cleanSettings();
    s.comp.thresholdDb = -24.0f; s.comp.ratio = 4.0f; s.comp.kneeDb = 6.0f;
    s.comp.vintage = true; s.oversampling = true; s.autogain = true; s.limiter = true; s.comp.method = 3; s.mix = 70.0f;
    auto ref = run (s, in, 4096);
    for (int block : { 1, 64, 511, 512, 1000 }) {
        auto out = run (s, in, block);
        for (int i = 0; i < out.getNumSamples(); ++i)
            require (std::abs (out.getSample (1, i) - ref.getSample (1, i)) < 2e-5f,
                     "output depends on block size " + std::to_string (block));
    }
    // Latency is fixed regardless of options and sample rate family.
    for (double sr : { 44100.0, 48000.0, 96000.0 }) {
        Chain a, b;
        auto s1 = cleanSettings(); auto s2 = s;
        a.setSettings (s1); a.prepare (sr, 2);
        b.setSettings (s2); b.prepare (sr, 2);
        require (a.getLatency() == b.getLatency(), "latency must not depend on options");
    }
}

static void checkSilenceAndExtremes()
{
    auto silence = makeSignal (2, 48000, [] (int, int) { return 0.0f; });
    auto s = cleanSettings();
    s.comp.thresholdDb = -60.0f; s.comp.ratio = 20.0f; s.comp.method = 5; s.corruption = 100.0f;
    s.comp.vintage = true; s.oversampling = true; s.limiter = true; s.autogain = true;
    auto out = run (s, silence, 512);
    for (int i = 0; i < out.getNumSamples(); ++i)
        require (std::abs (out.getSample (0, i)) < 1e-6f, "silence must stay silent");
    auto hot = makeSignal (2, 48000, [] (int ch, int i) { return 8.0f * hits (ch, i); });
    out = run (s, hot, 777);
    for (int i = 0; i < out.getNumSamples(); ++i)
        require (std::isfinite (out.getSample (0, i)) && std::abs (out.getSample (0, i)) <= 1.0f, "extreme input not contained");
}

int main()
{
    try {
        checkStaticCurve();
        checkBallistics();
        checkTransparency();
        checkMethodIsCleanWithoutReduction();
        checkCorruption();
        checkLimiter();
        checkBlockIndependenceAndSettings();
        checkSilenceAndExtremes();
    } catch (const std::exception& e) {
        std::cerr << "FAIL: " << e.what() << "\n";
        return 1;
    }
    std::cout << "PASS: " << checks << " checks (curve, ballistics, transparency, methods, corruption, limiter, blocks, extremes)\n";
    return 0;
}
