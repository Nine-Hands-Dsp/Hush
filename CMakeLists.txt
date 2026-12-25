cmake_minimum_required(VERSION 3.22)

project(Hush VERSION 1.3.1)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "macOS minimum")
if(APPLE)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "binaire universel")
endif()
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

option(HUSH_COPY_PLUGIN "Copier le .vst3 dans le dossier VST3 du systeme apres la compilation" OFF)
option(HUSH_TOOLS "Compiler aussi les outils de test (rendu de l'interface, test du DSP)" OFF)

# JUCE 8.0.15 :
#  1) dossier indique avec -DJUCE_DIR=...            (copie locale)
#  2) dossier JUCE/ place a cote de ce fichier       (copie locale)
#  3) sinon telechargement de l'archive .zip de la version 8.0.15 (sans git)
if(NOT DEFINED JUCE_DIR AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    set(JUCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/JUCE")
endif()
if(DEFINED JUCE_DIR AND EXISTS "${JUCE_DIR}/CMakeLists.txt")
    message(STATUS "Hush : JUCE local -> ${JUCE_DIR}")
    add_subdirectory("${JUCE_DIR}" JUCE)
else()
    include(FetchContent)
    message(STATUS "Hush : telechargement de JUCE 8.0.15 (archive zip)")
    FetchContent_Declare(JUCE
        URL https://github.com/juce-framework/JUCE/archive/refs/tags/8.0.15.zip
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(Hush
    VERSION ${PROJECT_VERSION}
    COMPANY_NAME "Nine Hands DSP"
    PLUGIN_MANUFACTURER_CODE Nhds
    PLUGIN_CODE Hush
    FORMATS VST3
    PRODUCT_NAME "Hush"
    BUNDLE_ID "com.ninehandsdsp.hush"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES "Fx" "Restoration"
    COPY_PLUGIN_AFTER_BUILD ${HUSH_COPY_PLUGIN})

juce_add_binary_data(HushData SOURCES
    assets/background.png
    assets/switch_strip.png
    assets/led_on.png
    assets/led_glow.png
    assets/learn_glow.png
    assets/learn_on.png
    assets/knob_couronne.png
    assets/knob_centre.png
    assets/knob_reflet.png
    assets/knob_indicateur.png
    assets/logo/HushLogoWhite.svg
    assets/logo/NineHandsLogoWhite.svg
    assets/fonts/Arial.ttf
    assets/fonts/Poppins-Regular.ttf
    assets/fonts/Poppins-Medium.ttf
    assets/fonts/Poppins-Bold.ttf)

target_sources(Hush PRIVATE
    PluginProcessor.cpp
    PluginEditor.cpp)

# taille minimale imposee a la fenetre du DAW elle-meme
if(APPLE)
    target_sources(Hush PRIVATE WindowMinSize.mm)
    target_link_libraries(Hush PRIVATE "-framework Cocoa")
else()
    target_sources(Hush PRIVATE WindowMinSize.cpp)
endif()

target_compile_definitions(Hush PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(Hush
    PRIVATE
        HushData
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(WIN32)
    target_link_libraries(Hush PRIVATE comctl32 user32)
endif()

if(HUSH_TOOLS)
    add_subdirectory(tools)
endif()
