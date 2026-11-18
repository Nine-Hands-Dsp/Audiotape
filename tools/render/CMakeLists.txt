# Outil hors plugin : compile le processeur + la fenetre de TOLANA sous Linux et exporte des captures PNG (apercu, notice)
#   cmake -B build-render -S tools/render -DJUCE_DIR=/chemin/vers/JUCE && cmake --build build-render -j4
#   build-render/TolanaRender_artefacts/TolanaRender <dossier de sortie>
cmake_minimum_required(VERSION 3.22)
project(TolanaRender VERSION 1.0.0)
set(CMAKE_CXX_STANDARD 17)
add_subdirectory(${JUCE_DIR} JUCE)
set(W ${CMAKE_CURRENT_SOURCE_DIR}/../..)
set(A background.png reel_L_static.png reel_R_static.png reel_front_rot.png reel_fix.png vu_lamp.png vu_glass.png
      btn_up.png btn_down.png led_on.png led_halo.png knob_cap.png knob_marker.png knob_highlight.png knob_shadow.png
      Poppins-Regular.ttf Poppins-Medium.ttf Poppins-Bold.ttf NineHandsLogo.svg)
list(TRANSFORM A PREPEND ${W}/)
juce_add_binary_data(TolanaAssets SOURCES ${A})
juce_add_console_app(TolanaRender PRODUCT_NAME "TolanaRender")
target_sources(TolanaRender PRIVATE main.cpp ${W}/PluginProcessor.cpp ${W}/PluginEditor.cpp ${W}/WindowMinSize.cpp)
target_include_directories(TolanaRender PRIVATE ${W})
target_compile_definitions(TolanaRender PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_ALSA=0 JUCE_JACK=0
  JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0 JUCE_USE_XSHM=0 JucePlugin_Name="Tolana" JucePlugin_Build_VST3=0
  JucePlugin_VersionString="1.0.0" JUCE_STANDALONE_APPLICATION=1 JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(TolanaRender PRIVATE TolanaAssets juce::juce_audio_utils juce::juce_recommended_config_flags)
