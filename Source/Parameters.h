#pragma once
#include <JuceHeader.h>
#include <array>

// Parameter IDs, ranges and display text. Order and IDs are part of saved
// projects and automation: only append new parameters at the end.
namespace WinRARParams
{
inline constexpr const char* threshold   = "threshold";
inline constexpr const char* ratio       = "ratio";
inline constexpr const char* attack      = "attack";
inline constexpr const char* release     = "release";
inline constexpr const char* knee        = "knee";
inline constexpr const char* autogain    = "autogain";
inline constexpr const char* limiter     = "limiter";
inline constexpr const char* vintage     = "vintage";
inline constexpr const char* oversampling = "oversampling";
inline constexpr const char* detector    = "detector";
inline constexpr const char* method      = "method";
inline constexpr const char* dictionary  = "dictionary";
inline constexpr const char* corruption  = "corruption";
inline constexpr const char* recovery    = "recovery";
inline constexpr const char* mix         = "mix";
inline constexpr const char* output      = "output";
inline constexpr const char* bypass      = "bypass";

inline constexpr float ratioInfinity = 20.0f; // top of the range reads as "∞ : 1"

inline juce::StringArray detectorNames() { return { "Peak", "RMS", "Solid" }; }

inline juce::StringArray methodNames()
{
    return { juce::String::fromUTF8 ("Без сжатия"), juce::String::fromUTF8 ("Скоростной"),
             juce::String::fromUTF8 ("Быстрый"),    juce::String::fromUTF8 ("Обычный"),
             juce::String::fromUTF8 ("Хороший"),    juce::String::fromUTF8 ("Максимальный") };
}

// "Dictionary size" selects the detector window, as in the RAR archive dialog.
inline juce::StringArray dictionaryNames()
{
    return { juce::String::fromUTF8 ("128 КБ"), juce::String::fromUTF8 ("256 КБ"),
             juce::String::fromUTF8 ("512 КБ"), juce::String::fromUTF8 ("1 МБ"),
             juce::String::fromUTF8 ("2 МБ"),   juce::String::fromUTF8 ("4 МБ"),
             juce::String::fromUTF8 ("8 МБ") };
}
inline juce::String ratioText (float value)
{
    if (value >= ratioInfinity - 0.005f) return juce::String::fromUTF8 ("∞ : 1");
    return juce::String (value, 2) + " : 1";
}

inline juce::String msText (float value)
{
    if (value < 1.0f)   return juce::String (value, 2) + " ms";
    if (value < 100.0f) return juce::String (value, 1) + " ms";
    return juce::String (juce::roundToInt (value)) + " ms";
}

inline juce::String dbText (float value) { return juce::String (value, 1) + " dB"; }

inline juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using APF = juce::AudioParameterFloat;
    using APB = juce::AudioParameterBool;
    using APC = juce::AudioParameterChoice;
    using Attr = juce::AudioParameterFloatAttributes;

    const auto withText = [] (std::function<juce::String (float)> fn, const char* label) {
        return Attr().withLabel (label).withStringFromValueFunction ([fn] (float v, int) { return fn (v); });
    };
    const auto pct = [] (float v) { return juce::String (juce::roundToInt (v)) + "%"; };

    juce::NormalisableRange<float> ratioRange { 1.0f, ratioInfinity, 0.01f };
    ratioRange.setSkewForCentre (4.0f);
    juce::NormalisableRange<float> attackRange { 0.1f, 100.0f, 0.01f };
    attackRange.setSkewForCentre (10.0f);
    juce::NormalisableRange<float> releaseRange { 10.0f, 2000.0f, 0.1f };
    releaseRange.setSkewForCentre (150.0f);

    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;
    p.push_back (std::make_unique<APF> (juce::ParameterID { threshold, 1 }, "Threshold",
        juce::NormalisableRange<float> { -60.0f, 0.0f, 0.1f }, -18.0f, withText (dbText, "dB")));
    p.push_back (std::make_unique<APF> (juce::ParameterID { ratio, 1 }, "Ratio", ratioRange, 4.0f,
        withText (ratioText, "")));
    p.push_back (std::make_unique<APF> (juce::ParameterID { attack, 1 }, "Attack", attackRange, 10.0f,
        withText (msText, "ms")));
    p.push_back (std::make_unique<APF> (juce::ParameterID { release, 1 }, "Release", releaseRange, 100.0f,
        withText (msText, "ms")));
    p.push_back (std::make_unique<APF> (juce::ParameterID { knee, 1 }, "Knee",
        juce::NormalisableRange<float> { 0.0f, 24.0f, 0.1f }, 6.0f, withText (dbText, "dB")));
    p.push_back (std::make_unique<APB> (juce::ParameterID { autogain, 1 }, "Auto Gain", true));
    p.push_back (std::make_unique<APB> (juce::ParameterID { limiter, 1 }, "Limiter", false));
    p.push_back (std::make_unique<APB> (juce::ParameterID { vintage, 1 }, "Vintage", false));
    p.push_back (std::make_unique<APB> (juce::ParameterID { oversampling, 1 }, "Oversampling", true));
    p.push_back (std::make_unique<APC> (juce::ParameterID { detector, 1 }, "Detector", detectorNames(), 1));
    p.push_back (std::make_unique<APC> (juce::ParameterID { method, 1 }, "Compression Method", methodNames(), 0));
    p.push_back (std::make_unique<APC> (juce::ParameterID { dictionary, 1 }, "Dictionary", dictionaryNames(), 3));
    p.push_back (std::make_unique<APF> (juce::ParameterID { corruption, 1 }, "Corruption",
        juce::NormalisableRange<float> { 0.0f, 100.0f, 0.1f }, 0.0f, withText (pct, "%")));
    p.push_back (std::make_unique<APF> (juce::ParameterID { recovery, 1 }, "Recovery Record",
        juce::NormalisableRange<float> { 0.0f, 100.0f, 0.1f }, 30.0f, withText (pct, "%")));
    p.push_back (std::make_unique<APF> (juce::ParameterID { mix, 1 }, "Mix",
        juce::NormalisableRange<float> { 0.0f, 100.0f, 0.1f }, 100.0f, withText (pct, "%")));
    p.push_back (std::make_unique<APF> (juce::ParameterID { output, 1 }, "Output",
        juce::NormalisableRange<float> { -24.0f, 12.0f, 0.1f }, 0.0f, withText (dbText, "dB")));
    p.push_back (std::make_unique<APB> (juce::ParameterID { bypass, 1 }, "Bypass", false));
    return { p.begin(), p.end() };
}
}
