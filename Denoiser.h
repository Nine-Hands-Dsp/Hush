#pragma once
// Hush (NINE HANDS | DSP) - debruiteur spectral temps reel.
//
// Principe : STFT (fenetre racine de Hann, recouvrement 75 %), estimation du bruit
// par bande de frequence, gain de Wiener a SNR a priori « decision-directed »
// (Ephraim-Malah), plancher de reduction, lissage en frequence et en temps.
//  - LEARN : moyenne de la puissance du bruit sur 1,5 s (empreinte figee).
//  - AUTO  : suivi continu du minimum de puissance par bande (fenetre de 3 s),
//            l'empreinte se met a jour seule dans les silences.
//  - HOLD  : on garde l'empreinte apprise.
// Aucune allocation dans le thread audio : tout est dimensionne dans prepare().

#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <vector>
#include <cmath>

namespace hush
{
struct Settings
{
    float reduction   = 0.6f;  // 0..1 -> profondeur maxi 0..-40 dB
    float sensitivity = 0.5f;  // 0..1 -> sur-estimation du bruit x0,6..x4
    float smooth      = 0.4f;  // 0..1 -> lissage anti « gazouillis »
    bool  autoMode    = true;  // true = AUTO, false = HOLD
};

class Denoiser
{
public:
    static constexpr int maxChannels = 2;

    void prepare (double sampleRate, int /*maxBlock*/)
    {
        sr = sampleRate;
        order = sampleRate > 66000.0 ? 10 : 9;          // 512 points jusqu'a 48 kHz, 1024 au-dela
        N = 1 << order;
        hop = N / 4;
        bins = N / 2 + 1;
        fft = std::make_unique<juce::dsp::FFT> (order);

        window.assign ((size_t) N, 0.0f);
        for (int i = 0; i < N; ++i)
            window[(size_t) i] = std::sqrt (0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) N));
        olaScale = 1.0f / ((float) N / (2.0f * (float) hop)); // somme des Hann a 75 % = 2

        for (auto& c : ch)
        {
            c.in.assign ((size_t) N, 0.0f);
            c.out.assign ((size_t) N, 0.0f);
            c.gPrev.assign ((size_t) bins, 1.0f);
            c.pPrev.assign ((size_t) bins, 0.0f);
            c.gSm.assign ((size_t) bins, 1.0f);
            c.pos = 0; c.hopCount = 0;
        }
        frame.assign ((size_t) N * 2, 0.0f);
        for (auto& sp : specs) sp.assign ((size_t) N * 2, 0.0f);
        power.assign ((size_t) bins, 0.0f);
        gain.assign ((size_t) bins, 1.0f);
        gTmp.assign ((size_t) bins, 1.0f);
        psm.assign ((size_t) bins, 0.0f);
        psmPrev.assign ((size_t) bins, 0.0f);
        subLen = juce::jmax (8, (int) std::round (0.25 * sr / (double) hop));   // sous-fenetres de 0,25 s
        subMins.assign ((size_t) (numSub * bins), 0.0f);
        subMinCur.assign ((size_t) bins, 0.0f);
        subCount = 0; subIdx = 0; warmup = 0;
        pmin.assign ((size_t) bins, 0.0f);
        learnSum.assign ((size_t) bins, 0.0f);
        noise.assign ((size_t) bins, 0.0f);
        if ((int) profile.size() != bins) { profile.assign ((size_t) bins, 0.0f); hasProfile = false; }
        trackerReady = 0;
        learning = false; learnFrames = 0;
        learnTarget = juce::jmax (8, (int) std::round (1.5 * sr / hop));
        learnProgress.store (0.0f);
    }

    int latency() const noexcept { return N; }
    int numBins() const noexcept { return bins; }
    int fftSize() const noexcept { return N; }

    /** Lance un apprentissage (thread audio). */
    void startLearn() noexcept
    {
        std::fill (learnSum.begin(), learnSum.end(), 0.0f);
        learnFrames = 0;
        learning = true;
        learnProgress.store (0.0001f);
    }
    bool isLearning() const noexcept { return learning; }
    std::atomic<float> learnProgress { 0.0f };   // 0 = rien, 0..1 = en cours
    std::atomic<int>   learnedCount  { 0 };       // incremente a chaque empreinte apprise

    /** Empreinte apprise (thread audio uniquement). */
    const std::vector<float>& getProfile() const noexcept { return profile; }
    bool profileValid() const noexcept { return hasProfile; }

    /** Charge une empreinte (thread audio), reechantillonnee si la taille de FFT differe. */
    void loadProfile (const float* data, int n, int srcFftSize)
    {
        if (n < 2 || bins < 2) return;
        // puissance par bande : on interpole sur l'axe des frequences et on corrige l'echelle (energie ~ N)
        const float scale = (float) N / (float) juce::jmax (1, srcFftSize);
        for (int k = 0; k < bins; ++k)
        {
            const float f = (float) k / (float) (bins - 1) * (float) (n - 1);
            const int i0 = juce::jlimit (0, n - 1, (int) f);
            const int i1 = juce::jmin (n - 1, i0 + 1);
            const float t = f - (float) i0;
            profile[(size_t) k] = (data[i0] * (1.0f - t) + data[i1] * t) * scale;
        }
        hasProfile = true;
        for (int k = 0; k < bins; ++k) pmin[(size_t) k] = profile[(size_t) k] / trackBias;
        for (int u = 0; u < numSub; ++u)
            for (int k = 0; k < bins; ++k) subMins[(size_t) (u * bins + k)] = pmin[(size_t) k];
        trackerReady = 1;
    }

    /** Oublie l'empreinte apprise (thread audio) : HOLD se comporte alors comme AUTO. */
    void clearProfile() noexcept { hasProfile = false; }

    void process (float* const* io, int numCh, int numSamples, const Settings& s) noexcept
    {
        set = s;
        numCh = juce::jmin (numCh, maxChannels);
        activeCh = numCh;
        for (int i = 0; i < numSamples; ++i)
        {
            bool frameDue = false;
            for (int c = 0; c < numCh; ++c)
            {
                auto& st = ch[(size_t) c];
                const float x = io[c][i];
                st.in[(size_t) st.pos] = x;
                io[c][i] = st.out[(size_t) st.pos];
                st.out[(size_t) st.pos] = 0.0f;
                st.pos = (st.pos + 1) % N;
                if (++st.hopCount == hop) { st.hopCount = 0; frameDue = true; }
            }
            if (frameDue)
                processFrames (numCh);
        }
    }

private:
    struct Chan
    {
        std::vector<float> in, out, gPrev, pPrev, gSm;
        int pos = 0, hopCount = 0;
    };

    void processFrames (int numCh) noexcept
    {
        // 1) analyse de tous les canaux, puissance moyenne pour l'estimation du bruit
        std::fill (power.begin(), power.end(), 0.0f);
        for (int c = 0; c < numCh; ++c)
        {
            auto& st = ch[(size_t) c];
            auto& spec = specs[(size_t) c];
            for (int i = 0; i < N; ++i)
                spec[(size_t) i] = st.in[(size_t) ((st.pos + i) % N)] * window[(size_t) i];
            std::fill (spec.begin() + N, spec.end(), 0.0f);
            fft->performRealOnlyForwardTransform (spec.data(), true);
            for (int k = 0; k < bins; ++k)
            {
                const float re = spec[(size_t) (2 * k)], im = spec[(size_t) (2 * k + 1)];
                power[(size_t) k] += (re * re + im * im) / (float) numCh;
            }
        }

        // 2) apprentissage
        if (learning)
        {
            for (int k = 0; k < bins; ++k) learnSum[(size_t) k] += power[(size_t) k];
            ++learnFrames;
            learnProgress.store ((float) learnFrames / (float) learnTarget);
            if (learnFrames >= learnTarget)
            {
                for (int k = 0; k < bins; ++k)
                {
                    profile[(size_t) k] = learnSum[(size_t) k] / (float) learnFrames;
                    pmin[(size_t) k] = profile[(size_t) k] / trackBias;
                    psm[(size_t) k] = profile[(size_t) k];
                }
                for (int u = 0; u < numSub; ++u)
                    for (int k = 0; k < bins; ++k) subMins[(size_t) (u * bins + k)] = pmin[(size_t) k];
                trackerReady = 1;
                hasProfile = true;
                learning = false;
                learnProgress.store (0.0f);
                learnedCount.fetch_add (1);
            }
        }

        // 3) suivi du minimum (statistiques de minimum, fenetre glissante ~3 s en sous-fenetres)
        //    on ignore le remplissage du tampon et le silence numerique (transport arrete)
        float total = 0.0f;
        for (int k = 0; k < bins; ++k) total += power[(size_t) k];
        if (warmup < N / hop) ++warmup;
        else if (total > 1.0e-9f) trackMinimum();

        // 4) estimation du bruit
        const bool useProfile = hasProfile && ! set.autoMode;
        for (int k = 0; k < bins; ++k)
            noise[(size_t) k] = useProfile ? profile[(size_t) k] : pmin[(size_t) k] * trackBias;

        // 5) gain par bande et resynthese
        const float overSub = juce::jmap (set.sensitivity, 0.6f, 4.0f);
        const float floorG  = juce::Decibels::decibelsToGain (-40.0f * set.reduction, -80.0f);
        const float alpha   = 0.90f + 0.085f * set.smooth;        // decision-directed
        const float relax   = 1.0f - 0.75f * set.smooth;          // vitesse de retombee du gain
        const int   fw      = 1 + (int) std::round (set.smooth * 2.0f); // lissage en frequence (bandes)

        for (int c = 0; c < numCh; ++c)
        {
            auto& st = ch[(size_t) c];
            auto& spec = specs[(size_t) c];
            for (int k = 0; k < bins; ++k)
            {
                const float re = spec[(size_t) (2 * k)], im = spec[(size_t) (2 * k + 1)];
                const float p = re * re + im * im;
                const float nk = juce::jmax (noise[(size_t) k] * overSub, 1.0e-12f);
                const float post = p / nk;
                const float prio = alpha * st.gPrev[(size_t) k] * st.gPrev[(size_t) k] * st.pPrev[(size_t) k] / nk
                                 + (1.0f - alpha) * juce::jmax (post - 1.0f, 0.0f);
                float g = prio / (1.0f + prio);
                gTmp[(size_t) k] = g;
                st.gPrev[(size_t) k] = g;
                st.pPrev[(size_t) k] = p;
            }
            for (int k = 0; k < bins; ++k)
            {
                float acc = 0.0f; int cnt = 0;
                for (int j = juce::jmax (0, k - fw); j <= juce::jmin (bins - 1, k + fw); ++j) { acc += gTmp[(size_t) j]; ++cnt; }
                float g = juce::jmax (acc / (float) cnt, floorG);
                float& gs = st.gSm[(size_t) k];
                gs = g > gs ? g : gs + relax * (g - gs);           // ouverture immediate, fermeture lissee
                gain[(size_t) k] = gs;
            }
            for (int k = 0; k < bins; ++k)
            {
                spec[(size_t) (2 * k)]     *= gain[(size_t) k];
                spec[(size_t) (2 * k + 1)] *= gain[(size_t) k];
            }
            fft->performRealOnlyInverseTransform (spec.data());
            for (int i = 0; i < N; ++i)
            {
                const int idx = (st.pos + i) % N;
                st.out[(size_t) idx] += spec[(size_t) i] * window[(size_t) i] * olaScale;
            }
        }
    }

    void trackMinimum() noexcept
    {
    for (int k = 0; k < bins; ++k)
    {
        float& ps = psm[(size_t) k];
        ps = trackerReady == 0 ? power[(size_t) k] : 0.92f * ps + 0.08f * power[(size_t) k];
        float& cur = subMinCur[(size_t) k];
        cur = subCount == 0 ? ps : juce::jmin (cur, ps);
    }
    if (++subCount >= subLen)
    {
        subCount = 0;
        for (int k = 0; k < bins; ++k)
        {
            subMins[(size_t) (subIdx * bins + k)] = subMinCur[(size_t) k];
            float m = subMinCur[(size_t) k];
            for (int u = 0; u < numSub; ++u) m = juce::jmin (m, subMins[(size_t) (u * bins + k)]);
            pmin[(size_t) k] = juce::jmax (m, 1.0e-12f);
        }
        subIdx = (subIdx + 1) % numSub;
    }
    else if (trackerReady == 0)
    {
        for (int k = 0; k < bins; ++k) pmin[(size_t) k] = juce::jmax (psm[(size_t) k], 1.0e-12f);
    }
    else
    {
        // un minimum plus bas que la fenetre entre tout de suite
        for (int k = 0; k < bins; ++k) pmin[(size_t) k] = juce::jmin (pmin[(size_t) k], juce::jmax (psm[(size_t) k], 1.0e-12f));
    }
    if (trackerReady == 0)
    {
        trackerReady = 1;
        for (int u = 0; u < numSub; ++u)
            for (int k = 0; k < bins; ++k) subMins[(size_t) (u * bins + k)] = psm[(size_t) k];
    }
    }

    double sr = 48000.0;
    int order = 9, N = 512, hop = 128, bins = 257, activeCh = 1;
    std::unique_ptr<juce::dsp::FFT> fft;
    std::vector<float> window, frame, power, gain, gTmp, psm, psmPrev, pmin, learnSum, noise, profile, subMins, subMinCur;
    static constexpr int numSub = 12;            // 12 x 0,25 s = fenetre de 3 s
    int subLen = 94, subCount = 0, subIdx = 0, warmup = 0;
    std::array<Chan, maxChannels> ch;
    std::array<std::vector<float>, maxChannels> specs;
    float olaScale = 0.5f;
    static constexpr float trackBias = 2.4f;
    Settings set;
    bool learning = false, hasProfile = false;
    int learnFrames = 0, learnTarget = 560, trackerReady = 0;
};
} // namespace hush
