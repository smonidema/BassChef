cmake_minimum_required(VERSION 3.22)
project(BassChef VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(BASSCHEF_STANDALONE "Also build a standalone app (needs audio device libs)" ON)

# ---------------------------------------------------------------------------
# JUCE: use a local checkout if JUCE_DIR is given, otherwise download it.
# ---------------------------------------------------------------------------
set(JUCE_DIR "" CACHE PATH "Path to a local JUCE checkout (optional)")
if(JUCE_DIR)
    add_subdirectory(${JUCE_DIR} juce)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

set(BASSCHEF_FORMATS VST3)
if(BASSCHEF_STANDALONE)
    list(APPEND BASSCHEF_FORMATS Standalone)
endif()

juce_add_plugin(BassChef
    COMPANY_NAME "BassChef Audio"
    PLUGIN_MANUFACTURER_CODE Bchf
    PLUGIN_CODE Bch1
    FORMATS ${BASSCHEF_FORMATS}
    PRODUCT_NAME "Bass Chef"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx EQ)

juce_add_binary_data(BassChefAssets
    SOURCES
        assets/idle.png
        assets/walk.png
        assets/stir.png
        assets/run.png
        assets/jump.png)
set_target_properties(BassChefAssets PROPERTIES POSITION_INDEPENDENT_CODE TRUE)

target_sources(BassChef PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/ChefView.cpp)

target_compile_definitions(BassChef PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

set(BASSCHEF_JUCE_MODULES juce::juce_audio_processors juce::juce_dsp juce::juce_gui_basics)
if(BASSCHEF_STANDALONE)
    list(APPEND BASSCHEF_JUCE_MODULES juce::juce_audio_utils)
endif()

target_link_libraries(BassChef
    PRIVATE
        BassChefAssets
        ${BASSCHEF_JUCE_MODULES}
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
