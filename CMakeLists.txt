cmake_minimum_required(VERSION 3.22)
project(NeonForge VERSION 1.2.0)

# Windows: Laufzeitbibliothek einbauen, damit niemand das Visual-C++-Paket braucht
if(NOT DEFINED CMAKE_MSVC_RUNTIME_LIBRARY)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE liegt als Unterordner im Projekt (git clone https://github.com/juce-framework/JUCE.git)
add_subdirectory(JUCE)

# Auf dem Mac zusaetzlich als Audio Unit (Logic Pro)
set(NEONFORGE_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND NEONFORGE_FORMATS AU)
    # Das Plugin wird erst nach dem Bauen signiert; vorher soll JUCE es nicht laden (macOS fragt sonst nach und der Build haengt)
    set(NEONFORGE_VST3_OPTIONS VST3_AUTO_MANIFEST FALSE)
endif()

juce_add_plugin(NeonForge
    COMPANY_NAME "NeonForge Audio"
    BUNDLE_ID com.neonforge.synth
    PRODUCT_NAME "NeonForge"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Nfrg
    PLUGIN_CODE Nfg1
    VST3_CATEGORIES Instrument Synth
    ${NEONFORGE_VST3_OPTIONS}
    FORMATS ${NEONFORGE_FORMATS})

target_sources(NeonForge PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_include_directories(NeonForge PRIVATE Source)

target_compile_definitions(NeonForge PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(NeonForge
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# --- optional offline render test (cmake -DNEONFORGE_TESTS=ON)
option(NEONFORGE_TESTS "Build offline render test" OFF)
if(NEONFORGE_TESTS)
    juce_add_console_app(NeonForgeExtraTest PRODUCT_NAME "NeonForgeExtraTest")
    target_sources(NeonForgeExtraTest PRIVATE Tests/ExtraTest.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
    target_include_directories(NeonForgeExtraTest PRIVATE Source)
    target_compile_definitions(NeonForgeExtraTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(NeonForgeExtraTest PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)

    juce_add_console_app(NeonForgeBehaviourTest PRODUCT_NAME "NeonForgeBehaviourTest")
    target_sources(NeonForgeBehaviourTest PRIVATE Tests/BehaviourTest.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
    target_include_directories(NeonForgeBehaviourTest PRIVATE Source)
    target_compile_definitions(NeonForgeBehaviourTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_PLUGINHOST_VST3=1)
    target_link_libraries(NeonForgeBehaviourTest PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)

    juce_add_console_app(NeonForgeSoundAudit PRODUCT_NAME "NeonForgeSoundAudit")
    target_sources(NeonForgeSoundAudit PRIVATE Tests/SoundAudit.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
    target_include_directories(NeonForgeSoundAudit PRIVATE Source)
    target_compile_definitions(NeonForgeSoundAudit PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(NeonForgeSoundAudit PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
endif()
