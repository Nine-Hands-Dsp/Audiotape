#include "PluginProcessor.h"
#include "NineHandsFolder.h"
#include "PluginEditor.h"

using namespace juce;

//==============================================================================
const std::vector<FactoryPreset>& TolanaProcessor::factoryPresets()
{
    //            nom                       fmt  in    bias  bump  tone  wow   flut  hiss  age   mix   out   nr
    static const std::vector<FactoryPreset> p {
        { "Clean Master 30 IPS",          0,  0.0f, 0.50f, 0.40f, 0.50f, 0.04f, 0.04f, 0.15f, 0.00f, 1.0f, 0.0f, false },
        { "Warm Master 15 IPS",           1,  3.0f, 0.50f, 0.55f, 0.50f, 0.06f, 0.06f, 0.20f, 0.00f, 1.0f, 0.0f, false },
        { "Hot Drums 15 IPS",             1,  9.0f, 0.40f, 0.70f, 0.52f, 0.05f, 0.05f, 0.18f, 0.00f, 1.0f, 0.0f, false },
        { "Bus Glue (parallel)",          1,  6.0f, 0.50f, 0.55f, 0.50f, 0.04f, 0.04f, 0.10f, 0.00f, 0.5f, 0.0f, false },
        { "Demo Tape 7½ IPS",             2,  4.0f, 0.45f, 0.55f, 0.48f, 0.16f, 0.16f, 0.30f, 0.10f, 1.0f, 0.0f, false },
        { "Home Deck 3¾ IPS",             3,  3.0f, 0.45f, 0.55f, 0.45f, 0.26f, 0.26f, 0.40f, 0.25f, 1.0f, 0.0f, false },
        { "Chrome Cassette",              4,  2.0f, 0.50f, 0.50f, 0.50f, 0.22f, 0.22f, 0.35f, 0.10f, 1.0f, 0.0f, true  },
        { "Ferric Mixtape",               5,  3.0f, 0.45f, 0.50f, 0.45f, 0.32f, 0.30f, 0.45f, 0.30f, 1.0f, 0.0f, false },
        { "Lo-Fi Beats",                  5,  5.0f, 0.40f, 0.60f, 0.35f, 0.50f, 0.38f, 0.55f, 0.45f, 1.0f, 0.0f, false },
        { "Dusty Pocket Tape",            5,  2.0f, 0.55f, 0.45f, 0.40f, 0.68f, 0.58f, 0.60f, 0.65f, 1.0f, 0.0f, false },
        { "Dictaphone",                   6,  6.0f, 0.40f, 0.50f, 0.40f, 0.45f, 0.50f, 0.65f, 0.55f, 1.0f, 0.0f, false },
        { "Melted Memory",                6,  4.0f, 0.50f, 0.50f, 0.35f, 0.92f, 0.35f, 0.50f, 0.85f, 1.0f, 0.0f, false },
    };
    return p;
}

//==============================================================================
const TolanaProcessor::Control& TolanaProcessor::control (int i)
{
    static const Control c[numControls] = {
        { "input",   "Input",   "ccInput" },  { "bias",    "Bias",    "ccBias" },   { "bump",   "Bump",    "ccBump" },
        { "tone",    "Tone",    "ccTone" },   { "wow",     "Wow",     "ccWow" },    { "flutter","Flutter", "ccFlutter" },
        { "hiss",    "Hiss",    "ccHiss" },   { "age",     "Age",     "ccAge" },    { "mix",    "Mix",     "ccMix" },
        { "output",  "Output",  "ccOutput" }, { "format",  "Format",  "ccFormat" }, { "play",   "Play",    "ccPlay" },
        { "nr",      "NR",      "ccNr" },     { "link",    "Link",    "ccLink" },
    };
    return c[jlimit (0, numControls - 1, i)];
}

String TolanaProcessor::valueText (int i, float v)
{
    switch (i)
    {
        case 0: case 9: return (v >= 0 ? "+" : "") + String (v, 1) + " dB";
        case 1: { const int d = roundToInt ((v - 0.5f) * 200.0f); return d == 0 ? String ("0 (nominal)") : (d < 0 ? String (d) + " (under)" : "+" + String (d) + " (over)"); }
        case 3: { const float db = (v - 0.5f) * 14.0f; return (db >= 0 ? "+" : "") + String (db, 1) + " dB"; }
        case 10: return String::fromUTF8 (tolana::format (roundToInt (v)).longName);
        case 11: return v > 0.5f ? "Play" : "Stop (bypass)";
        case 12: case 13: return v > 0.5f ? "On" : "Off";
        default: return String (roundToInt (v * 100.0f)) + " %";
    }
}

AudioProcessorValueTreeState::ParameterLayout TolanaProcessor::createLayout()
{
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    auto pct = [&] (const char* id, const char* name, float def, int idx)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 1.0f), def,
            AudioParameterFloatAttributes().withStringFromValueFunction ([idx] (float v, int) { return valueText (idx, v); })));
    };
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "input", 1 }, "Input", NormalisableRange<float> (-18.0f, 18.0f), 3.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return valueText (0, v); })));
    pct ("bias", "Bias", 0.5f, 1);
    pct ("bump", "Bump", 0.55f, 2);
    pct ("tone", "Tone", 0.5f, 3);
    pct ("wow", "Wow", 0.06f, 4);
    pct ("flutter", "Flutter", 0.06f, 5);
    pct ("hiss", "Hiss", 0.2f, 6);
    pct ("age", "Age", 0.0f, 7);
    pct ("mix", "Mix", 1.0f, 8);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "output", 1 }, "Output", NormalisableRange<float> (-18.0f, 18.0f), 0.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return valueText (9, v); })));
    StringArray fmts; for (int i = 0; i < tolana::numFormats; ++i) fmts.add (String::fromUTF8 (tolana::format (i).longName));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "format", 1 }, "Format", fmts, 1));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "play", 1 }, "Play (Bypass When Off)", true));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "nr", 1 }, "Noise Reduction", false));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "link", 1 }, "Link Input / Output", true));
    p.push_back (std::make_unique<AudioParameterInt>  (ParameterID { "midichan", 1 }, "MIDI Channel (0 = Omni)", 0, 16, 0));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "ccmomentary", 1 }, "Switch CC momentary", false));
    return { p.begin(), p.end() };
}

void TolanaProcessor::resetMidiMap()
{
    for (auto& c : ccMap) c.store (-1);
}

TolanaProcessor::TolanaProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  AudioChannelSet::stereo(), true)
                        .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "TolanaState", createLayout())
{
    auto raw = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    pFormat = raw ("format"); pInput = raw ("input"); pBias = raw ("bias"); pBump = raw ("bump"); pTone = raw ("tone");
    pWow = raw ("wow"); pFlutter = raw ("flutter"); pHiss = raw ("hiss"); pAge = raw ("age"); pMix = raw ("mix");
    pOutput = raw ("output"); pPlay = raw ("play"); pNr = raw ("nr"); pLink = raw ("link");
    pMidiChan = raw ("midichan"); pMomentary = raw ("ccmomentary");
    for (int i = 0; i < numControls; ++i)
    {
        pCtl[i] = raw (control (i).id);
        pendingValue[i].store (0.0f); pendingSet[i].store (false);
    }
    presetName = String::fromUTF8 (factoryPresets()[1].name);
    resetMidiMap();
    startTimerHz (60);
}

TolanaProcessor::~TolanaProcessor() { stopTimer(); }

bool TolanaProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return in == out || (in == AudioChannelSet::mono() && out == AudioChannelSet::stereo());
}

void TolanaProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
    setLatencySamples (engine.latencySamples());
}

//==============================================================================
void TolanaProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int inCh = getTotalNumInputChannels(), outCh = getTotalNumOutputChannels();
    for (int c = inCh; c < outCh; ++c) buffer.copyFrom (c, 0, buffer, 0, 0, n);   // mono -> stereo

    // ---- MIDI : learn, CC, program change (rien n'est envoye a l'hote d'ici : file vidée par le timer)
    const int chan = (int) pMidiChan->load (std::memory_order_relaxed);
    const bool momentary = pMomentary->load (std::memory_order_relaxed) > 0.5f;
    for (const auto m : midi)
    {
        const auto msg = m.getMessage();
        if (chan != 0 && msg.getChannel() != chan) continue;
        if (msg.isProgramChange()) { pendingProgram.store (msg.getProgramChangeNumber()); continue; }
        if (! msg.isController()) continue;
        const int cc = msg.getControllerNumber(), v = msg.getControllerValue();
        const int lt = learnTarget.load();
        if (lt >= 0 && lt < numControls && cc < 120)
        {
            for (int j = 0; j < numControls; ++j)
                if (j != lt && ccMap[j].load() == cc) ccMap[j].store (-1);
            ccMap[lt].store (cc);
            switchWasHigh[lt] = v >= 64;
            lastLearned.store (lt); learnTarget.store (-1);
            continue;
        }
        for (int j = 0; j < numControls; ++j)
        {
            if (ccMap[j].load() != cc) continue;
            float val;
            if (j < 10)       val = v / 127.0f;                                  // potards : course complete
            else if (j == 10) val = (float) jlimit (0, tolana::numFormats - 1, (v * tolana::numFormats) / 128);
            else
            {
                const bool high = v >= 64;
                if (momentary)
                {
                    if (high && ! switchWasHigh[j]) val = (pendingSet[j].load() ? pendingValue[j].load() : pCtl[j]->load()) > 0.5f ? 0.0f : 1.0f;
                    else { switchWasHigh[j] = high; continue; }
                }
                else val = high ? 1.0f : 0.0f;
                switchWasHigh[j] = high;
            }
            pendingValue[j].store (val); pendingSet[j].store (true);
        }
    }
    midi.clear();
    render (buffer, false);
}

void TolanaProcessor::processBlockBypassed (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c) buffer.copyFrom (c, 0, buffer, 0, 0, buffer.getNumSamples());
    render (buffer, true);
}

void TolanaProcessor::render (AudioBuffer<float>& buffer, bool bypassed)
{
    const int n = buffer.getNumSamples();
    const int outCh = getTotalNumOutputChannels();

    tolana::Engine::Settings st;
    st.format = formatIndex();
    st.inputDb = pInput->load (std::memory_order_relaxed);
    st.outputDb = pOutput->load (std::memory_order_relaxed);
    st.bias = pBias->load (std::memory_order_relaxed);
    st.bump = pBump->load (std::memory_order_relaxed);
    st.tone = pTone->load (std::memory_order_relaxed);
    st.wow = pWow->load (std::memory_order_relaxed);
    st.flutter = pFlutter->load (std::memory_order_relaxed);
    st.hiss = pHiss->load (std::memory_order_relaxed);
    st.age = pAge->load (std::memory_order_relaxed);
    st.mix = pMix->load (std::memory_order_relaxed);
    st.play = ! bypassed && pPlay->load (std::memory_order_relaxed) > 0.5f;
    st.nr = pNr->load (std::memory_order_relaxed) > 0.5f;
    st.link = pLink->load (std::memory_order_relaxed) > 0.5f;
    st.hold = holdReel.load (std::memory_order_relaxed);
    st.holdSpeed = holdSpeed.load (std::memory_order_relaxed);

    float* io[2] { buffer.getWritePointer (0), buffer.getWritePointer (jmin (1, outCh - 1)) };
    engine.process (io, jmin (2, outCh), n, st);

    vuL.store ((float) engine.vuLevel (0));
    vuR.store ((float) engine.vuLevel (outCh > 1 ? 1 : 0));
    tapeSpeed.store ((float) engine.speedVisual());
    audioBlocks.fetch_add (1, std::memory_order_relaxed);
}

//==============================================================================
void TolanaProcessor::setParam (const String& id, float plain)
{
    if (auto* p = apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (plain));
        p->endChangeGesture();
    }
}

void TolanaProcessor::timerCallback()
{
    for (int j = 0; j < numControls; ++j)
        if (pendingSet[j].exchange (false))
        {
            float v = pendingValue[j].load();
            if (j == 0 || j == 9) v = -18.0f + 36.0f * v;           // INPUT / OUTPUT en dB
            setParam (control (j).id, v);
            presetName = {};
        }
    const int pg = pendingProgram.exchange (-1);
    if (pg >= 0 && pg < getNumPrograms()) setCurrentProgram (pg);
    if (getLatencySamples() != engine.latencySamples()) setLatencySamples (engine.latencySamples());
}

//==============================================================================
int TolanaProcessor::getNumPrograms() { return (int) factoryPresets().size(); }

const String TolanaProcessor::getProgramName (int i)
{
    if (isPositiveAndBelow (i, (int) factoryPresets().size())) return String::fromUTF8 (factoryPresets()[(size_t) i].name);
    return {};
}

void TolanaProcessor::setCurrentProgram (int i)
{
    if (! isPositiveAndBelow (i, (int) factoryPresets().size())) return;
    currentProgram = i;
    applyPreset (factoryPresets()[(size_t) i], String::fromUTF8 (factoryPresets()[(size_t) i].name));
}

void TolanaProcessor::applyPreset (const FactoryPreset& p, const String& name)
{
    setParam ("format", (float) p.format);
    setParam ("input", p.input);   setParam ("bias", p.bias);       setParam ("bump", p.bump);
    setParam ("tone", p.tone);     setParam ("wow", p.wow);         setParam ("flutter", p.flutter);
    setParam ("hiss", p.hiss);     setParam ("age", p.age);         setParam ("mix", p.mix);
    setParam ("output", p.output); setParam ("nr", p.nr ? 1.0f : 0.0f);
    setParam ("play", 1.0f);
    presetName = name;
    presetCounter.fetch_add (1);
}

//==============================================================================
File TolanaProcessor::userPresetFile()
{
    return File::getSpecialLocation (File::userApplicationDataDirectory)
             .getChildFile (nhd::folderName()).getChildFile ("Tolana").getChildFile ("user_presets.xml");
}

static std::unique_ptr<XmlElement> readUserPresets()
{
    auto f = TolanaProcessor::userPresetFile();
    if (f.existsAsFile())
        if (auto x = parseXML (f)) if (x->hasTagName ("TolanaUserPresets")) return x;
    return std::make_unique<XmlElement> ("TolanaUserPresets");
}

String TolanaProcessor::userPresetName (int slot) const
{
    auto x = readUserPresets();
    for (auto* e : x->getChildIterator())
        if (e->getIntAttribute ("slot") == slot) return e->getStringAttribute ("name", "User " + String (slot));
    return {};
}

bool TolanaProcessor::loadUserPreset (int slot)
{
    auto x = readUserPresets();
    for (auto* e : x->getChildIterator())
        if (e->getIntAttribute ("slot") == slot)
        {
            FactoryPreset p { "", e->getIntAttribute ("format", 1), (float) e->getDoubleAttribute ("input", 3.0),
                              (float) e->getDoubleAttribute ("bias", 0.5), (float) e->getDoubleAttribute ("bump", 0.55),
                              (float) e->getDoubleAttribute ("tone", 0.5), (float) e->getDoubleAttribute ("wow", 0.06),
                              (float) e->getDoubleAttribute ("flutter", 0.06), (float) e->getDoubleAttribute ("hiss", 0.2),
                              (float) e->getDoubleAttribute ("age", 0.0), (float) e->getDoubleAttribute ("mix", 1.0),
                              (float) e->getDoubleAttribute ("output", 0.0), e->getBoolAttribute ("nr", false) };
            applyPreset (p, e->getStringAttribute ("name", "User " + String (slot)));
            setParam ("link", e->getBoolAttribute ("link", true) ? 1.0f : 0.0f);
            return true;
        }
    return false;
}

void TolanaProcessor::saveUserPreset (int slot, const String& name)
{
    auto x = readUserPresets();
    for (int i = x->getNumChildElements(); --i >= 0;)
        if (x->getChildElement (i)->getIntAttribute ("slot") == slot) x->removeChildElement (x->getChildElement (i), true);
    auto* e = x->createNewChildElement ("Preset");
    e->setAttribute ("slot", slot);
    e->setAttribute ("name", name);
    e->setAttribute ("format", formatIndex());
    for (const char* id : { "input", "bias", "bump", "tone", "wow", "flutter", "hiss", "age", "mix", "output" })
        e->setAttribute (id, (double) rawValue (id));
    e->setAttribute ("nr", rawValue ("nr") > 0.5f);
    e->setAttribute ("link", rawValue ("link") > 0.5f);
    auto f = userPresetFile();
    f.getParentDirectory().createDirectory();
    x->writeTo (f);
    presetName = name;
}

//==============================================================================
void TolanaProcessor::getStateInformation (MemoryBlock& dest)
{
    auto state = apvts.copyState();
    std::unique_ptr<XmlElement> xml (state.createXml());
    for (int i = 0; i < numControls; ++i) xml->setAttribute (control (i).key, ccMap[i].load());
    xml->setAttribute ("uiSize", uiSizeIdx.load());
    xml->setAttribute ("presetName", presetName);
    xml->setAttribute ("program", currentProgram);
    copyXmlToBinary (*xml, dest);
}

void TolanaProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            for (int i = 0; i < numControls; ++i) ccMap[i].store (jlimit (-1, 127, xml->getIntAttribute (control (i).key, -1)));
            uiSizeIdx = jlimit (-1, 2, xml->getIntAttribute ("uiSize", -1));
            uiSizeIdx = -1;   // NINEHANDS_SIZE_SESSION : la fenetre rouvre a la taille par defaut du plugin (taille de l'instance gardee pendant la session seulement)
            presetName = xml->getStringAttribute ("presetName")
                             .replace (String::fromUTF8 ("Â½"), String::fromUTF8 ("½"))      // noms mal codés dans les projets d'avant la 1.0.4
                             .replace (String::fromUTF8 ("Â¾"), String::fromUTF8 ("¾"));
            currentProgram = xml->getIntAttribute ("program", 1);
            apvts.replaceState (ValueTree::fromXml (*xml));
        }
}

AudioProcessorEditor* TolanaProcessor::createEditor() { return new TolanaEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TolanaProcessor(); }
