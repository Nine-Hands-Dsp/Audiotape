#pragma once
#include <juce_graphics/juce_graphics.h>

// TOLANA - reperes du visuel (unites du plugin, image de fond 3200 x 2000 px = 1600 x 1000 unites).
// Valeurs reprises de tools/layout.json (tools/make_art.py).
namespace layout
{
    constexpr float frameW = 1600.0f, frameH = 1000.0f;
    const juce::Point<float> reelL { 410.0f, 290.0f }, reelR { 1190.0f, 290.0f };
    constexpr float reelRadius = 228.0f, packL = 0.8f, packR = 0.53f;
    const juce::Point<float> vu[2] { { 652.0f, 706.0f }, { 948.0f, 706.0f } };
    constexpr float vuW = 262.0f, vuH = 150.0f, vuFaceW = 236.0f, vuFaceH = 122.0f;
    const juce::Rectangle<float> vuRect { 521.0f, 631.0f, 558.0f, 150.0f };
    const juce::Point<float> sel { 300.0f, 706.0f }; constexpr float selR = 46.0f;
    struct Btn { float x, y; const char* name; };
    const Btn btn[3] { { 1206.0f, 714.0f, "PLAY" }, { 1310.0f, 714.0f, "NR" }, { 1414.0f, 714.0f, "LINK" } };
    constexpr float btnW = 74.0f, btnH = 50.0f, ledDy = -46.0f, ledR = 6.5f;
    struct Knob { float x, y; const char* name; };
    constexpr float knobR = 38.0f;
    const Knob knobs[10] { { 150.000f, 896.0f, "INPUT" }, { 294.444f, 896.0f, "BIAS" }, { 438.889f, 896.0f, "BUMP" }, { 583.333f, 896.0f, "TONE" }, { 727.778f, 896.0f, "WOW" }, { 872.222f, 896.0f, "FLUTTER" }, { 1016.667f, 896.0f, "HISS" }, { 1161.111f, 896.0f, "AGE" }, { 1305.556f, 896.0f, "MIX" }, { 1450.000f, 896.0f, "OUTPUT" } };
    struct Group { const char* name; int from, to; };
    const Group groups[4] { { "RECORD", 0, 3 }, { "TRANSPORT", 4, 5 }, { "TAPE", 6, 7 }, { "OUTPUT", 8, 9 } };
    const juce::Rectangle<float> pill { 600.0f, 22.0f, 400.0f, 38.0f };
    const juce::Point<float> name { 800.0f, 268.0f }, logo { 800.0f, 352.0f };
    constexpr float logoW = 150.0f, presetFont = 21.0f, groupY = 836.0f;
}
