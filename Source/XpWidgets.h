#pragma once
#include <JuceHeader.h>
#include <array>
#include <functional>
#include "XpLookAndFeel.h"

namespace XP
{
// Embedded PNG by base name ("tb_open" -> BinaryData::tb_open_png). Cached.
juce::Image asset (const char* name);

//==============================================================================
class CaptionButton final : public juce::Button
{
public:
    explicit CaptionButton (int kindIn) : juce::Button ({}), kind (kindIn) {}
    void paintButton (juce::Graphics& g, bool hover, bool down) override { drawCaptionButton (g, getLocalBounds().toFloat(), kind, hover, down); }
private:
    int kind;
};

class TitleBar final : public juce::Component
{
public:
    TitleBar();
    void paint (juce::Graphics&) override;
    void resized() override;
    void setTitle (const juce::String& t) { title = t; repaint(); }
    std::function<void()> onMinimise, onMaximise, onClose;
private:
    juce::String title { "WinRAR Compressor (VST)" };
    CaptionButton minButton { 0 }, maxButton { 1 }, closeButton { 2 };
    juce::Image icon;
};

//==============================================================================
// Large toolbar button: picture above a caption, XP hot-tracking.
class ToolButton final : public juce::Button
{
public:
    ToolButton (const juce::String& caption, const char* imageName);
    void paintButton (juce::Graphics&, bool hover, bool down) override;
private:
    juce::Image image;
};

//==============================================================================
// Vertical fader drawn as a stack of WinRAR books with an XP slider thumb.
class BookFader final : public juce::Slider
{
public:
    static constexpr int thumbRadius = 26;
    BookFader();
    void paint (juce::Graphics&) override;
};

// Editable value field under a fader, kept in sync with it.
class ValueBox final : public juce::Label, private juce::Slider::Listener
{
public:
    explicit ValueBox (juce::Slider&);
    ~ValueBox() override;
    void refresh();
private:
    void sliderValueChanged (juce::Slider*) override { refresh(); }
    void textWasEdited() override;
    juce::Slider& slider;
};

//==============================================================================
class LedMeters final : public juce::Component
{
public:
    void paint (juce::Graphics&) override;
    void setLevels (float inDb, float outDb);
    static float dbToPosition (float db) noexcept; // 0 = top (0 dB) .. 1 = bottom (-inf)
private:
    float inLevel = -120.0f, outLevel = -120.0f;
};

//==============================================================================
// Transfer curve with draggable threshold / ratio handles, or GR history.
class TransferGraph final : public juce::Component, public juce::SettableTooltipClient
{
public:
    TransferGraph (juce::RangedAudioParameter& threshold, juce::RangedAudioParameter& ratio,
                   juce::RangedAudioParameter& knee);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

    void setLive (float inputDb, float grDb);
    void setHistoryMode (bool on) { historyMode = on; repaint(); }
    bool isHistoryMode() const noexcept { return historyMode; }

private:
    juce::Rectangle<float> axes() const;
    float xFor (float db) const;
    float yFor (float db) const;
    float dbForX (float x) const;
    float dbForY (float y) const;
    juce::Point<float> thresholdHandle() const;
    juce::Point<float> endHandle() const;
    void setParam (juce::RangedAudioParameter&, float value);

    juce::RangedAudioParameter& threshold;
    juce::RangedAudioParameter& ratio;
    juce::RangedAudioParameter& knee;
    enum class Drag { none, threshold, ratio } drag = Drag::none;
    bool historyMode = false;
    float liveIn = -120.0f, liveGr = 0.0f;
    std::array<float, 256> history {};
    int historyPos = 0;
};

//==============================================================================
// Combo box with a small picture left of the text (preset selector).
class IconCombo final : public juce::ComboBox
{
public:
    IconCombo();
    void paintOverChildren (juce::Graphics&) override;
private:
    juce::Image icon;
};
}
