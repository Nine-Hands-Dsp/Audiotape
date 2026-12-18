#!/bin/sh
# TOLANA (NINE HANDS | DSP) - compilation locale du VST3 sous macOS (Xcode + CMake 3.22+ + Git)
# JUCE 8.0.15 est telecharge automatiquement ; pour un JUCE local : ./compiler_macos.sh /chemin/vers/JUCE
set -e
cd "$(dirname "$0")"
OPT=""; [ -n "$1" ] && OPT="-DJUCE_DIR=$1"
cmake -B build -G Xcode $OPT
cmake --build build --config Release --parallel -- -quiet
codesign --force --deep --sign - "build/Tolana_artefacts/Release/VST3/Tolana.vst3"
echo "OK : build/Tolana_artefacts/Release/VST3/Tolana.vst3 -> copier dans ~/Library/Audio/Plug-Ins/VST3/"
