#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "TapeEngine.h"
#include "NineHandsPresets.h"
#include "NineHandsSize.h"

namespace tui
{
// TOLANA : facade de magnetophone 1600 x 1000 unites. Ouverture par defaut 960 x 600 (« 60 % », = taille minimale),
// 75 % = 1200 x 750, 100 % = 1600 x 1000, jusqu'a 150 % (1500 px de haut).
constexpr int heightDefault = 600, height75 = 750, height100 = 1000, heightMax = 1500;
}

struct FactoryPreset
{
    const char* name;
    int format; float input, bias, bump, tone, wow, flutter, hiss, age, mix, output; bool nr;
};

class TolanaProcessor : public juce::AudioProcessor,
                        private juce::Timer
{
public:
    TolanaProcessor();
    ~TolanaProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    // contournement par l'hote : le son sec sort avec la meme latence (aucun decalage entre les pistes)
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlockBypassed;
    void reset() override { engine.reset(); }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Tolana"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.05; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // ----- commandes de la facade (ordre du MIDI Learn)
    struct Control { const char* id; const char* name; const char* key; };
    static constexpr int numControls = 14;
    static const Control& control (int i);      // 0..9 potards, 10 FORMAT, 11 PLAY, 12 NR, 13 LINK
    static juce::String valueText (int i, float plain);

    // ----- presets
    static const std::vector<FactoryPreset>& factoryPresets();
    std::atomic<int> currentPreset { 1 };    // 0.. usine, puis userIndex / editedIndex de NineHandsPresets.h
    std::atomic<int> presetCounter { 0 };
    NineHandsPresets::Library presets { JucePlugin_Name, [this] (juce::XmlElement& x) { writePreset (x); }, [this] (const juce::XmlElement& x) { readPreset (x); },
                                        [this] { currentPreset = NineHandsPresets::userIndex; ++presetCounter; }, [] (NineHandsPresets::Library& l) { l.importSlots (l.appData().getChildFile ("Tolana").getChildFile ("user_presets.xml")); } };
    void applyPreset (const FactoryPreset&);
    void writePreset (juce::XmlElement&) const;        // presets du dossier choisi (NineHandsPresets.h)
    void readPreset (const juce::XmlElement&);

    // ----- MIDI Learn (aucun CC par defaut)
    std::atomic<int> ccMap[numControls];
    std::atomic<int> learnTarget { -1 }, lastLearned { -1 };
    void resetMidiMap();
    NineHandsSize::OwnSize ownSize;          // taille choisie pour cette fenêtre, enregistrée avec le projet

    // ----- infos pour l'interface
    std::atomic<float> vuL { 0.0f }, vuR { 0.0f }, tapeSpeed { 1.0f };
    std::atomic<uint32_t> audioBlocks { 0 };     // l'interface fait retomber les VU quand l'audio ne tourne plus
    // bobine tenue a la souris (scratch) : ecrit par l'interface, lu par le thread audio
    std::atomic<bool> holdReel { false };
    std::atomic<float> holdSpeed { 0.0f };
    bool isPlaying() const { return pPlay->load (std::memory_order_relaxed) > 0.5f; }
    int formatIndex() const { return juce::jlimit (0, tolana::numFormats - 1, (int) std::lround (pFormat->load (std::memory_order_relaxed))); }
    float rawValue (const char* id) const { return apvts.getRawParameterValue (id)->load (std::memory_order_relaxed); }

private:
    void timerCallback() override;
    void render (juce::AudioBuffer<float>&, bool bypassed);
    void setParam (const juce::String& id, float plain);

    std::atomic<float>* pFormat = nullptr, *pInput = nullptr, *pBias = nullptr, *pBump = nullptr, *pTone = nullptr,
                      * pWow = nullptr, *pFlutter = nullptr, *pHiss = nullptr, *pAge = nullptr, *pMix = nullptr,
                      * pOutput = nullptr, *pPlay = nullptr, *pNr = nullptr, *pLink = nullptr, *pMidiChan = nullptr, *pMomentary = nullptr;
    std::atomic<float>* pCtl[numControls] {};

    tolana::Engine engine;
    int currentProgram = 1;
    int lastLatency = -1;

    // MIDI (thread audio) -> parametres (thread de messages, timer 60 Hz) : anti-gel v2
    std::atomic<float> pendingValue[numControls];
    std::atomic<bool> pendingSet[numControls];
    std::atomic<int> pendingProgram { -1 };
    bool switchWasHigh[numControls] {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TolanaProcessor)
};
