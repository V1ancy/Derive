cmake_minimum_required(VERSION 3.22)
project(Derive VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
set(DERIVE_JUCE_TAG "8.0.4" CACHE STRING "JUCE version")
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG ${DERIVE_JUCE_TAG}
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

set(FORMATS VST3)
if(APPLE)
    list(APPEND FORMATS AU)
endif()

juce_add_plugin(Derive
    COMPANY_NAME "Dietcoke audio"
    BUNDLE_ID "com.dietcokeaudio.derive"
    PRODUCT_NAME "Derive"
    PLUGIN_MANUFACTURER_CODE Dcka
    PLUGIN_CODE Derv
    FORMATS ${FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES "Fx|Spatial|Mastering")

juce_add_binary_data(DeriveFonts SOURCES
    Resources/fonts/Inter-Light.otf
    Resources/fonts/Inter-Regular.otf
    Resources/fonts/Inter-Medium.otf
    Resources/fonts/Inter-SemiBold.otf)

target_sources(Derive PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(Derive PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

if(MSVC)
    target_compile_options(Derive PRIVATE /utf-8)
endif()

target_link_libraries(Derive
    PRIVATE DeriveFonts juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

option(DERIVE_TESTS "Build offline test tools" OFF)
if(DERIVE_TESTS)
    juce_add_console_app(DeriveSnapshot PRODUCT_NAME "DeriveSnapshot")
    target_sources(DeriveSnapshot PRIVATE tests/snapshot.cpp)
    target_compile_definitions(DeriveSnapshot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(DeriveSnapshot PRIVATE Derive DeriveFonts juce::juce_audio_utils)
endif()
