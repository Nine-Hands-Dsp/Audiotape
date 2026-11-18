cmake_minimum_required(VERSION 3.22)

# macOS : un seul binaire universel (Apple Silicon + Intel)
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")

project(Tolana VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Compilation locale avec un JUCE deja present :  cmake -B build -DJUCE_DIR=/chemin/vers/JUCE
if(DEFINED JUCE_DIR)
  add_subdirectory(${JUCE_DIR} juce)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.15
    GIT_SHALLOW    ON)
  FetchContent_MakeAvailable(JUCE)
endif()

# visuel (tools/make_art.py), calques, police Poppins et logo integres au plugin (rien a installer a cote)
set(TOLANA_ASSETS
  background.png
  reel_L_static.png reel_R_static.png reel_front_rot.png reel_fix.png
  vu_lamp.png vu_glass.png btn_up.png btn_down.png led_on.png led_halo.png
  knob_cap.png knob_marker.png knob_highlight.png knob_shadow.png
  Poppins-Regular.ttf Poppins-Medium.ttf Poppins-Bold.ttf
  NineHandsLogo.svg)
juce_add_binary_data(TolanaAssets SOURCES ${TOLANA_ASSETS})
set_target_properties(TolanaAssets PROPERTIES POSITION_INDEPENDENT_CODE TRUE)

juce_add_plugin(Tolana
  COMPANY_NAME               "NINE HANDS | DSP"
  PLUGIN_MANUFACTURER_CODE   Wiga
  PLUGIN_CODE                Tlna
  FORMATS                    VST3
  VST3_CATEGORIES            Fx Distortion
  BUNDLE_ID                  com.ninehands.tolana
  IS_SYNTH                   FALSE
  NEEDS_MIDI_INPUT           TRUE
  NEEDS_MIDI_OUTPUT          FALSE
  IS_MIDI_EFFECT             FALSE
  EDITOR_WANTS_KEYBOARD_FOCUS FALSE
  PRODUCT_NAME               "Tolana"
  COPY_PLUGIN_AFTER_BUILD    FALSE)

target_sources(Tolana PRIVATE
  PluginProcessor.cpp
  PluginEditor.cpp)

# verrou de taille de la fenetre du DAW (jamais sous 60 %, jamais au-dela de 150 %)
if(APPLE)
  target_sources(Tolana PRIVATE WindowMinSize.mm)
  target_link_libraries(Tolana PRIVATE "-framework Cocoa")
else()
  target_sources(Tolana PRIVATE WindowMinSize.cpp)
endif()
if(WIN32)
  target_link_libraries(Tolana PRIVATE comctl32 user32)
endif()
if(MSVC)
  target_compile_options(Tolana PRIVATE /utf-8)
endif()

target_compile_definitions(Tolana PUBLIC
  JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=0
  JUCE_VST3_CAN_REPLACE_VST2=0
  JUCE_DISPLAY_SPLASH_SCREEN=0
  JUCE_REPORT_APP_USAGE=0)

target_link_libraries(Tolana
  PRIVATE
    TolanaAssets
    juce::juce_audio_utils
  PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)
