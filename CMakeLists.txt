cmake_minimum_required(VERSION 3.22)

project(WinRARCompressor VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

include(FetchContent)

# Pinned JUCE version: repeatable build, no manual SDK setup.
FetchContent_Declare(
    juce
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.15
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(juce)

juce_add_plugin(WinRARCompressor
    COMPANY_NAME "tyom1ch"
    BUNDLE_ID "com.tyom1ch.winrarcompressor"
    PLUGIN_MANUFACTURER_CODE Tym1
    PLUGIN_CODE WRCP
    FORMATS VST3 Standalone
    PRODUCT_NAME "WinRAR Compressor"
    DESCRIPTION "Compressor with WinRAR compression methods and corrupted-archive glitches"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Dynamics Stereo
)

file(GLOB WINRAR_ASSET_FILES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Assets/*.png")
juce_add_binary_data(WinRARAssets SOURCES ${WINRAR_ASSET_FILES})

juce_generate_juce_header(WinRARCompressor)

target_sources(WinRARCompressor PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/PluginEditor.cpp
    Source/PluginEditor.h
    Source/Parameters.h
    Source/CompressorEngine.h
    Source/DigitalCharm.h
    Source/Limiter.h
    Source/DspChain.h
    Source/PresetManager.cpp
    Source/PresetManager.h
    Source/FactoryPresets.h
    Source/EditorLayout.h
    Source/XpLookAndFeel.cpp
    Source/XpLookAndFeel.h
    Source/XpWidgets.cpp
    Source/XpWidgets.h
    Source/XpDialogs.cpp
    Source/XpDialogs.h
)

# Keep UTF-8 source labels intact in Windows/MSVC builds.
if(MSVC)
    target_compile_options(WinRARCompressor PRIVATE /utf-8)
endif()

target_compile_definitions(WinRARCompressor PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
)

target_link_libraries(WinRARCompressor PRIVATE
    WinRARAssets
    juce::juce_audio_utils
    juce::juce_dsp
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)
