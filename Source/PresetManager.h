#pragma once
#include <JuceHeader.h>
#include "FactoryPresets.h"

// Factory presets (built in) plus user presets stored as XML files in
// %APPDATA%\WinRAR Compressor\Presets (or the platform equivalent).
// All methods are for the message thread.
class PresetManager
{
public:
    struct Entry { juce::String name; bool factory = true; juce::File file; int factoryIndex = -1; };

    explicit PresetManager (juce::AudioProcessorValueTreeState&);

    static juce::File getUserPresetFolder();
    static constexpr const char* fileExtension = ".wrcp";

    // Factory presets first, then user presets sorted by name.
    const juce::Array<Entry>& getEntries() const noexcept { return entries; }
    void refresh();

    bool load (int entryIndex);
    void loadFactory (int factoryIndex);
    bool saveUser (const juce::String& name);
    bool deleteUser (int entryIndex);
    bool exportTo (const juce::File& file) const;
    bool importFrom (const juce::File& file);
    void resetToDefault() { loadFactory (0); }

    juce::String getCurrentName() const { return currentName; }
    void setCurrentName (const juce::String& n) { currentName = n; }
    int indexOf (const juce::String& name) const;

    std::function<void()> onChange; // preset list or current preset changed

private:
    void applyValueTree (const juce::ValueTree& presetState);
    juce::ValueTree captureState (const juce::String& name) const;
    void setParam (const char* id, float realValue);
    static juce::String sanitise (const juce::String& name);

    juce::AudioProcessorValueTreeState& apvts;
    juce::Array<Entry> entries;
    juce::String currentName { juce::String::fromUTF8 (WinRARPresets::factory[0].name) };
};
