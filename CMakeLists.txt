cmake_minimum_required(VERSION 3.22)

# Apple Silicon only (both Macs are M-series); runs on macOS 12 and newer
set(CMAKE_OSX_ARCHITECTURES "arm64" CACHE STRING "")
set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "")

project(TransformerGate VERSION 0.1.1)

add_subdirectory(JUCE)

juce_add_plugin(TransformerGate
    COMPANY_NAME "Matt Englund"
    BUNDLE_ID com.mattenglund.transformergate
    PLUGIN_MANUFACTURER_CODE Mtng
    PLUGIN_CODE Tfgt
    FORMATS AU VST3 Standalone
    PRODUCT_NAME "Transformer Gate"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    AU_MAIN_TYPE kAudioUnitType_Effect
    VST3_CATEGORIES Fx Filter
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_generate_juce_header(TransformerGate)

target_sources(TransformerGate PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_features(TransformerGate PRIVATE cxx_std_17)

target_compile_definitions(TransformerGate PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(TransformerGate
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Offline stress test + CPU benchmark (not shipped): cmake --build build --target StressTest
juce_add_console_app(StressTest PRODUCT_NAME "StressTest")
juce_generate_juce_header(StressTest)
target_sources(StressTest PRIVATE
    Tests/StressTest.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)
target_compile_features(StressTest PRIVATE cxx_std_17)
target_compile_definitions(StressTest PRIVATE
    JucePlugin_Name="Transformer Gate"
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0)
target_link_libraries(StressTest
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags)
