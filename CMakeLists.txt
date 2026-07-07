cmake_minimum_required(VERSION 3.22)
project(SideKick VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(COPY_PLUGIN_AFTER_BUILD "Copy plugin to system VST3 folder after build" ON)

# Fetch JUCE automatically so no manual SDK setup is needed
include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(SideKick
    COMPANY_NAME "MariusAudio"
    PLUGIN_MANUFACTURER_CODE Mrau
    PLUGIN_CODE Sdkk
    FORMATS VST3
    PRODUCT_NAME "SideKick"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD ${COPY_PLUGIN_AFTER_BUILD}   # auto-installs to the system VST3 folder
    VST3_CATEGORIES Dynamics
)

target_sources(SideKick PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
)

target_compile_definitions(SideKick PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(SideKick PRIVATE
    juce::juce_audio_utils
    juce::juce_dsp
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags
)
