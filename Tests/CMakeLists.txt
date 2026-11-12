cmake_minimum_required(VERSION 3.22)
project(WinRARCompressorChecks LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(JUCE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../build/_deps/juce-src" CACHE PATH "JUCE 8 source directory")
if(NOT EXISTS "${JUCE_SOURCE_DIR}/modules/juce_dsp/juce_dsp.cpp")
    message(FATAL_ERROR "Set JUCE_SOURCE_DIR to the JUCE source downloaded by the plugin build")
endif()
add_library(juce_headless STATIC
    ${JUCE_SOURCE_DIR}/modules/juce_core/juce_core.cpp
    ${JUCE_SOURCE_DIR}/modules/juce_core/juce_core_CompilationTime.cpp
    ${JUCE_SOURCE_DIR}/modules/juce_events/juce_events.cpp
    ${JUCE_SOURCE_DIR}/modules/juce_audio_basics/juce_audio_basics.cpp
    ${JUCE_SOURCE_DIR}/modules/juce_audio_formats/juce_audio_formats.cpp
    ${JUCE_SOURCE_DIR}/modules/juce_dsp/juce_dsp.cpp)
target_include_directories(juce_headless PUBLIC ${JUCE_SOURCE_DIR}/modules include ../Source)
target_compile_definitions(juce_headless PUBLIC
    JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1 JUCE_STANDALONE_APPLICATION=1
    JUCE_USE_CURL=0 JUCE_USE_FLAC=0 JUCE_USE_OGGVORBIS=0 JUCE_USE_MP3AUDIOFORMAT=0)
if(UNIX AND NOT APPLE)
    target_link_libraries(juce_headless PUBLIC pthread dl rt)
elseif(WIN32 AND NOT MSVC)
    target_link_libraries(juce_headless PUBLIC ws2_32 winmm version shlwapi ole32 oleaut32 uuid wininet imm32 rpcrt4 comdlg32 crypt32)
endif()
add_executable(dsp_checks dsp_checks.cpp)
target_link_libraries(dsp_checks PRIVATE juce_headless)
add_executable(layout_checks layout_checks.cpp)
target_include_directories(layout_checks PRIVATE ../Source)
enable_testing()
add_test(NAME compressor_dsp COMMAND dsp_checks)
add_test(NAME editor_layout COMMAND layout_checks)
