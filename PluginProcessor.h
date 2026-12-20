#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "Denoiser.h"
#include <array>
#include <atomic>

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
    int   uiSizeIdx = -1;           // -1 = suit la taille par defaut
    float glow = 1.0f;              // 0.25 / 0.5 / 0.75 / 1.0
    juce::String presetName { "Studio Clean" };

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
    void applyPreset (float reduction, float sensitivity, float smooth, int mode, const juce::String& name);
    juce::File userPresetFolder() const;
    juce::Array<juce::File> userPresets() const;
    static constexpr int numUserSlots = 9;
    juce::File userSlotFile (int slot) const { return userPresetFolder().getChildFile ("User " + juce::String (slot) + ".hushpreset"); }
    void requestClearProfile() noexcept { clearProfileReq.store (true); }
    bool saveUserPreset (const juce::File& f);
    bool loadUserPreset (const juce::File& f);

private:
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
