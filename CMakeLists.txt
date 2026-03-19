cmake_minimum_required(VERSION 3.22)
project(WavCultAutoTune VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Use JUCE as a git submodule (in JUCE/ folder), or fall back to ../JUCE for local dev
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt)
    add_subdirectory(JUCE)
else()
    add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../JUCE ${CMAKE_CURRENT_BINARY_DIR}/JUCE)
endif()

juce_add_plugin(WavCultAutoTune
    COMPANY_NAME "WavCult"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    PLUGIN_MANUFACTURER_CODE Wvcl
    PLUGIN_CODE Wcat
    FORMATS VST3 AU Standalone
    PRODUCT_NAME "WavCult AutoTune"
)

target_sources(WavCultAutoTune PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/DSP/PitchDetector.cpp
    Source/DSP/PitchShifter.cpp
    Source/DSP/AutoTuneEngine.cpp
)

juce_add_binary_data(WavCultAutoTuneData SOURCES
    Source/Resources/wavcult_logo.png
)

juce_generate_juce_header(WavCultAutoTune)

target_include_directories(WavCultAutoTune PRIVATE Source)

target_compile_definitions(WavCultAutoTune PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(WavCultAutoTune
    PRIVATE
        WavCultAutoTuneData
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
