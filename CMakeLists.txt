cmake_minimum_required(VERSION 3.22)
project(PulseForge VERSION 0.1.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.6 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(PulseForge
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    COMPANY_NAME "PulseForge"
    PLUGIN_MANUFACTURER_CODE Pfrg
    PLUGIN_CODE Pfg1
    FORMATS VST3 Standalone
    VST3_CATEGORIES Instrument Synth
    PRODUCT_NAME "PulseForge"
    COPY_PLUGIN_AFTER_BUILD FALSE)   # set TRUE to auto-copy into your VST3 folder (needs admin on Windows)

target_sources(PulseForge PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_compile_definitions(PulseForge PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(PulseForge PRIVATE juce::juce_audio_utils juce::juce_audio_processors juce::juce_gui_basics
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# JUCE-free engine test (no plugin needed): cmake --build build --target pf_engine_test
add_executable(pf_engine_test Tests/engine_test.cpp)
