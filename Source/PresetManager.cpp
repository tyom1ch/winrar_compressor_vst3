#include "PresetManager.h"
#include "Parameters.h"

namespace P = WinRARParams;

PresetManager::PresetManager (juce::AudioProcessorValueTreeState& state) : apvts (state)
{
    refresh();
}

juce::File PresetManager::getUserPresetFolder()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
        .getChildFile ("WinRAR Compressor").getChildFile ("Presets");
}

void PresetManager::refresh()
{
    entries.clearQuick();
    for (int i = 0; i < static_cast<int> (WinRARPresets::factory.size()); ++i)
        entries.add ({ juce::String::fromUTF8 (WinRARPresets::factory[static_cast<size_t> (i)].name), true, {}, i });

    auto files = getUserPresetFolder().findChildFiles (juce::File::findFiles, false, juce::String ("*") + fileExtension);
    files.sort();
    for (const auto& f : files) {
        juce::String name = f.getFileNameWithoutExtension();
        if (auto xml = juce::XmlDocument::parse (f))
            name = xml->getStringAttribute ("presetName", name);
        entries.add ({ name, false, f, -1 });
    }
}

int PresetManager::indexOf (const juce::String& name) const
{
    for (int i = 0; i < entries.size(); ++i)
        if (entries.getReference (i).name == name) return i;
    return -1;
}

void PresetManager::setParam (const char* id, float realValue)
{
    if (auto* p = apvts.getParameter (id)) {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (realValue));
        p->endChangeGesture();
    }
}

void PresetManager::loadFactory (int index)
{
    index = juce::jlimit (0, static_cast<int> (WinRARPresets::factory.size()) - 1, index);
    const auto& f = WinRARPresets::factory[static_cast<size_t> (index)];
    setParam (P::threshold, f.threshold);   setParam (P::ratio, f.ratio);
    setParam (P::attack, f.attack);         setParam (P::release, f.release);
    setParam (P::knee, f.knee);
    setParam (P::autogain, f.autogain ? 1.0f : 0.0f);
    setParam (P::limiter, f.limiter ? 1.0f : 0.0f);
    setParam (P::vintage, f.vintage ? 1.0f : 0.0f);
    setParam (P::oversampling, f.oversampling ? 1.0f : 0.0f);
    setParam (P::detector, static_cast<float> (f.detector));
    setParam (P::method, static_cast<float> (f.method));
    setParam (P::dictionary, static_cast<float> (f.dictionary));
    setParam (P::corruption, f.corruption); setParam (P::recovery, f.recovery);
    setParam (P::mix, f.mix);               setParam (P::output, f.output);
    currentName = juce::String::fromUTF8 (f.name);
    if (onChange) onChange();
}

bool PresetManager::load (int entryIndex)
{
    if (! juce::isPositiveAndBelow (entryIndex, entries.size())) return false;
    const auto& e = entries.getReference (entryIndex);
    if (e.factory) { loadFactory (e.factoryIndex); return true; }
    if (auto xml = juce::XmlDocument::parse (e.file)) {
        applyValueTree (juce::ValueTree::fromXml (*xml));
        currentName = e.name;
        if (onChange) onChange();
        return true;
    }
    return false;
}

juce::ValueTree PresetManager::captureState (const juce::String& name) const
{
    juce::ValueTree preset ("WINRAR_PRESET");
    preset.setProperty ("presetName", name, nullptr);
    preset.setProperty ("version", 1, nullptr);
    for (auto* param : apvts.processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (param)) {
            if (ranged->getParameterID() == P::bypass) continue;
            juce::ValueTree p ("PARAM");
            p.setProperty ("id", ranged->getParameterID(), nullptr);
            p.setProperty ("value", ranged->convertFrom0to1 (ranged->getValue()), nullptr);
            preset.addChild (p, -1, nullptr);
        }
    return preset;
}

void PresetManager::applyValueTree (const juce::ValueTree& preset)
{
    for (const auto& child : preset)
        if (child.hasType ("PARAM")) {
            const auto id = child.getProperty ("id").toString();
            if (id == P::bypass) continue;
            setParam (id.toRawUTF8(), static_cast<float> (child.getProperty ("value")));
        }
}

juce::String PresetManager::sanitise (const juce::String& name)
{
    auto s = name.trim().removeCharacters ("\\/:*?\"<>|");
    return s.isEmpty() ? juce::String ("Preset") : s.substring (0, 64);
}

bool PresetManager::saveUser (const juce::String& rawName)
{
    const auto name = sanitise (rawName);
    auto folder = getUserPresetFolder();
    if (! folder.createDirectory()) return false;
    auto xml = captureState (name).createXml();
    if (xml == nullptr || ! xml->writeTo (folder.getChildFile (name + fileExtension))) return false;
    currentName = name;
    refresh();
    if (onChange) onChange();
    return true;
}

bool PresetManager::deleteUser (int entryIndex)
{
    if (! juce::isPositiveAndBelow (entryIndex, entries.size())) return false;
    const auto e = entries.getReference (entryIndex);
    if (e.factory || ! e.file.deleteFile()) return false;
    refresh();
    if (onChange) onChange();
    return true;
}

bool PresetManager::exportTo (const juce::File& file) const
{
    auto xml = captureState (currentName).createXml();
    return xml != nullptr && xml->writeTo (file);
}

bool PresetManager::importFrom (const juce::File& file)
{
    auto xml = juce::XmlDocument::parse (file);
    if (xml == nullptr || ! xml->hasTagName ("WINRAR_PRESET")) return false;
    applyValueTree (juce::ValueTree::fromXml (*xml));
    currentName = xml->getStringAttribute ("presetName", file.getFileNameWithoutExtension());
    if (onChange) onChange();
    return true;
}
