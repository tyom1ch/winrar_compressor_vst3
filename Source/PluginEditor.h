#pragma once
#include <JuceHeader.h>
#include <array>
#include <memory>
#include "PluginProcessor.h"
#include "XpLookAndFeel.h"
#include "XpWidgets.h"
#include "XpDialogs.h"

class WinRARCompressorAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                                   private juce::Timer,
                                                   private juce::MenuBarModel,
                                                   private juce::ListBoxModel
{
public:
    explicit WinRARCompressorAudioProcessorEditor (WinRARCompressorAudioProcessor&);
    ~WinRARCompressorAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    // Content in design coordinates (1608 x 978), scaled by one transform.
    class Content final : public juce::Component
    {
    public:
        explicit Content (WinRARCompressorAudioProcessorEditor& e) : owner (e) {}
        void paint (juce::Graphics& g) override { owner.paintContent (g); }
    private:
        WinRARCompressorAudioProcessorEditor& owner;
    };

    void paintContent (juce::Graphics&);
    void timerCallback() override;
    void setUiScale (float);
    void fitLargestScale();

    // MenuBarModel
    juce::StringArray getMenuBarNames() override;
    juce::PopupMenu getMenuForIndex (int topLevelMenuIndex, const juce::String& menuName) override;
    void menuItemSelected (int menuItemID, int topLevelMenuIndex) override;

    // ListBoxModel (preset list)
    int getNumRows() override;
    void paintListBoxItem (int row, juce::Graphics&, int width, int height, bool selected) override;
    void listBoxItemClicked (int row, const juce::MouseEvent&) override;
    void returnKeyPressed (int row) override { presets().load (row); }

    PresetManager& presets() { return processor.presets; }
    void refreshPresets();
    void savePresetDialog();
    void deleteSelectedPreset();
    void importPreset();
    void exportPreset();
    void confirmReset();
    void toggleParam (const char* id);
    void setChoice (const char* id, int index);
    bool paramOn (const char* id) const;
    int choiceIndex (const char* id) const;

    WinRARCompressorAudioProcessor& processor;
    XP::LookAndFeel lnf;
    Content content { *this };

    XP::TitleBar titleBar;
    juce::MenuBarComponent menuBar;
    std::array<std::unique_ptr<XP::ToolButton>, 8> tools;
    XP::ToolButton bypassTool;

    XP::IconCombo presetCombo;
    juce::ListBox presetList;
    juce::TextButton saveButton, deleteButton;

    std::unique_ptr<XP::TransferGraph> graph;
    XP::LedMeters meters;

    std::array<XP::BookFader, 5> faders;
    std::array<std::unique_ptr<XP::ValueBox>, 5> valueBoxes;
    juce::ToggleButton autogainBox, limiterBox, vintageBox, oversamplingBox;
    juce::ComboBox detectorBox;

    XP::DialogHost dialogs;
    juce::TooltipWindow tooltip { &content, 700 };
    std::unique_ptr<juce::FileChooser> chooser;

    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    std::array<std::unique_ptr<SA>, 5> faderAttachments;
    std::unique_ptr<BA> autogainAttachment, limiterAttachment, vintageAttachment, oversamplingAttachment, bypassAttachment;
    std::unique_ptr<CA> detectorAttachment;

    juce::Image logo, banner, aboutBanner, aboutIcon, listIcon;
    float inDisplay = -120.0f, outDisplay = -120.0f;
    float currentScale = WinUI::defaultScale;
    bool updatingPresetUi = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WinRARCompressorAudioProcessorEditor)
};
