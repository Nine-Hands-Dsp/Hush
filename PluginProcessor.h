#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "Denoiser.h"
#include <array>
#include <atomic>
#include "NineHandsPresets.h"
#include "NineHandsSize.h"

class HushAudioProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    HushAudioProcessor();
    ~HushAudioProcessor() override;

    // ---- parametres (ordre fixe : sert d'index pour le MIDI Learn)
    enum ParamIndex { pReduction = 0, pSensitivity, pSmooth, pMode, pOn, pLearn, numParams };
    static const char* paramIds[numParams];
    static const char* paramNames[numParams];

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    juce::RangedAudioParameter* param (int i) const { return params[(size_t) i]; }

    // ---- etat d'interface (message thread)
    NineHandsSize::OwnSize ownSize;          // taille choisie pour cette fenêtre, enregistrée avec le projet
    float glow = 1.0f;              // 0.25 / 0.5 / 0.75 / 1.0

    // ---- apprentissage (lu par l'interface)
    float learnProgress() const noexcept { return denoiser.learnProgress.load(); }
    int   learnedCount() const noexcept  { return denoiser.learnedCount.load(); }
    bool  hasProfile() const noexcept    { return profileSeq.load() > 0 && profileBins.load() > 0; }

    // ---- MIDI Learn (tout passe par le MIDI Learn, aucun CC par defaut)
    void armMidiLearn (int paramIndex) noexcept   { midiArmed.store (paramIndex); }
    int  armedParam() const noexcept              { return midiArmed.load(); }
    void forgetMidi (int paramIndex) noexcept;
    int  ccFor (int paramIndex) const noexcept;
    std::atomic<bool> invertExpr[numParams];      // expression inversee (vrai par defaut pour les potards)
    std::atomic<int>  footMode { 0 };             // 0 = accrochage (CC >= 64 = ON), 1 = momentane (chaque appui bascule)
    std::atomic<int>  midiEvent { 0 };            // incremente a chaque CC recu sur un parametre assigne
    std::atomic<int>  lastMidiParam { -1 };
    std::atomic<int>  learnedEvent { 0 };         // incremente a chaque assignation MIDI Learn
    std::atomic<int>  lastLearnedParam { -1 }, lastLearnedCC { -1 };

    // ---- presets
    struct Preset { const char* name; float reduction, sensitivity, smooth; int mode; };
    static const std::vector<Preset>& factoryPresets();
    void applyFactoryPreset (int index);
    int  currentPreset() const { return presetEdited() ? NineHandsPresets::editedIndex : presets.lastLoaded(); }
    bool presetEdited() const;                    // un reglage a bouge depuis le dernier chargement ou enregistrement
    juce::String presetLine() const;              // nom dans la barre, suivi de « * » s'il a ete modifie ; jamais vide
    std::atomic<int> presetCounter { 0 };         // +1 a chaque preset charge : la fenetre affiche son nom tout de suite
    // presets du dossier choisi (NineHandsPresets.h)
    NineHandsPresets::Library presets { JucePlugin_Name, [this] (juce::XmlElement& x) { writePreset (x); }, [this] (const juce::XmlElement& x) { readPreset (x); }, [this] { noteLoaded(); },
        [] (NineHandsPresets::Library& l)
        {
            for (int n = 1; n <= 9; ++n)         // anciens emplacements « User 1 » a « User 9 »
                if (const auto x = juce::XmlDocument::parse (l.defaultFolder().getChildFile ("User " + juce::String (n) + ".hushpreset"))) l.importPreset ("User " + juce::String (n), *x);
        } };
    void requestClearProfile() noexcept { clearProfileReq.store (true); }

private:
    static constexpr int numSound = pMode + 1;    // reglages d'un preset : potards et mode
    std::array<float, 4> loadedValues { 0.60f, 0.45f, 0.40f, 1.0f };
    std::atomic<bool> loadedUnknown { false };
    void noteLoaded();
    void applyValues (float reduction, float sensitivity, float smooth, int mode);
    void writePreset (juce::XmlElement&) const;
    void readPreset (const juce::XmlElement&);
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void timerCallback() override;
    void queueValue (int paramIndex, float normalised) noexcept;

    std::array<juce::RangedAudioParameter*, numParams> params {};
    std::array<std::atomic<float>*, numParams> raw {};

    hush::Denoiser denoiser;
    juce::SmoothedValue<float> smRed, smSens, smSmooth;
    juce::AudioBuffer<float> dryDelay;
    int dryPos = 0, latency = 512;
    juce::SmoothedValue<float> wet;
    bool lastLearn = false;
    int lastLearnedSeen = 0;

    // file MIDI -> parametres (thread audio -> message thread)
    std::array<std::atomic<float>, numParams> pendingValue;
    std::array<std::atomic<bool>, numParams> pendingSet;
    std::array<std::atomic<int>, 128> ccMap;      // CC -> index de parametre, -1 = libre
    std::atomic<int> midiArmed { -1 };
    std::array<int, 128> ccLo, ccHi;              // course apprise de chaque CC (thread audio)
    std::array<bool, numParams> footLastHigh {};

    // empreinte publiee (seqlock : impair = en ecriture)
    static constexpr int maxBins = 1025;
    std::array<float, maxBins> profileCopy {};
    std::atomic<int> profileSeq { 0 }, profileBins { 0 }, profileFft { 0 };
    // empreinte a charger (message thread -> thread audio)
    std::array<float, maxBins> pendingProfile {};
    std::atomic<int> pendingProfileBins { 0 }, pendingProfileFft { 0 };
    std::atomic<bool> pendingProfileReady { false };
    bool prepared = false;
    std::atomic<bool> clearProfileReq { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HushAudioProcessor)
};
