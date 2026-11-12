#pragma once
#include <JuceHeader.h>
#include <functional>
#include <memory>
#include "XpWidgets.h"

class WinRARCompressorAudioProcessor;

// XP-style modal windows drawn inside the plugin editor (no OS windows, so they
// scale with the UI and behave in every DAW). One dialog at a time.
namespace XP
{
enum class Icon { none, info, warning, error, question, archive };

class DialogWindow;

// Transparent layer over the whole editor content that blocks the controls
// beneath while a dialog is open.
class DialogHost final : public juce::Component
{
public:
    DialogHost();
    ~DialogHost() override;
    void show (std::unique_ptr<DialogWindow>);
    void closeCurrent();
    bool isShowingDialog() const noexcept { return current != nullptr; }
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override; // clicks outside: flash the dialog
private:
    std::unique_ptr<DialogWindow> current;
};

class DialogWindow : public juce::Component
{
public:
    DialogWindow (const juce::String& title, std::unique_ptr<juce::Component> body,
                  const juce::StringArray& buttons, std::function<void (int)> onResult);
    ~DialogWindow() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

    juce::Component* getBody() const noexcept { return body.get(); }
    juce::TextButton* getButton (int index) const noexcept { return juce::isPositiveAndBelow (index, buttons.size()) ? buttons[index] : nullptr; }
    void finish (int result);
    void flash();

    DialogHost* host = nullptr;
    int escapeResult = 0;

private:
    static constexpr int captionHeight = 58, border = 6, buttonRowHeight = 76;
    juce::String title;
    std::unique_ptr<juce::Component> body;
    juce::OwnedArray<juce::TextButton> buttons;
    CaptionButton closeButton { 2 };
    std::function<void (int)> onResult;
    juce::ComponentDragger dragger;
    int flashCount = 0;
    struct Flasher;
    std::unique_ptr<juce::Timer> flasher;
};

// Ready-made dialogs ---------------------------------------------------------
void showMessage (DialogHost&, const juce::String& title, const juce::String& text, Icon icon,
                  const juce::StringArray& buttons = { "OK" }, std::function<void (int)> onResult = nullptr);
void showNag (DialogHost&, WinRARCompressorAudioProcessor&);
void showArchiveParameters (DialogHost&, WinRARCompressorAudioProcessor&);
void showTest (DialogHost&, WinRARCompressorAudioProcessor&);
void showWizard (DialogHost&, WinRARCompressorAudioProcessor&);
void showFind (DialogHost&, WinRARCompressorAudioProcessor&);
void showAbout (DialogHost&);
void showSavePreset (DialogHost&, const juce::String& suggestedName, std::function<void (const juce::String&)> onSave);
}
