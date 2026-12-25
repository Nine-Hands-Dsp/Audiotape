#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "Layout.h"
#include "NHKnob.h"
#include "NineHandsMenu.h"
#include "NineHandsWindow.h"

//==============================================================================
// Bobine animee : flasque arriere + galette (fixes, symetriques), flasque avant (seul calque qui tourne),
// reflets de la couronne / du moyeu (fixes). Image composee par le timer (anti-gel v2), paint ne fait que la dessiner.
class TolanaReel : public juce::Component, private juce::Timer
{
public:
    TolanaReel (juce::Image staticLayer, juce::Image frontLayer, juce::Image fixedLayer, float direction);
    void setAngularSpeed (float radPerSec) { omega = radPerSec; }
    void setAngle (float a) { angle = a; dirty = true; }
    void addAngle (float d) { angle += d; }
    void resized() override { settle = frame.isValid() ? 3 : 1; }
    void paint (juce::Graphics& g) override { if (frame.isValid()) g.drawImage (frame, getLocalBounds().toFloat()); }
    bool hitTest (int, int) override { return false; }      // clics transmis a la facade
    void renderNow();
private:
    void timerCallback() override;
    void rebuild();
    juce::Image src[3], fit[3], frame;
    float scale = 1.0f, angle = 0.0f, omega = 0.0f, drawn = 1.0e9f, dir = 1.0f;
    int settle = 0, scaleTick = 0;
    bool dirty = true;
    double lastMs = 0.0;
};

//==============================================================================
// TOLANA (NINE HANDS | DSP) : facade de magnetophone a bobines, fond 3200 x 2000 px (repere 1600 x 1000, Layout.h).
// L'editeur dessine par-dessus le fond : serigraphie vectorielle (Poppins), cadrans et aiguilles des VU-metres,
// lampes (dosees par Glow), touches PLAY / NR / LINK, pastille presets / ligne d'etat, logo ; composants : potards
// nh::Knob, selecteur de format, bobines animees.
//==============================================================================
class TolanaEditor : public juce::AudioProcessorEditor,
                     private juce::Timer
{
public:
    explicit TolanaEditor (TolanaProcessor&);
    ~TolanaEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void parentHierarchyChanged() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

    static constexpr float baseW = layout::frameW, baseH = layout::frameH;
    static constexpr int numSizes = 3;
    static int sizeHeight (int idx);
    void setWindowHeight (int h);
    // outil de rendu (captures)
    void forceRenderScale (float sc);
    void settleForCapture();
    void setGlowPercent (int pc);
    void flash (const juce::String& text, double seconds = 2.5);
    juce::PopupMenu buildContextMenu (int learnIdx = -1);

private:
    void timerCallback() override;
    void visibilityChanged() override;
    void useSoftwareRenderer();
    float physicalScale() const;
    void askRepaint (juce::Rectangle<float> unitsRect);
    void rebuildCaches (float sc = 0.0f);
    float k() const { return (float) getHeight() / baseH; }
    juce::Point<float> toUnits (juce::Point<float> p) const { return p / k(); }

    enum class Hit { none, btnPlay, btnNr, btnLink, selLabel, presetPrev, presetName, presetNext };
    Hit hitAt (juce::Point<float> u, int* labelIdx = nullptr) const;

    void setParam (const juce::String& id, float plain);
    void toggle (const char* id);
    juce::String presetLine() const;
    void stepPreset (int delta);
    void showPresetMenu();
    void showContextMenu (int learnIdx = -1);
    void buildPrint();

    void drawVu (juce::Graphics&);
    void drawButtons (juce::Graphics&);
    void drawPrint (juce::Graphics&);
    void drawBar (juce::Graphics&);

    TolanaProcessor& proc;
    NineHandsMenu::MenuLnf menuLnf;
    NineHandsWindow::HostLock hostLock;
    NineHandsWindow::SizeKeeper sizeKeeper;
    NineHandsPresets::Menus userPresets { proc.presets, *this, [this] (const juce::String& s) { flash (s); lastPresetCounter = proc.presetCounter.load(); } };
    juce::Typeface::Ptr mediumFace, boldFace, regularFace;
    std::unique_ptr<juce::Drawable> logo;
    juce::Path printInk, printDim, printLine, printTick, vuBlack, vuRed, selTicks;
    juce::Path selLabels[tolana::numFormats];
    juce::Rectangle<float> selHit[tolana::numFormats];

    juce::Image background, bgScaled, vuLamp, vuGlass, btnUp, btnDown, ledOn, ledHalo;
    std::unique_ptr<nh::Knob> knobs[10], selector;
    std::unique_ptr<TolanaReel> reelL, reelR;
    int cacheW = 0, cacheH = 0;
    float cacheScale = 0.0f, forcedScale = 0.0f;
    int resizeSettle = 0;
    void* lastPeer = nullptr;
    uint32_t lastAudioBlocks = 0;
    double audioSeenMs = 0.0;
    double lastPaintMs = 0.0, repaintAskedMs = 0.0, lastScaleCheckMs = 0.0, lastRendererCheckMs = 0.0, lastGlowCheckMs = 0.0;

    // etat affiche
    float glow = 1.0f, lamp = 1.0f, needle[2] { 0.0f, 0.0f }, needleV[2] { 0.0f, 0.0f };
    float led[3] { 0, 0, 0 }, selLit = 1.0f, reelSpeed = 0.0f;
    int pressed = -1;
    // scratch : bobine tenue a la souris (0 = gauche, 1 = droite, -1 = aucune)
    int grabbed = -1;
    float grabAngle = 0.0f, grabAccum = 0.0f, handSpeed = 0.0f;
    double grabLastMs = 0.0;
    int reelAt (juce::Point<float> u) const;
    Hit hover = Hit::none;

    juce::String statusText, presetText;
    double statusUntil = 0.0;
    float statusAlpha = 0.0f;
    float lastVals[TolanaProcessor::numControls] {};
    int lastPresetCounter = 0;
    float dNeedle[2] { -9, -9 }, dLamp = -1, dLed[3] { -1, -1, -1 }, dStatus = -1, dSel = -1;
    int dFormat = -1, dPressed = -2;
    Hit dHover = Hit::none;
    juce::String dStatusText, dPresetText;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TolanaEditor)
};
