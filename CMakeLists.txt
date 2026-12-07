cmake_minimum_required(VERSION 3.22)

project(AuroraEQ VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# --- JUCE -------------------------------------------------------------------
# Si ya tenés JUCE descargado, pasá -DJUCE_DIR=/ruta/a/JUCE.
# Si no, CMake lo descarga automáticamente desde GitHub.
if(DEFINED JUCE_DIR)
    add_subdirectory(${JUCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.9
        GIT_SHALLOW    ON)
    FetchContent_MakeAvailable(JUCE)
endif()

set(AURORA_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND AURORA_FORMATS AU)
endif()

juce_add_plugin(AuroraEQ
    COMPANY_NAME                "MiEstudio"
    PLUGIN_MANUFACTURER_CODE    Mies
    PLUGIN_CODE                 Aueq
    FORMATS                     ${AURORA_FORMATS}
    PRODUCT_NAME                "Aurora EQ"
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES             Fx EQ
    AU_MAIN_TYPE                kAudioUnitType_Effect
    COPY_PLUGIN_AFTER_BUILD     FALSE)

target_sources(AuroraEQ PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/EQGraph.cpp)

target_include_directories(AuroraEQ PRIVATE Source)

target_compile_definitions(AuroraEQ PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(AuroraEQ
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
