#include "PluginProcessor.h"
#include "PluginEditor.h"

const char* HushAudioProcessor::paramIds[numParams]   = { "reduction", "sensitivity", "smooth", "mode", "on", "learn" };
const char* HushAudioProcessor::paramNames[numParams] = { "Reduction", "Sensitivity", "Smooth", "Mode", "On", "Learn" };

const std::vector<HushAudioProcessor::Preset>& HushAudioProcessor::factoryPresets()
{
    static const std::vector<Preset> p = {
        { "Studio Clean",     0.60f, 0.45f, 0.40f, 1 },
        { "Single Coil Hum",  0.70f, 0.55f, 0.45f, 1 },
        { "High Gain Hiss",   0.80f, 0.60f, 0.55f, 0 },
        { "Gentle Touch",     0.35f, 0.35f, 0.60f, 1 },
        { "Live Auto",        0.65f, 0.50f, 0.50f, 0 },
        { "Maximum Silence",  1.00f, 0.80f, 0.70f, 1 },
    };
    return p;
}

juce::AudioProcessorValueTreeState::ParameterLayout HushAudioProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> v;
    auto pct = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float x, int) { return String (juce::roundToInt (x * 100.0f)) + " %"; });
    v.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "reduction", 1 },   "Reduction",   NormalisableRange<float> (0.0f, 1.0f), 0.60f, pct));
    v.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "sensitivity", 1 }, "Sensitivity", NormalisableRange<float> (0.0f, 1.0f), 0.45f, pct));
    v.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "smooth", 1 },      "Smooth",      NormalisableRange<float> (0.0f, 1.0f), 0.40f, pct));
    v.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "mode", 1 }, "Mode", StringArray { "AUTO", "HOLD" }, 1));
    v.push_back (std::make_unique<AudioParameterBool> (ParameterID { "on", 1 }, "On", true));
    v.push_back (std::make_unique<AudioParameterBool> (ParameterID { "learn", 1 }, "Learn", false));
    return { v.begin(), v.end() };
}

HushAudioProcessor::HushAudioProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "HushState", createLayout())
{
    for (int i = 0; i < numParams; ++i)
    {
        params[(size_t) i] = apvts.getParameter (paramIds[i]);
        raw[(size_t) i] = apvts.getRawParameterValue (paramIds[i]);
        pendingValue[(size_t) i].store (0.0f);
        pendingSet[(size_t) i].store (false);
        invertExpr[i].store (i <= pSmooth);   // expression inversee par defaut sur les potards
    }
    for (auto& c : ccMap) c.store (-1);
    ccLo.fill (127); ccHi.fill (0);
    startTimerHz (60);
}

HushAudioProcessor::~HushAudioProcessor() { stopTimer(); }

bool HushAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    if (in != out) return false;
    return in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
}

void HushAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    denoiser.prepare (sampleRate, samplesPerBlock);
    latency = denoiser.latency();
    setLatencySamples (latency);
    dryDelay.setSize (2, latency, false, true, false);
    dryDelay.clear();
    dryPos = 0;
    for (auto* s : { &smRed, &smSens, &smSmooth }) s->reset (sampleRate, 0.05);
    smRed.setCurrentAndTargetValue (raw[pReduction]->load());
    smSens.setCurrentAndTargetValue (raw[pSensitivity]->load());
    smSmooth.setCurrentAndTargetValue (raw[pSmooth]->load());
    wet.reset (sampleRate, 0.02);
    wet.setCurrentAndTargetValue (raw[pOn]->load() > 0.5f ? 1.0f : 0.0f);

    // reprend l'empreinte deja connue (changement de frequence d'echantillonnage, rechargement)
    if (! pendingProfileReady.load() && profileBins.load() > 0)
    {
        for (int k = 0; k < profileBins.load(); ++k) pendingProfile[(size_t) k] = profileCopy[(size_t) k];
        pendingProfileBins.store (profileBins.load());
        pendingProfileFft.store (profileFft.load());
        pendingProfileReady.store (true);
    }
    prepared = true;
}

void HushAudioProcessor::queueValue (int i, float v) noexcept
{
    pendingValue[(size_t) i].store (juce::jlimit (0.0f, 1.0f, v));
    pendingSet[(size_t) i].store (true);
}

void HushAudioProcessor::forgetMidi (int paramIndex) noexcept
{
    for (auto& c : ccMap)
        if (c.load() == paramIndex) c.store (-1);
}

int HushAudioProcessor::ccFor (int paramIndex) const noexcept
{
    for (int c = 0; c < 128; ++c)
        if (ccMap[(size_t) c].load() == paramIndex) return c;
    return -1;
}

void HushAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int nch = juce::jmin (buffer.getNumChannels(), 2);

    // ---- MIDI : MIDI Learn et CC assignes (aucune ecriture vers l'hote ici : file d'attente)
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (! m.isController()) continue;
        const int cc = m.getControllerNumber(), val = m.getControllerValue();
        const int armed = midiArmed.load();
        if (armed >= 0)
        {
            for (auto& c : ccMap) if (c.load() == armed) c.store (-1);
            ccMap[(size_t) cc].store (armed);
            midiArmed.store (-1);
            ccLo[(size_t) cc] = 127; ccHi[(size_t) cc] = 0;
            lastLearnedParam.store (armed);
            lastLearnedCC.store (cc);
            learnedEvent.fetch_add (1);
            continue;
        }
        const int pi = ccMap[(size_t) cc].load();
        if (pi < 0) continue;
        if (pi == pOn || pi == pLearn)
        {
            const bool high = val >= 64;
            if (pi == pOn && footMode.load() == 1)
            {
                if (high && ! footLastHigh[(size_t) pi])
                {
                    const bool cur = pendingSet[(size_t) pi].load() ? pendingValue[(size_t) pi].load() > 0.5f : raw[pOn]->load() > 0.5f;
                    queueValue (pi, cur ? 0.0f : 1.0f);
                }
            }
            else queueValue (pi, high ? 1.0f : 0.0f);
            footLastHigh[(size_t) pi] = high;
        }
        else if (pi == pMode)
            queueValue (pi, val >= 64 ? 1.0f : 0.0f);
        else
        {
            // course apprise automatiquement (0 et 100 % exacts), zones mortes aux butees
            ccLo[(size_t) cc] = juce::jmin (ccLo[(size_t) cc], val);
            ccHi[(size_t) cc] = juce::jmax (ccHi[(size_t) cc], val);
            const int lo = ccHi[(size_t) cc] - ccLo[(size_t) cc] >= 24 ? ccLo[(size_t) cc] : 0;
            const int hi = ccHi[(size_t) cc] - ccLo[(size_t) cc] >= 24 ? ccHi[(size_t) cc] : 127;
            float x = (float) (val - lo) / (float) juce::jmax (1, hi - lo);
            x = juce::jlimit (0.0f, 1.0f, (x - 0.02f) / 0.96f);
            if (invertExpr[pi].load()) x = 1.0f - x;
            queueValue (pi, x);
        }
        lastMidiParam.store (pi);
        midiEvent.fetch_add (1);
    }

    // ---- empreinte chargee depuis l'etat
    if (pendingProfileReady.load())
    {
        denoiser.loadProfile (pendingProfile.data(), pendingProfileBins.load(), pendingProfileFft.load());
        pendingProfileReady.store (false);
    }

    // ---- oubli de l'empreinte apprise (menu Settings)
    if (clearProfileReq.exchange (false))
    {
        denoiser.clearProfile();
        profileSeq.fetch_add (1); profileBins.store (0); profileSeq.fetch_add (1);
    }

    // ---- Learn : front montant
    const bool learnNow = raw[pLearn]->load() > 0.5f;
    if (learnNow && ! lastLearn) denoiser.startLearn();
    lastLearn = learnNow;

    smRed.setTargetValue (raw[pReduction]->load());
    smSens.setTargetValue (raw[pSensitivity]->load());
    smSmooth.setTargetValue (raw[pSmooth]->load());
    smRed.skip (n); smSens.skip (n); smSmooth.skip (n);
    hush::Settings s;
    s.reduction = smRed.getCurrentValue();
    s.sensitivity = smSens.getCurrentValue();
    s.smooth = smSmooth.getCurrentValue();
    s.autoMode = raw[pMode]->load() < 0.5f;
    wet.setTargetValue (raw[pOn]->load() > 0.5f ? 1.0f : 0.0f);

    for (int c = nch; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);

    // copie seche retardee de la latence (bypass sans filtrage en peigne)
    float* io[2] = { buffer.getWritePointer (0), nch > 1 ? buffer.getWritePointer (1) : nullptr };
    const int startPos = dryPos;

    // traitement par tranches de 64 echantillons pour le melange sec / traite
    int done = 0;
    while (done < n)
    {
        const int len = juce::jmin (64, n - done);
        float dry[2][64];
        for (int c = 0; c < nch; ++c)
        {
            auto* d = dryDelay.getWritePointer (c);
            int p = (startPos + done) % latency;
            for (int i = 0; i < len; ++i)
            {
                dry[c][i] = d[p];
                d[p] = io[c][done + i];
                if (++p == latency) p = 0;
            }
        }
        float* seg[2] = { io[0] + done, nch > 1 ? io[1] + done : nullptr };
        denoiser.process (seg, nch, len, s);
        for (int i = 0; i < len; ++i)
        {
            const float w = wet.getNextValue();
            for (int c = 0; c < nch; ++c)
                seg[c][i] = dry[c][i] + w * (seg[c][i] - dry[c][i]);
        }
        done += len;
    }
    dryPos = (startPos + n) % latency;
    if (nch == 1 && buffer.getNumChannels() > 1) buffer.copyFrom (1, 0, buffer, 0, 0, n);

    // ---- publication de l'empreinte apprise (pour la sauvegarde avec le projet)
    const int lc = denoiser.learnedCount.load();
    if (lc != lastLearnedSeen && denoiser.profileValid())
    {
        lastLearnedSeen = lc;
        const auto& prof = denoiser.getProfile();
        const int nb = juce::jmin ((int) prof.size(), maxBins);
        profileSeq.fetch_add (1);
        for (int k = 0; k < nb; ++k) profileCopy[(size_t) k] = prof[(size_t) k];
        profileBins.store (nb);
        profileFft.store (denoiser.fftSize());
        profileSeq.fetch_add (1);
        queueValue (pLearn, 0.0f);   // relache le bouton Learn s'il est reste enfonce par automation
    }
}

void HushAudioProcessor::timerCallback()
{
    for (int i = 0; i < numParams; ++i)
        if (pendingSet[(size_t) i].exchange (false))
            if (auto* p = params[(size_t) i])
            {
                const float v = pendingValue[(size_t) i].load();
                if (i == pLearn && v < 0.5f && p->getValue() < 0.5f) continue;
                p->beginChangeGesture();
                p->setValueNotifyingHost (v);
                p->endChangeGesture();
            }
}

// ------------------------------------------------------------------ presets
void HushAudioProcessor::applyValues (float r, float se, float sm, int mode)
{
    auto set = [] (juce::RangedAudioParameter* p, float v) { p->beginChangeGesture(); p->setValueNotifyingHost (v); p->endChangeGesture(); };
    set (params[pReduction], r);
    set (params[pSensitivity], se);
    set (params[pSmooth], sm);
    set (params[pMode], params[pMode]->convertTo0to1 ((float) mode));
}

void HushAudioProcessor::applyFactoryPreset (int index)
{
    const auto& p = factoryPresets()[(size_t) juce::jlimit (0, (int) factoryPresets().size() - 1, index)];
    applyValues (p.reduction, p.sensitivity, p.smooth, p.mode);
    presets.noteFactory (index);
    noteLoaded();
}

void HushAudioProcessor::noteLoaded()
{
    for (int i = 0; i < numSound; ++i) loadedValues[(size_t) i] = params[(size_t) i]->getValue();
    loadedUnknown = false;
    ++presetCounter;
}

bool HushAudioProcessor::presetEdited() const
{
    if (loadedUnknown.load()) return true;
    for (int i = 0; i < numSound; ++i) if (std::abs (params[(size_t) i]->getValue() - loadedValues[(size_t) i]) > 0.004f) return true;
    return false;
}

juce::String HushAudioProcessor::presetLine() const
{
    return presets.line (currentPreset(), (int) factoryPresets().size(), [] (int i) { return juce::String (factoryPresets()[(size_t) i].name); });
}

void HushAudioProcessor::writePreset (juce::XmlElement& x) const
{
    for (int i : { (int) pReduction, (int) pSensitivity, (int) pSmooth })
        x.setAttribute (paramIds[i], (double) raw[(size_t) i]->load());
    x.setAttribute ("mode", raw[pMode]->load() > 0.5f ? 1 : 0);
}

void HushAudioProcessor::readPreset (const juce::XmlElement& x)
{
    applyValues ((float) x.getDoubleAttribute ("reduction", 0.6), (float) x.getDoubleAttribute ("sensitivity", 0.45),
                 (float) x.getDoubleAttribute ("smooth", 0.4), x.getIntAttribute ("mode", 1));
}

// ------------------------------------------------------------------ etat
void HushAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.removeProperty ("uiSize", nullptr);
    state.setProperty ("glow", glow, nullptr);
    state.setProperty ("footMode", footMode.load(), nullptr);
    state.removeProperty ("presetName", nullptr);
    state.setProperty ("currentPreset", currentPreset(), nullptr);
    presets.store (state);
    juce::String map, inv;
    for (int c = 0; c < 128; ++c)
        if (ccMap[(size_t) c].load() >= 0) map << c << ":" << paramIds[ccMap[(size_t) c].load()] << ";";
    for (int i = 0; i < numParams; ++i) inv << (invertExpr[i].load() ? "1" : "0");
    state.setProperty ("midiMap", map, nullptr);
    state.setProperty ("midiInvert", inv, nullptr);

    // empreinte du bruit (lecture seqlock)
    std::array<float, maxBins> tmp {};
    int nb = 0, fftN = 0;
    for (int tries = 0; tries < 50; ++tries)
    {
        const int s0 = profileSeq.load();
        if (s0 & 1) { juce::Thread::sleep (1); continue; }
        nb = profileBins.load(); fftN = profileFft.load();
        for (int k = 0; k < nb; ++k) tmp[(size_t) k] = profileCopy[(size_t) k];
        if (profileSeq.load() == s0) break;
    }
    if (nb > 0)
    {
        juce::MemoryBlock mb (tmp.data(), sizeof (float) * (size_t) nb);
        state.setProperty ("profile", mb.toBase64Encoding(), nullptr);
        state.setProperty ("profileFft", fftN, nullptr);
    }
    else
    {
        state.removeProperty ("profile", nullptr);
        state.removeProperty ("profileFft", nullptr);
    }
    if (auto xml = state.createXml()) { ownSize.save (*xml); copyXmlToBinary (*xml, destData); }
}

void HushAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml != nullptr) ownSize.load (*xml);
    if (xml == nullptr) return;
    auto state = juce::ValueTree::fromXml (*xml);
    if (! state.isValid()) return;
    glow = (float) state.getProperty ("glow", 1.0f);
    footMode.store ((int) state.getProperty ("footMode", 0));

    for (auto& c : ccMap) c.store (-1);
    for (auto& tok : juce::StringArray::fromTokens (state.getProperty ("midiMap", "").toString(), ";", ""))
    {
        const int cc = tok.upToFirstOccurrenceOf (":", false, false).getIntValue();
        const auto id = tok.fromFirstOccurrenceOf (":", false, false);
        for (int i = 0; i < numParams; ++i)
            if (id == paramIds[i] && cc >= 0 && cc < 128) ccMap[(size_t) cc].store (i);
    }
    const auto inv = state.getProperty ("midiInvert", "").toString();
    for (int i = 0; i < numParams && i < inv.length(); ++i) invertExpr[i].store (inv[i] == '1');

    const auto b64 = state.getProperty ("profile", "").toString();
    if (b64.isNotEmpty())
    {
        juce::MemoryBlock mb;
        if (mb.fromBase64Encoding (b64))
        {
            const int nb = juce::jmin ((int) (mb.getSize() / sizeof (float)), maxBins);
            const auto* f = static_cast<const float*> (mb.getData());
            profileSeq.fetch_add (1);
            for (int k = 0; k < nb; ++k) { profileCopy[(size_t) k] = f[k]; pendingProfile[(size_t) k] = f[k]; }
            profileBins.store (nb);
            profileFft.store ((int) state.getProperty ("profileFft", 512));
            profileSeq.fetch_add (1);
            pendingProfileBins.store (nb);
            pendingProfileFft.store ((int) state.getProperty ("profileFft", 512));
            pendingProfileReady.store (true);
        }
    }
    apvts.replaceState (state);
    const bool oldProject = ! state.hasProperty ("basePreset");       // d'avant les dossiers de presets : seul le nom etait garde
    const int cur = presets.restoreNamed (state, state.getProperty ("presetName", "Studio Clean").toString(), (int) factoryPresets().size(), [] (int i) { return juce::String (factoryPresets()[(size_t) i].name); });
    noteLoaded();
    if (cur == NineHandsPresets::editedIndex) loadedUnknown = true;
    else if (oldProject && cur < (int) factoryPresets().size())
    {
        const auto& p = factoryPresets()[(size_t) cur];
        loadedValues = { p.reduction, p.sensitivity, p.smooth, (float) p.mode };
    }
    if (auto* p = params[pLearn]) p->setValueNotifyingHost (0.0f);
}

juce::AudioProcessorEditor* HushAudioProcessor::createEditor() { return new HushAudioProcessorEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new HushAudioProcessor(); }
