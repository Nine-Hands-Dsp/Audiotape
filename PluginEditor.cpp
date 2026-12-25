#include "PluginEditor.h"
#include "BinaryData.h"
#include "WigaWindowSize.h"
#include "NineHandsGlow.h"

using namespace juce;

namespace
{
    const Colour ink (0xffe8e6e2), dim (0xff8d96a4), lineCol (0xff464a52), tickCol (0xffa0a2a8), selCol (0xffbec0c6);
    const Colour amber (0xffffc46e), vuBlackCol (0xff221e1a), vuRedCol (0xffb8261e);
    const Colour barFill (0xff09090b), barEdge (0xff3a3e46), barInk (0xffeef0f4);
    const Colour menuAccent (0xffffb347);          // ambre des lampes de Tolana
    constexpr float arrowW = 34.0f;
    constexpr float reelCm = 13.3f;                // rayon d'une bobine NAB 10,5 pouces

    float vuAngleDeg (float db)                    // echelle VU lineaire en tension : -20 a +3, 0 VU a 68 % de la course
    {
        const float v = std::pow (10.0f, jlimit (-26.0f, 5.0f, db) / 20.0f);
        return -47.0f + 94.0f * (v - 0.1f) / (1.4125f - 0.1f);
    }
}

static Image png (const void* d, int n) { return ImageCache::getFromMemory (d, n); }

//==============================================================================
TolanaReel::TolanaReel (Image s, Image f, Image x, float direction) : dir (direction)
{
    src[0] = s; src[1] = f; src[2] = x;
    setInterceptsMouseClicks (false, false);
    startTimerHz (30);
}

void TolanaReel::rebuild()
{
    scale = jmax (1.0f, Component::getApproximateScaleFactorForComponent (this));
    const int px = roundToInt ((float) getWidth() * scale);
    if (px <= 0) return;
    for (int i = 0; i < 3; ++i)
    {
        fit[i] = Image (Image::ARGB, px, px, true);
        Graphics g (fit[i]);
        g.setImageResamplingQuality (Graphics::highResamplingQuality);
        g.drawImage (src[i], Rectangle<float> (0.0f, 0.0f, (float) px, (float) px));
    }
    frame = Image (Image::ARGB, px, px, true);
    dirty = true;
}

void TolanaReel::renderNow()
{
    if (! frame.isValid() || ! fit[1].isValid()) return;
    frame.clear (frame.getBounds());
    Graphics g (frame);
    g.setImageResamplingQuality (Graphics::highResamplingQuality);
    const float c = (float) frame.getWidth() * 0.5f;
    g.drawImageAt (fit[0], 0, 0);
    g.drawImageTransformed (fit[1], AffineTransform::rotation (angle, c, c));
    g.drawImageAt (fit[2], 0, 0);
    drawn = angle; dirty = false;
}

void TolanaReel::timerCallback()
{
    const double now = Time::getMillisecondCounterHiRes();
    const float dt = lastMs > 0.0 ? (float) jlimit (0.0, 0.1, (now - lastMs) * 0.001) : 0.0f;
    lastMs = now;
    if (++scaleTick >= 8)
    {
        scaleTick = 0;
        const float s = jmax (1.0f, Component::getApproximateScaleFactorForComponent (this));
        if (std::abs (s - scale) > 0.01f && settle == 0) settle = 1;
    }
    if (settle > 0 && --settle == 0) rebuild();
    angle += omega * dir * dt;
    const float period = MathConstants<float>::twoPi;                    // un tour complet : aucun saut d'image
    if (std::abs (angle) > period) { const float w = std::fmod (angle, period); drawn += w - angle; angle = w; }
    if (dirty || std::abs (angle - drawn) > 1.0e-4f) { renderNow(); repaint(); }
}

//==============================================================================
TolanaEditor::TolanaEditor (TolanaProcessor& p)
    : AudioProcessorEditor (p), proc (p)
{
    background = png (BinaryData::background_png, BinaryData::background_pngSize);
    vuLamp     = png (BinaryData::vu_lamp_png, BinaryData::vu_lamp_pngSize);
    vuGlass    = png (BinaryData::vu_glass_png, BinaryData::vu_glass_pngSize);
    btnUp      = png (BinaryData::btn_up_png, BinaryData::btn_up_pngSize);
    btnDown    = png (BinaryData::btn_down_png, BinaryData::btn_down_pngSize);
    ledOn      = png (BinaryData::led_on_png, BinaryData::led_on_pngSize);
    ledHalo    = png (BinaryData::led_halo_png, BinaryData::led_halo_pngSize);
    mediumFace  = Typeface::createSystemTypefaceFor (BinaryData::PoppinsMedium_ttf, BinaryData::PoppinsMedium_ttfSize);
    boldFace    = Typeface::createSystemTypefaceFor (BinaryData::PoppinsBold_ttf, BinaryData::PoppinsBold_ttfSize);
    regularFace = Typeface::createSystemTypefaceFor (BinaryData::PoppinsRegular_ttf, BinaryData::PoppinsRegular_ttfSize);
    menuLnf.f = { regularFace, mediumFace, boldFace };
    if (auto xml = XmlDocument::parse (String::fromUTF8 (BinaryData::NineHandsLogo_svg, BinaryData::NineHandsLogo_svgSize)))
        logo = Drawable::createFromSVG (*xml);
    glow = (float) NineHandsGlow::percent (JucePlugin_Name) / 100.0f;
    buildPrint();

    // bobines
    reelL = std::make_unique<TolanaReel> (png (BinaryData::reel_L_static_png, BinaryData::reel_L_static_pngSize),
                                          png (BinaryData::reel_front_rot_png, BinaryData::reel_front_rot_pngSize),
                                          png (BinaryData::reel_fix_png, BinaryData::reel_fix_pngSize), -1.0f);
    reelR = std::make_unique<TolanaReel> (png (BinaryData::reel_R_static_png, BinaryData::reel_R_static_pngSize),
                                          png (BinaryData::reel_front_rot_png, BinaryData::reel_front_rot_pngSize),
                                          png (BinaryData::reel_fix_png, BinaryData::reel_fix_pngSize), -1.0f);
    reelL->setAngle (0.30f); reelR->setAngle (1.24f);
    addAndMakeVisible (*reelL); addAndMakeVisible (*reelR);

    // potards (nh::Knob : calques du potard noir du kit, lumiere en haut a gauche a 45 deg)
    nh::Knob::Layers kl;
    kl.shadow    = png (BinaryData::knob_shadow_png, BinaryData::knob_shadow_pngSize);
    kl.cap       = png (BinaryData::knob_cap_png, BinaryData::knob_cap_pngSize);
    kl.marker    = png (BinaryData::knob_marker_png, BinaryData::knob_marker_pngSize);
    kl.highlight = png (BinaryData::knob_highlight_png, BinaryData::knob_highlight_pngSize);
    nh::Knob::Style ks;
    ks.blurMax = 0.0f;                       // pas d'effet de vitesse sur les potards de Tolana (demande de l'utilisateur)
    for (int i = 0; i < 10; ++i)
    {
        knobs[i] = std::make_unique<nh::Knob> (*proc.apvts.getParameter (TolanaProcessor::control (i).id), kl, ks);
        knobs[i]->onRightClick = [this, i] (const MouseEvent&) { showContextMenu (i); };
        addAndMakeVisible (*knobs[i]);
    }
    nh::Knob::Style ss;
    ss.startAngle = degreesToRadians (-105.0f); ss.endAngle = degreesToRadians (105.0f);
    ss.steps = tolana::numFormats; ss.dragPixels = 330.0f; ss.blurMax = 0.0f;   // ~50 px de glisser par cran, avec resistance
    selector = std::make_unique<nh::Knob> (*proc.apvts.getParameter ("format"), kl, ss);
    selector->onRightClick = [this] (const MouseEvent&) { showContextMenu (10); };
    addAndMakeVisible (*selector);

    // taille : 960 x 600 par defaut (« 60 % ») = taille minimale, proportions bloquees, jusqu'a 150 %
    const double aspect = (double) baseW / (double) baseH;
    const int h0 = sizeHeight (NineHandsWindow::openIndex (JucePlugin_Name, proc.uiSizeIdx.load(), numSizes));
    setResizable (true, true);
    setResizeLimits (roundToInt (tui::heightDefault * aspect), tui::heightDefault, roundToInt (tui::heightMax * aspect), tui::heightMax);
    getConstrainer()->setFixedAspectRatio (aspect);
    hostLock.setLimits (roundToInt (tui::heightDefault * aspect), tui::heightDefault, roundToInt (tui::heightMax * aspect), tui::heightMax);
    setOpaque (true);
    setSize (roundToInt (h0 * aspect), h0);
    rebuildCaches();

    for (int i = 0; i < TolanaProcessor::numControls; ++i) lastVals[i] = proc.rawValue (TolanaProcessor::control (i).id);
    lastPresetCounter = proc.presetCounter.load();
    const bool play = proc.isPlaying();
    lamp = play ? 1.0f : 0.0f; selLit = lamp;
    led[0] = lamp; led[1] = proc.rawValue ("nr") > 0.5f ? 1.0f : 0.0f; led[2] = proc.rawValue ("link") > 0.5f ? 1.0f : 0.0f;
    needle[0] = needle[1] = vuAngleDeg (-40.0f);
    presetText = presetLine();
    startTimerHz (30);
}

TolanaEditor::~TolanaEditor()
{
    proc.holdReel.store (false);
    PopupMenu::dismissAllActiveMenus();
    stopTimer();
}

//==============================================================================
// Anti-gel v2
void TolanaEditor::useSoftwareRenderer()
{
    auto* peer = getPeer();
    if (peer != lastPeer) { lastPeer = peer; repaint(); }
   #if JUCE_WINDOWS
    if (peer != nullptr)
    {
        int sw = peer->getAvailableRenderingEngines().indexOf ("Software Renderer");
        if (sw < 0) sw = 0;
        if (peer->getCurrentRenderingEngine() != sw) peer->setCurrentRenderingEngine (sw);
    }
   #endif
}

void TolanaEditor::parentHierarchyChanged() { useSoftwareRenderer(); hostLock.track (*this); }
void TolanaEditor::visibilityChanged()      { useSoftwareRenderer(); if (isShowing()) repaint(); }

float TolanaEditor::physicalScale() const
{
    if (forcedScale > 0.0f) return forcedScale;
    return jlimit (1.0f, 4.0f, (float) Component::getApproximateScaleFactorForComponent (this));
}

void TolanaEditor::forceRenderScale (float sc) { forcedScale = sc; rebuildCaches (sc); }

void TolanaEditor::askRepaint (Rectangle<float> u)
{
    if (repaintAskedMs <= 0.0) repaintAskedMs = Time::getMillisecondCounterHiRes();
    repaint (u.transformedBy (AffineTransform::scale (k())).getSmallestIntegerContainer().expanded (2));
}

void TolanaEditor::resized()
{
    const float s = k();
    auto place = [s] (Component& c, Point<float> centre, float sizeUnits)
    {
        c.setBounds (Rectangle<float> (sizeUnits * s, sizeUnits * s).withCentre (centre * s).getSmallestIntegerContainer());
    };
    for (int i = 0; i < 10; ++i) place (*knobs[i], { layout::knobs[i].x, layout::knobs[i].y }, layout::knobR * 2.5f);
    place (*selector, layout::sel, layout::selR * 2.5f);
    place (*reelL, layout::reelL, layout::reelRadius * 2.0f);
    place (*reelR, layout::reelR, layout::reelRadius * 2.0f);
    resizeSettle = 4;                    // jamais de setSize ici
}

int TolanaEditor::sizeHeight (int idx)
{
    const int h[numSizes] = { tui::heightDefault, tui::height75, tui::height100 };
    return h[jlimit (0, numSizes - 1, idx)];
}

void TolanaEditor::setWindowHeight (int h)
{
    h = jlimit (tui::heightDefault, tui::heightMax, h);
    setSize (roundToInt ((double) h * baseW / baseH), h);
    hostLock.enforce();
}

void TolanaEditor::rebuildCaches (float sc)
{
    if (sc <= 0.0f) sc = cacheScale > 0.0f ? cacheScale : physicalScale();
    const int w = getWidth(), h = getHeight();
    if (w <= 0 || h <= 0) return;
    if (w == cacheW && h == cacheH && std::abs (sc - cacheScale) < 0.01f && bgScaled.isValid()) return;
    cacheW = w; cacheH = h; cacheScale = sc;
    const int pw = roundToInt ((float) w * sc), ph = roundToInt ((float) h * sc);
    bgScaled = (pw >= background.getWidth()) ? background : background.rescaled (pw, ph, Graphics::highResamplingQuality);
    repaint();
}

void TolanaEditor::setGlowPercent (int pc)
{
    NineHandsGlow::setPercent (JucePlugin_Name, pc);
    glow = (float) jlimit (25, 100, pc) / 100.0f;
    repaint();
}

void TolanaEditor::settleForCapture()
{
    const bool play = proc.isPlaying();
    lamp = selLit = play ? 1.0f : 0.0f;
    led[0] = lamp; led[1] = proc.rawValue ("nr") > 0.5f ? 1.0f : 0.0f; led[2] = proc.rawValue ("link") > 0.5f ? 1.0f : 0.0f;
    for (int c = 0; c < 2; ++c)
    {
        const float lv = c == 0 ? proc.vuL.load() : proc.vuR.load();
        needle[c] = vuAngleDeg (play ? 20.0f * std::log10 (jmax (1.0e-6f, lv)) + 18.0f : -40.0f);
    }
    presetText = presetLine();
    statusAlpha = Time::getMillisecondCounterHiRes() < statusUntil ? 1.0f : 0.0f;
    for (auto& kn : knobs) kn->repaint();
    reelL->renderNow(); reelR->renderNow();
    repaint();
}

//==============================================================================
// Serigraphie vectorielle (unites du plugin), construite une fois
//==============================================================================
static Path textPath (const String& s, const Typeface::Ptr& face, float em, float track, float x, float y, bool centred = true)
{
    const Font font (FontOptions (face).withPointHeight (em));
    float total = 0.0f;
    for (int i = 0; i < s.length(); ++i)
        total += GlyphArrangement::getStringWidth (font, String::charToString (s[i])) + (i > 0 ? track : 0.0f);
    const float base = (font.getAscent() - font.getDescent()) * 0.5f;
    GlyphArrangement ga;
    float cx = centred ? -total * 0.5f : 0.0f;
    for (int i = 0; i < s.length(); ++i)
    {
        const String ch = String::charToString (s[i]);
        ga.addLineOfText (font, ch, cx, base);
        cx += GlyphArrangement::getStringWidth (font, ch) + track;
    }
    Path p; ga.createPath (p);
    p.applyTransform (AffineTransform::translation (x, y));
    return p;
}

static void addLine (Path& p, Point<float> a, Point<float> b, float w)
{
    Path seg; seg.startNewSubPath (a); seg.lineTo (b);
    Path st; PathStrokeType (w, PathStrokeType::curved, PathStrokeType::rounded).createStrokedPath (st, seg);
    p.addPath (st);
}

void TolanaEditor::buildPrint()
{
    // la taille en points de Poppins correspond a la hauteur « em » de l'apercu (PIL) : facteur 0.75 entre px et pt
    constexpr float em = 1.0f;
    auto T = [&] (Path& dst, const String& s, const Typeface::Ptr& f, float size, float track, float x, float y)
    { dst.addPath (textPath (s, f, size * em, track, x, y)); };

    // nom et sous-titre
    T (printInk, "TOLANA", boldFace, 50.0f, 9.0f, layout::name.x, layout::name.y);
    T (printDim, "STUDIO TAPE MACHINE", mediumFace, 12.5f, 3.4f, layout::name.x, layout::name.y + 40.0f);

    // potards : graduations + noms
    for (const auto& kn : layout::knobs)
    {
        for (int i = 0; i < 11; ++i)
        {
            const float a = degreesToRadians (-135.0f + 27.0f * i);
            const Point<float> d (std::sin (a), -std::cos (a));
            const bool major = i == 0 || i == 5 || i == 10;
            const Point<float> c (kn.x, kn.y);
            addLine (printTick, c + d * (layout::knobR + 9.0f), c + d * (layout::knobR + (major ? 15.0f : 13.0f)), major ? 1.6f : 1.1f);
        }
        T (printInk, kn.name, mediumFace, 14.5f, 1.2f, kn.x, kn.y + layout::knobR + 33.0f);
    }
    // groupes
    for (const auto& gr : layout::groups)
    {
        const float x0 = layout::knobs[gr.from].x - 50.0f, x1 = layout::knobs[gr.to].x + 50.0f, xc = (x0 + x1) * 0.5f, yy = layout::groupY;
        const auto t = textPath (gr.name, boldFace, 11.5f, 2.4f, xc, yy);
        printDim.addPath (t);
        const float tw = t.getBounds().getWidth();
        addLine (printLine, { x0, yy }, { xc - tw * 0.5f - 10.0f, yy }, 1.0f);
        addLine (printLine, { xc + tw * 0.5f + 10.0f, yy }, { x1, yy }, 1.0f);
        addLine (printLine, { x0, yy }, { x0, yy + 6.0f }, 1.0f);
        addLine (printLine, { x1, yy }, { x1, yy + 6.0f }, 1.0f);
    }
    // selecteur de format
    for (int i = 0; i < tolana::numFormats; ++i)
    {
        const float a = degreesToRadians (-105.0f + 35.0f * i);
        const Point<float> d (std::sin (a), -std::cos (a));
        addLine (selTicks, layout::sel + d * (layout::selR + 9.0f), layout::sel + d * (layout::selR + 15.0f), 1.6f);
        const float rl = layout::selR + 36.0f;
        const float lx = layout::sel.x + rl * d.x * (std::abs (d.x) > 0.5f ? 1.18f : 1.0f), ly = layout::sel.y + rl * d.y;
        selLabels[i] = textPath (String::fromUTF8 (tolana::format (i).name), mediumFace, 12.0f, 0.0f, lx, ly);
        selHit[i] = selLabels[i].getBounds().expanded (6.0f, 5.0f);
    }
    T (printDim, "FORMAT", boldFace, 11.5f, 2.4f, layout::sel.x, layout::sel.y + layout::selR + 34.0f);
    // touches
    for (const auto& b : layout::btn) T (printInk, b.name, boldFace, 12.0f, 2.0f, b.x, b.y + layout::btnH * 0.5f + 22.0f);

    // VU-metres : arc, graduations, chiffres, VU, -, +, L / R
    for (int v = 0; v < 2; ++v)
    {
        const auto c = layout::vu[v];
        const Point<float> pv (c.x, c.y + layout::vuFaceH * 0.5f + 34.0f);
        const float R0 = 112.0f;
        auto at = [&] (float db, float r) { const float a = degreesToRadians (vuAngleDeg (db)); return pv + Point<float> (std::sin (a), -std::cos (a)) * r; };
        Path arc; arc.startNewSubPath (at (-20.0f, R0));
        for (int i = 1; i <= 200; ++i) arc.lineTo (at (-20.0f + i * 0.1f, R0));
        Path st; PathStrokeType (1.4f).createStrokedPath (st, arc); vuBlack.addPath (st);
        Path red; red.startNewSubPath (at (0.0f, R0 + 2.0f));
        for (int i = 1; i <= 30; ++i) red.lineTo (at (i * 0.1f, R0 + 2.0f));
        Path rs; PathStrokeType (4.5f).createStrokedPath (rs, red); vuRed.addPath (rs);
        for (int db : { -20, -10, -7, -5, -3, -2, -1, 0, 1, 2, 3 })
        {
            Path& dst = db > 0 ? vuRed : vuBlack;
            addLine (dst, at ((float) db, R0), at ((float) db, R0 + 9.0f), 1.5f);
            const String lbl = db > 0 ? "+" + String (db) : String (std::abs (db));
            const auto pos = at ((float) db, R0 + 18.0f);
            dst.addPath (textPath (lbl, mediumFace, 9.5f, 0.0f, pos.x, pos.y));
        }
        for (float db : { -15.0f, -8.0f, -6.0f, -4.0f, -0.5f, 0.5f, 1.5f, 2.5f })
            addLine (db > 0 ? vuRed : vuBlack, at (db, R0), at (db, R0 + 5.0f), 1.0f);
        vuBlack.addPath (textPath ("VU", boldFace, 19.0f, 1.0f, c.x, c.y + 22.0f));
        vuBlack.addPath (textPath (String::fromUTF8 ("\xe2\x80\x93"), boldFace, 15.0f, 0.0f, c.x - layout::vuFaceW * 0.5f + 20.0f, c.y - layout::vuFaceH * 0.5f + 22.0f));
        vuRed.addPath (textPath ("+", boldFace, 15.0f, 0.0f, c.x + layout::vuFaceW * 0.5f - 20.0f, c.y - layout::vuFaceH * 0.5f + 22.0f));
        vuBlack.addPath (textPath (v == 0 ? "L" : "R", mediumFace, 10.0f, 0.0f, c.x - layout::vuFaceW * 0.5f + 16.0f, c.y + layout::vuFaceH * 0.5f - 13.0f));
    }
}

//==============================================================================
String TolanaEditor::presetLine() const
{
    return proc.presetName.isNotEmpty() ? proc.presetName : String ("Edited");
}

void TolanaEditor::flash (const String& t, double seconds)
{
    statusText = t;
    statusUntil = Time::getMillisecondCounterHiRes() + seconds * 1000.0;
}

void TolanaEditor::setParam (const String& id, float plain)
{
    if (auto* p = proc.apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (plain));
        p->endChangeGesture();
    }
}

void TolanaEditor::toggle (const char* id) { setParam (id, proc.rawValue (id) > 0.5f ? 0.0f : 1.0f); }

//==============================================================================
void TolanaEditor::timerCallback()
{
    const double now = Time::getMillisecondCounterHiRes();
    if (getPeer() != lastPeer || now - lastRendererCheckMs > 1000.0) { lastRendererCheckMs = now; useSoftwareRenderer(); }
    hostLock.track (*this);
    if (resizeSettle > 0 && --resizeSettle == 0) rebuildCaches();
    else if (resizeSettle == 0 && now - lastScaleCheckMs > 250.0)
    {
        lastScaleCheckMs = now;
        const float sc = physicalScale();
        if (std::abs (sc - cacheScale) > 0.01f) rebuildCaches (sc);
    }
    if (repaintAskedMs > 0.0 && isShowing() && now - repaintAskedMs > 1500.0 && lastPaintMs < repaintAskedMs)
    {
        repaintAskedMs = 0.0; lastPeer = nullptr;
        useSoftwareRenderer(); repaint();
    }
    if (now - lastGlowCheckMs > 3000.0) { lastGlowCheckMs = now; glow = (float) NineHandsGlow::percent (JucePlugin_Name) / 100.0f; }

    // ---- reglages qui changent -> ligne d'etat (pas au chargement d'un preset)
    const int pc = proc.presetCounter.load();
    const bool presetLoaded = pc != lastPresetCounter;
    lastPresetCounter = pc;
    for (int i = 0; i < TolanaProcessor::numControls; ++i)
    {
        const float v = proc.rawValue (TolanaProcessor::control (i).id);
        if (std::abs (v - lastVals[i]) > 1.0e-4f)
        {
            if (! presetLoaded)
            {
                flash (String (TolanaProcessor::control (i).name) + "  " + TolanaProcessor::valueText (i, v));
                if (i != 11) proc.presetName = {};
            }
            lastVals[i] = v;
        }
    }
    if (const int lt = proc.learnTarget.load(); lt >= 0)
        flash ("MIDI LEARN  " + String (TolanaProcessor::control (lt).name), 0.25);
    if (const int learned = proc.lastLearned.exchange (-1); learned >= 0)
        flash (String (TolanaProcessor::control (learned).name) + " = CC " + String (proc.ccMap[learned].load()));

    const float st = now < statusUntil ? 1.0f : 0.0f;
    statusAlpha += (st - statusAlpha) * (st > statusAlpha ? 0.45f : 0.30f);
    if (statusAlpha < 0.005f) statusAlpha = 0.0f;
    if (statusAlpha > 0.995f) statusAlpha = 1.0f;
    presetText = presetLine();

    // ---- lumieres, aiguilles, bobines
    const bool play = proc.isPlaying();
    auto ease = [] (float& v, float t) { v += (t - v) * (t > v ? 0.45f : 0.28f); if (std::abs (t - v) < 0.003f) v = t; };
    ease (lamp, play ? 1.0f : 0.0f);
    ease (selLit, play ? 1.0f : 0.0f);
    ease (led[0], play ? 1.0f : 0.0f);
    ease (led[1], proc.rawValue ("nr") > 0.5f ? 1.0f : 0.0f);
    ease (led[2], proc.rawValue ("link") > 0.5f ? 1.0f : 0.0f);
    if (const auto blocks = proc.audioBlocks.load (std::memory_order_relaxed); blocks != lastAudioBlocks) { lastAudioBlocks = blocks; audioSeenMs = now; }
    for (int c = 0; c < 2; ++c)
    {
        // equipage mobile du VU : 0 VU = -18 dBFS RMS ; ressort amorti (montee ~300 ms, leger depassement)
        const float lv = now - audioSeenMs > 400.0 ? 0.0f : (c == 0 ? proc.vuL.load() : proc.vuR.load());
        const float target = vuAngleDeg (play ? 20.0f * std::log10 (jmax (1.0e-6f, lv)) + 18.0f : -40.0f);
        const float dt = 1.0f / 30.0f;
        needleV[c] += ((target - needle[c]) * 110.0f - needleV[c] * 17.0f) * dt;
        needle[c] += needleV[c] * dt;
        needle[c] = jlimit (-52.0f, 52.0f, needle[c]);
    }
    const auto& F = tolana::format (proc.formatIndex());
    reelSpeed += ((play ? 1.0f : 0.0f) - reelSpeed) * (play ? 0.12f : 0.08f);
    if (reelSpeed < 0.002f) reelSpeed = 0.0f;
    const float lin = (float) F.ips * 2.54f * proc.tapeSpeed.load() * reelSpeed;      // cm / s
    const float rL = reelCm * layout::packL, rR = reelCm * layout::packR;
    if (grabbed >= 0)
    {
        // la bobine suit la main ; l'autre suit par la bande (meme vitesse lineaire) ; la bande suit (son)
        const float dtS = (float) jlimit (0.005, 0.1, (now - grabLastMs) * 0.001);
        grabLastMs = now;
        const float d = grabAccum; grabAccum = 0.0f;
        const float rg = grabbed == 0 ? rL : rR, ro = grabbed == 0 ? rR : rL;
        (grabbed == 0 ? reelL : reelR)->addAngle (d);
        (grabbed == 0 ? reelR : reelL)->addAngle (d * rg / ro);
        const float linHand = -d / dtS * rg;                                  // cm / s, positif = sens de lecture
        const float v = linHand / jmax (0.5f, (float) F.ips * 2.54f);
        handSpeed += (v - handSpeed) * 0.6f;
        proc.holdSpeed.store (jlimit (-4.0f, 4.0f, handSpeed));
        reelL->setAngularSpeed (0.0f); reelR->setAngularSpeed (0.0f);
    }
    else
    {
        reelL->setAngularSpeed (lin / rL);
        reelR->setAngularSpeed (lin / rR);
    }

    // ---- redessins limites a ce qui change
    auto changed = [] (float& drawn, float v, float eps = 0.003f) { if (std::abs (drawn - v) < eps) return false; drawn = v; return true; };
    bool vuDirty = changed (dLamp, lamp);
    for (int c = 0; c < 2; ++c) vuDirty |= changed (dNeedle[c], needle[c], 0.05f);
    if (vuDirty) askRepaint (layout::vuRect);
    for (int b = 0; b < 3; ++b)
        if (changed (dLed[b], led[b]))
            askRepaint (Rectangle<float> (layout::btnW + 60.0f, layout::btnH + 110.0f).withCentre ({ layout::btn[b].x, layout::btn[b].y - 20.0f }));
    if (pressed != dPressed) { dPressed = pressed; askRepaint ({ 1150.0f, 640.0f, 330.0f, 120.0f }); }
    if (changed (dSel, selLit) || proc.formatIndex() != dFormat)
    {
        dFormat = proc.formatIndex();
        askRepaint (Rectangle<float> (300.0f, 200.0f).withCentre (layout::sel));
    }
    if (changed (dStatus, statusAlpha) || statusText != dStatusText || presetText != dPresetText || hover != dHover)
    {
        dStatusText = statusText; dPresetText = presetText; dHover = hover;
        askRepaint (layout::pill.expanded (3.0f));
    }
}

//==============================================================================
void TolanaEditor::paint (Graphics& g)
{
    lastPaintMs = Time::getMillisecondCounterHiRes();
    repaintAskedMs = 0.0;
    g.fillAll (Colour (0xff141518));
    const Image& bg = bgScaled.isValid() ? bgScaled : background;
    g.setImageResamplingQuality (&bg == &background ? Graphics::highResamplingQuality : Graphics::lowResamplingQuality);
    if (bg.isValid()) g.drawImage (bg, getLocalBounds().toFloat());

    g.addTransform (AffineTransform::scale (k()));
    g.setImageResamplingQuality (Graphics::mediumResamplingQuality);
    drawPrint (g);
    drawVu (g);
    drawButtons (g);
    drawBar (g);
}

void TolanaEditor::drawPrint (Graphics& g)
{
    g.setColour (ink);      g.fillPath (printInk);
    g.setColour (dim);      g.fillPath (printDim);
    g.setColour (lineCol);  g.fillPath (printLine);
    g.setColour (tickCol);  g.fillPath (printTick);
    g.setColour (selCol);   g.fillPath (selTicks);
    const int f = proc.formatIndex();
    for (int i = 0; i < tolana::numFormats; ++i)
    {
        g.setColour (i == f ? selCol.interpolatedWith (amber, selLit) : selCol);
        g.fillPath (selLabels[i]);
    }
    if (logo != nullptr)
    {
        const auto vb = logo->getDrawableBounds();
        const float w = layout::logoW, h = w * vb.getHeight() / jmax (1.0f, vb.getWidth());
        logo->drawWithin (g, { layout::logo.x - w * 0.5f, layout::logo.y - h * 0.5f, w, h }, RectanglePlacement::centred, 0.92f);
    }
}

void TolanaEditor::drawVu (Graphics& g)
{
    // lampe ambre derriere les cadrans (le halo sur le cadran est dose par Glow)
    if (lamp > 0.003f && vuLamp.isValid())
    {
        g.setOpacity (jmin (1.0f, lamp * (0.45f + 0.55f * glow)));
        g.drawImage (vuLamp, layout::vuRect);
        g.setOpacity (1.0f);
    }
    g.setColour (vuBlackCol); g.fillPath (vuBlack);
    g.setColour (vuRedCol);   g.fillPath (vuRed);
    for (int c = 0; c < 2; ++c)
    {
        const auto v = layout::vu[c];
        const Rectangle<float> face (v.x - layout::vuFaceW * 0.5f, v.y - layout::vuFaceH * 0.5f, layout::vuFaceW, layout::vuFaceH);
        Graphics::ScopedSaveState ss (g);
        Path clip; clip.addRoundedRectangle (face, 5.0f);
        g.reduceClipRegion (clip);
        const Point<float> pv (v.x, v.y + layout::vuFaceH * 0.5f + 34.0f);
        const float a = degreesToRadians (needle[c]);
        const auto tip = pv + Point<float> (std::sin (a), -std::cos (a)) * 126.0f;
        Path n; n.startNewSubPath (pv); n.lineTo (tip);
        g.setColour (Colours::black.withAlpha (0.16f));
        g.strokePath (n, PathStrokeType (3.2f, PathStrokeType::curved, PathStrokeType::rounded), AffineTransform::translation (2.6f, 2.6f));
        g.setColour (Colours::black.withAlpha (0.12f));
        g.strokePath (n, PathStrokeType (1.8f, PathStrokeType::curved, PathStrokeType::rounded), AffineTransform::translation (1.6f, 1.6f));
        g.setColour (Colour (0xff141210));
        g.strokePath (n, PathStrokeType (1.5f, PathStrokeType::curved, PathStrokeType::rounded));
    }
    if (vuGlass.isValid()) g.drawImage (vuGlass, layout::vuRect);
}

void TolanaEditor::drawButtons (Graphics& g)
{
    const char* ids[3] = { "play", "nr", "link" };
    for (int b = 0; b < 3; ++b)
    {
        const auto& bt = layout::btn[b];
        const bool down = proc.rawValue (ids[b]) > 0.5f || pressed == b;
        const auto r = Rectangle<float> (layout::btnW + 16.0f, layout::btnH + 16.0f).withCentre ({ bt.x, bt.y });
        g.drawImage (down ? btnDown : btnUp, r);
        if (pressed == b)
        {
            g.setColour (Colours::black.withAlpha (0.10f));
            g.fillRoundedRectangle (Rectangle<float> (layout::btnW, layout::btnH).withCentre ({ bt.x, bt.y }), 7.0f);
        }
        const Point<float> lc (bt.x, bt.y + layout::ledDy);
        if (led[b] > 0.003f)
        {
            if (ledHalo.isValid()) { g.setOpacity (jmin (1.0f, 0.9f * glow * led[b])); g.drawImage (ledHalo, Rectangle<float> (80.0f, 80.0f).withCentre (lc)); }
            const float s = (float) ledOn.getWidth() / 2.0f;
            g.setOpacity (led[b]);
            g.drawImage (ledOn, Rectangle<float> (s, s).withCentre (lc));
            g.setOpacity (1.0f);
        }
    }
}

void TolanaEditor::drawBar (Graphics& g)
{
    // pastille unique : barre de presets au repos, ligne d'etat pendant les reglages
    const auto r = layout::pill;
    const bool barHot = hover == Hit::presetPrev || hover == Hit::presetName || hover == Hit::presetNext;
    g.setColour (barFill.withAlpha (0.96f));
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (barEdge.brighter (barHot && statusAlpha <= 0.0f ? 0.6f : 0.0f));
    g.drawRoundedRectangle (r.reduced (0.5f), r.getHeight() * 0.5f, 1.0f);
    g.setFont (Font (FontOptions (mediumFace).withHeight (layout::presetFont)));
    if (statusAlpha > 0.0f)
    {
        g.setColour (barInk.withAlpha (statusAlpha));
        g.drawFittedText (statusText, r.reduced (r.getHeight() * 0.5f, 0.0f).toNearestInt(), Justification::centred, 1, 0.6f);
    }
    const float a = 1.0f - statusAlpha;
    if (a <= 0.0f) return;
    auto arrow = [&] (Rectangle<float> ar, bool left, bool hot)
    {
        Path p; const auto c = ar.getCentre(); const float sz = 5.5f;
        if (left) p.addTriangle (c.x + sz * 0.6f, c.y - sz, c.x + sz * 0.6f, c.y + sz, c.x - sz * 0.8f, c.y);
        else      p.addTriangle (c.x - sz * 0.6f, c.y - sz, c.x - sz * 0.6f, c.y + sz, c.x + sz * 0.8f, c.y);
        g.setColour (barInk.withAlpha ((hot ? 1.0f : 0.6f) * a));
        g.fillPath (p);
    };
    arrow (r.withWidth (arrowW), true, hover == Hit::presetPrev);
    arrow (r.withTrimmedLeft (r.getWidth() - arrowW), false, hover == Hit::presetNext);
    g.setColour (barInk.withAlpha ((hover == Hit::presetName ? 1.0f : 0.92f) * a));
    g.drawFittedText (presetText, r.reduced (arrowW, 0.0f).toNearestInt(), Justification::centred, 1, 0.7f);
}

//==============================================================================
// Souris (potards, selecteur : composants nh::Knob ; le reste ici)
//==============================================================================
TolanaEditor::Hit TolanaEditor::hitAt (Point<float> u, int* labelIdx) const
{
    const Hit bh[3] = { Hit::btnPlay, Hit::btnNr, Hit::btnLink };
    for (int b = 0; b < 3; ++b)
        if (Rectangle<float> (layout::btnW + 6.0f, layout::btnH + 6.0f).withCentre ({ layout::btn[b].x, layout::btn[b].y }).contains (u)) return bh[b];
    for (int i = 0; i < tolana::numFormats; ++i)
        if (selHit[i].contains (u)) { if (labelIdx) *labelIdx = i; return Hit::selLabel; }
    const auto r = layout::pill;
    if (r.contains (u))
        return u.x < r.getX() + arrowW ? Hit::presetPrev : (u.x > r.getRight() - arrowW ? Hit::presetNext : Hit::presetName);
    return Hit::none;
}

int TolanaEditor::reelAt (Point<float> u) const
{
    if (u.getDistanceFrom (layout::reelL) < layout::reelRadius) return 0;
    if (u.getDistanceFrom (layout::reelR) < layout::reelRadius) return 1;
    return -1;
}

void TolanaEditor::mouseMove (const MouseEvent& e)
{
    const auto u = toUnits (e.position);
    hover = hitAt (u);
    setMouseCursor (hover != Hit::none ? MouseCursor::PointingHandCursor
                    : reelAt (u) >= 0 ? MouseCursor::DraggingHandCursor : MouseCursor::NormalCursor);
}

void TolanaEditor::mouseDrag (const MouseEvent& e)
{
    if (grabbed < 0) return;
    const auto c = grabbed == 0 ? layout::reelL : layout::reelR;
    const auto u = toUnits (e.position);
    const float a = std::atan2 (u.y - c.y, u.x - c.x);
    float d = a - grabAngle;
    while (d > MathConstants<float>::pi) d -= MathConstants<float>::twoPi;
    while (d < -MathConstants<float>::pi) d += MathConstants<float>::twoPi;
    if (u.getDistanceFrom (c) > 6.0f) grabAccum += d;               // trop pres de l'axe : angle instable, ignore
    grabAngle = a;
}

void TolanaEditor::mouseExit (const MouseEvent&) { hover = Hit::none; }

void TolanaEditor::mouseDown (const MouseEvent& e)
{
    int label = -1;
    const auto h = hitAt (toUnits (e.position), &label);
    if (e.mods.isPopupMenu())
    {
        showContextMenu (h == Hit::btnPlay ? 11 : h == Hit::btnNr ? 12 : h == Hit::btnLink ? 13 : h == Hit::selLabel ? 10 : -1);
        return;
    }
    if (statusAlpha > 0.0f && layout::pill.contains (toUnits (e.position))) { statusUntil = 0.0; return; }
    if (h == Hit::none)
        if (const int r = reelAt (toUnits (e.position)); r >= 0)
        {
            // on attrape la bobine comme un vinyle : immobile = bande arretee, en arriere = lecture a l'envers
            const auto c = r == 0 ? layout::reelL : layout::reelR;
            const auto u = toUnits (e.position);
            grabbed = r; grabAngle = std::atan2 (u.y - c.y, u.x - c.x); grabAccum = 0.0f;
            grabLastMs = Time::getMillisecondCounterHiRes();
            handSpeed = 0.0f;
            proc.holdSpeed.store (0.0f);
            proc.holdReel.store (true);
            return;
        }
    switch (h)
    {
        case Hit::btnPlay: pressed = 0; toggle ("play"); break;
        case Hit::btnNr:   pressed = 1; toggle ("nr"); break;
        case Hit::btnLink: pressed = 2; toggle ("link"); break;
        case Hit::selLabel: setParam ("format", (float) label); break;
        case Hit::presetPrev: stepPreset (-1); break;
        case Hit::presetNext: stepPreset (1); break;
        case Hit::presetName: showPresetMenu(); break;
        case Hit::none: break;
    }
}

void TolanaEditor::mouseUp (const MouseEvent&)
{
    pressed = -1;
    if (grabbed >= 0) { grabbed = -1; proc.holdReel.store (false); }      // le moteur reprend la bande
}

//==============================================================================
// Presets
//==============================================================================
void TolanaEditor::stepPreset (int delta)
{
    const int n = (int) TolanaProcessor::factoryPresets().size();
    int cp = proc.getCurrentProgram();
    if (proc.presetName != String::fromUTF8 (TolanaProcessor::factoryPresets()[(size_t) jlimit (0, n - 1, cp)].name))
        cp = delta > 0 ? -1 : 0;
    proc.setCurrentProgram ((cp + delta + n) % n);
    proc.updateHostDisplay (AudioProcessor::ChangeDetails().withProgramChanged (true));
}

void TolanaEditor::askUserPresetName (int slot)
{
    nameDialog = std::make_unique<AlertWindow> ("Save User Preset " + String (slot), "Preset Name:", MessageBoxIconType::NoIcon, this);
    nameDialog->addTextEditor ("name", proc.presetName.isNotEmpty() ? proc.presetName : "User " + String (slot));
    if (auto* te = nameDialog->getTextEditor ("name")) te->setLookAndFeel (&menuLnf);   // clic droit : menu standard du plugin
    nameDialog->addButton ("Save", 1, KeyPress (KeyPress::returnKey));
    nameDialog->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
    nameDialog->enterModalState (true, ModalCallbackFunction::create ([this, slot] (int r)
    {
        if (r == 1 && nameDialog != nullptr)
        {
            auto n = nameDialog->getTextEditorContents ("name").trim();
            if (n.isEmpty()) n = "User " + String (slot);
            proc.saveUserPreset (slot, n);
            flash ("Saved  " + n);
        }
        nameDialog.reset();
    }), false);
}

void TolanaEditor::showPresetMenu()
{
    PopupMenu m;
    m.setLookAndFeel (&menuLnf);
    NineHandsMenu::addHeader (m, menuLnf.f, NineHandsMenu::icoPreset, menuAccent, "Presets", presetLine());
    m.addSectionHeader ("Factory Presets");
    const auto& fp = TolanaProcessor::factoryPresets();
    for (int i = 0; i < (int) fp.size(); ++i)
        m.addItem (100 + i, String (i + 1) + ". " + String::fromUTF8 (fp[(size_t) i].name), true, proc.presetName == String::fromUTF8 (fp[(size_t) i].name));
    m.addSeparator();
    PopupMenu load, save;
    for (int s = 1; s <= 9; ++s)
    {
        const auto n = proc.userPresetName (s);
        load.addItem (200 + s, "User " + String (s) + (n.isNotEmpty() ? "  " + n : String ("  (empty)")), n.isNotEmpty());
        save.addItem (300 + s, "User " + String (s) + (n.isNotEmpty() ? "  " + n + "  (overwrite)" : String()));
    }
    m.addSubMenu ("Load User Preset", load);
    m.addSubMenu ("Save User Preset", save);
    const auto area = layout::pill.transformedBy (AffineTransform::scale (k())).getSmallestIntegerContainer();
    m.showMenuAsync (PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (area)),
        [safe = Component::SafePointer<TolanaEditor> (this)] (int r)
        {
            if (safe == nullptr || r == 0) return;
            auto& pr = safe->proc;
            if (r >= 100 && r < 200)
            {
                pr.setCurrentProgram (r - 100);
                pr.updateHostDisplay (AudioProcessor::ChangeDetails().withProgramChanged (true));
            }
            else if (r > 200 && r < 300) pr.loadUserPreset (r - 200);
            else if (r > 300 && r < 400) safe->askUserPresetName (r - 300);
        });
}

//==============================================================================
// Menu clic droit (design d'Octopus), toujours ouvert a l'endroit du clic
//==============================================================================
PopupMenu TolanaEditor::buildContextMenu (int learnIdx)
{
    using namespace NineHandsMenu;
    PopupMenu menu;
    menu.setLookAndFeel (&menuLnf);
    auto ccText = [this] (int i) { const int cc = proc.ccMap[i].load(); return cc >= 0 ? "CC " + String (cc) : String ("not assigned"); };
    const int lt = proc.learnTarget.load();
    if (learnIdx >= 0)
    {
        const String name = TolanaProcessor::control (learnIdx).name;
        const int ico = learnIdx < 11 ? icoKnob : icoSwitch;
        addHeader (menu, menuLnf.f, ico, menuAccent, name, "MIDI: " + ccText (learnIdx));
        menu.addItem (1000 + learnIdx, "MIDI Learn: " + name, true, lt == learnIdx);
        menu.addItem (1100 + learnIdx, "Clear MIDI: " + name, proc.ccMap[learnIdx].load() >= 0);
        menu.addItem (1200, "Cancel MIDI Learn", lt >= 0);
        return menu;
    }

    addHeader (menu, menuLnf.f, icoPedal, menuAccent, "Tolana", "Tape machine  v" + String (JucePlugin_VersionString));
    PopupMenu factory;
    const auto& fp = TolanaProcessor::factoryPresets();
    for (int i = 0; i < (int) fp.size(); ++i)
        NineHandsMenu::addItem (factory, 100 + i, String (i + 1) + ". " + String::fromUTF8 (fp[(size_t) i].name), NineHandsMenu::icoDot, true,
                                proc.presetName == String::fromUTF8 (fp[(size_t) i].name));
    menu.addSubMenu ("Factory Presets", factory);
    PopupMenu load, save;
    for (int s = 1; s <= 9; ++s)
    {
        const auto n = proc.userPresetName (s);
        load.addItem (200 + s, "User " + String (s) + (n.isNotEmpty() ? " : " + n : String ("  (empty)")), n.isNotEmpty());
        save.addItem (300 + s, "User " + String (s) + (n.isNotEmpty() ? " : " + n + "  (overwrite)" : String()));
    }
    menu.addSubMenu ("Load User Preset", load);
    menu.addSubMenu ("Save User Preset", save);
    menu.addSeparator();

    PopupMenu midi;
    midi.addSectionHeader ("MIDI Learn");
    for (int i = 0; i < TolanaProcessor::numControls; ++i)
        NineHandsMenu::addItem (midi, 1000 + i, "Learn: " + String (TolanaProcessor::control (i).name) + " (" + ccText (i) + ")",
                                i >= 11 ? NineHandsMenu::icoSwitch : NineHandsMenu::icoMidi, true, lt == i);
    midi.addSeparator();
    midi.addItem (1200, "Cancel MIDI Learn", lt >= 0);
    midi.addItem (1201, "Clear All MIDI Assignments");
    midi.addSeparator();
    NineHandsWindow::addMidiFootswitchMode (midi, proc.rawValue ("ccmomentary") < 0.5f);
    midi.addSeparator();
    NineHandsWindow::addProgramChangeInfo (midi);
    menu.addSubMenu ("MIDI", midi);
    menu.addSeparator();

    const char* names[numSizes] = { "60 %", "75 %", "100 %" };
    const int heights[numSizes] = { sizeHeight (0), sizeHeight (1), sizeHeight (2) };
    menu.addSubMenu ("Plugin Size", NineHandsWindow::sizeMenu (JucePlugin_Name, numSizes, names, heights, getHeight()));
    menu.addSubMenu ("Glow Intensity", NineHandsWindow::glowMenu (roundToInt (glow * 100.0f)));
    return menu;
}

void TolanaEditor::showContextMenu (int learnIdx)
{
    auto menu = buildContextMenu (learnIdx);
    menu.showMenuAsync (PopupMenu::Options().withMousePosition(),
        [safe = Component::SafePointer<TolanaEditor> (this)] (int r)
        {
            if (safe == nullptr || r == 0) return;
            auto& ed = *safe;
            auto& pr = ed.proc;
            int inst = pr.uiSizeIdx.load();
            const int sz = NineHandsWindow::handleSize (r, JucePlugin_Name, numSizes, inst);
            if (sz >= 0) { pr.uiSizeIdx = inst; ed.setWindowHeight (sizeHeight (sz)); return; }
            if (const int pc = NineHandsWindow::handleGlow (r, JucePlugin_Name)) { ed.setGlowPercent (pc); ed.flash ("Glow  " + String (pc) + " %"); return; }
            if (r >= 100 && r < 200)
            {
                pr.setCurrentProgram (r - 100);
                pr.updateHostDisplay (AudioProcessor::ChangeDetails().withProgramChanged (true));
            }
            else if (r > 200 && r < 300) pr.loadUserPreset (r - 200);
            else if (r > 300 && r < 400) ed.askUserPresetName (r - 300);
            else if (r == NineHandsWindow::idLatch || r == NineHandsWindow::idMomentary) ed.setParam ("ccmomentary", r == NineHandsWindow::idMomentary ? 1.0f : 0.0f);
            else if (r >= 1000 && r < 1000 + TolanaProcessor::numControls)
            {
                const int t = r - 1000;
                pr.learnTarget.store (pr.learnTarget.load() == t ? -1 : t);
            }
            else if (r >= 1100 && r < 1100 + TolanaProcessor::numControls)
            {
                pr.ccMap[r - 1100].store (-1);
                ed.flash (String (TolanaProcessor::control (r - 1100).name) + "  MIDI cleared");
            }
            else if (r == 1200) pr.learnTarget.store (-1);
            else if (r == 1201) { pr.learnTarget.store (-1); pr.resetMidiMap(); ed.flash ("All MIDI cleared"); }
        });
}
