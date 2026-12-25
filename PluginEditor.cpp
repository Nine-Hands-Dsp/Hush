#include "PluginEditor.h"
#include "BinaryData.h"

namespace
{
const juce::Colour kWhite (236, 237, 238), kGrey (150, 154, 158), kBlue (70, 150, 255);
using P = HushAudioProcessor;

double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }

void setParam (juce::RangedAudioParameter* p, float v)
{
    if (p == nullptr) return;
    p->beginChangeGesture();
    p->setValueNotifyingHost (v);
    p->endChangeGesture();
}
} // namespace

// =====================================================================================
// Inverseur AUTO / HOLD (photos haut / milieu / bas, milieu ~55 ms pendant la bascule)
struct HushAudioProcessorEditor::Toggle : public juce::Component
{
    explicit Toggle (HushAudioProcessorEditor& e) : ed (e) { setRepaintsOnMouseActivity (false); }

    void paint (juce::Graphics& g) override
    {
        const auto& s = ed.toggleStrip;
        if (! s.isValid()) return;
        const int fh = s.getHeight() / 2;                       // 2 images : haut = AUTO, bas = HOLD
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (s, 0, 0, getWidth(), getHeight(), 0, juce::jmax (0, shown) * fh, s.getWidth(), fh);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) { ed.showMenu (e, P::pMode); return; }
        const int mode = e.position.y < getHeight() * 0.5f ? 0 : 1;   // haut = AUTO, bas = HOLD
        auto* p = ed.proc.param (P::pMode);
        setParam (p, p->convertTo0to1 ((float) mode));
    }

    void update()
    {
        const int target = ed.proc.param (P::pMode)->getValue() > 0.5f ? 1 : 0;
        if (target != shown) { shown = target; ed.askRepaint (getBoundsInParent()); }
    }

    HushAudioProcessorEditor& ed;
    int shown = -1;
};

// =====================================================================================
// Poussoir LEARN : s'allume en bleu pale pendant l'analyse
struct HushAudioProcessorEditor::LearnButton : public juce::Component
{
    explicit LearnButton (HushAudioProcessorEditor& e) : ed (e) {}

    float br() const { return Layout::learnR * ed.k(); }

    bool hitTest (int x, int y) override
    {
        return getLocalBounds().toFloat().getCentre().getDistanceFrom ({ (float) x, (float) y }) <= br();
    }

    // poussoir allume (bleu pale, a la maniere de l'anneau LED) en fondu pendant l'analyse
    void paint (juce::Graphics& g) override
    {
        const auto c = getLocalBounds().toFloat().getCentre();
        const float kk = ed.k();
        if (level > 0.002f && ed.learnOn.isValid())
        {
            g.setOpacity (juce::jlimit (0.0f, 1.0f, level));
            g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            const float w = Layout::learnOnW * kk, h = Layout::learnOnH * kk;
            g.drawImage (ed.learnOn, juce::Rectangle<float> (c.x - w * 0.5f, c.y - h * 0.5f, w, h));
            g.setOpacity (1.0f);
        }
        if (pressed)
        {
            const float r = br() * 0.62f;
            g.setColour (juce::Colours::black.withAlpha (0.28f));
            g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) { ed.showMenu (e, P::pLearn); return; }
        pressed = true;
        ed.triggerLearn();
        ed.askRepaint (getBoundsInParent());
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (! pressed) return;
        pressed = false;
        ed.askRepaint (getBoundsInParent());
    }

    HushAudioProcessorEditor& ed;
    float level = 0.0f, drawnLevel = -1.0f;
    bool pressed = false;
};

// =====================================================================================
// Footswitch (celui d'Echoflex) : bascule a l'appui, appui long 1 s = Learn
struct HushAudioProcessorEditor::Footswitch : public juce::Component
{
    explicit Footswitch (HushAudioProcessorEditor& e) : ed (e) {}

    float fr() const { return Layout::footR * ed.k(); }

    bool hitTest (int x, int y) override
    {
        return getLocalBounds().toFloat().getCentre().getDistanceFrom ({ (float) x, (float) y }) <= fr();
    }

    void paint (juce::Graphics& g) override
    {
        if (! pressed) return;
        const auto c = getLocalBounds().toFloat().getCentre();
        const float r = fr() * 0.98f;
        g.setColour (juce::Colours::black.withAlpha (0.25f));
        g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) { ed.showMenu (e, P::pOn); return; }
        pressed = true; longDone = false; downMs = nowMs();
        auto* p = ed.proc.param (P::pOn);
        setParam (p, p->getValue() > 0.5f ? 0.0f : 1.0f);      // bascule des l'appui
        ed.askRepaint (getBoundsInParent());
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (! pressed) return;
        pressed = false;
        ed.askRepaint (getBoundsInParent());
    }

    void update()
    {
        if (pressed && ! longDone && nowMs() - downMs > 1000.0)
        {
            longDone = true;
            auto* p = ed.proc.param (P::pOn);
            setParam (p, p->getValue() > 0.5f ? 0.0f : 1.0f);  // annule la bascule de l'appui
            ed.triggerLearn();
        }
    }

    HushAudioProcessorEditor& ed;
    bool pressed = false, longDone = false;
    double downMs = 0.0;
};

// =====================================================================================
// Pastille : fleches toujours affichees ; entre elles, le nom du preset au repos, la ligne d'etat pendant les reglages
struct HushAudioProcessorEditor::Pill : public juce::Component
{
    explicit Pill (HushAudioProcessorEditor& e) : ed (e) {}

    void paint (juce::Graphics& g) override
    {
        const float kk = ed.k();
        auto r = getLocalBounds().toFloat();             // l'ecran en plastique noir est dans le fond
        const float fontU = 17.0f;                       // texte du preset legerement reduit
        const float aw = 34.0f * kk, tri = 5.0f * kk;
        for (int sgn : { -1, 1 })
        {
            const float ax = sgn < 0 ? r.getX() + aw * 0.5f : r.getRight() - aw * 0.5f;
            const float ay = r.getCentreY();
            juce::Path p;
            p.addTriangle (ax + sgn * tri, ay, ax - sgn * tri * 0.75f, ay - tri, ax - sgn * tri * 0.75f, ay + tri);
            g.setColour (hover == sgn ? juce::Colours::white : kGrey);
            g.fillPath (p);
        }
        g.setColour (juce::Colour (228, 230, 232));
        g.setFont (ed.uiFont (fontU));
        g.drawFittedText (statusShown() ? status : line, r.reduced (aw, 0).toNearestInt(), juce::Justification::centred, 1, 0.6f);
    }

    bool statusShown() const { return holdTicks > 0 && status.isNotEmpty(); }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const float aw = 34.0f * ed.k();
        const int h = e.position.x < aw ? -1 : (e.position.x > getWidth() - aw ? 1 : 0);
        if (h != hover) { hover = h; ed.askRepaint (getBoundsInParent()); }
    }
    void mouseExit (const juce::MouseEvent&) override { if (hover != 0) { hover = 0; ed.askRepaint (getBoundsInParent()); } }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) { ed.showMenu (e, -1); return; }
        if (holdTicks > 0) { holdTicks = 0; ed.askRepaint (getBoundsInParent()); }       // la ligne d'etat ne bloque pas les clics
        const float aw = 34.0f * ed.k();
        if (e.position.x < aw) ed.stepPreset (-1);
        else if (e.position.x > getWidth() - aw) ed.stepPreset (1);
        else ed.showPresetMenu();
    }

    void show (const juce::String& s)
    {
        status = s;
        holdTicks = 75;     // ~2,5 s a 30 Hz
        ed.askRepaint (getBoundsInParent());
    }

    void update (const juce::String& presetLine, bool presetLoaded)
    {
        const bool was = statusShown();
        if (presetLoaded) holdTicks = 0;                 // preset charge : son nom tout de suite
        else if (holdTicks > 0) --holdTicks;
        if (statusShown() != was || presetLine != line)
        {
            line = presetLine;
            ed.askRepaint (getBoundsInParent());
        }
    }

    HushAudioProcessorEditor& ed;
    juce::String status, line;
    int holdTicks = 0, hover = 0;
};

// =====================================================================================
HushAudioProcessorEditor::HushAudioProcessorEditor (HushAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      tfMedium (juce::Typeface::createSystemTypefaceFor (BinaryData::Arial_ttf, BinaryData::Arial_ttfSize)),
      tfBold   (tfMedium)
{
    menuLnf.f = { juce::Typeface::createSystemTypefaceFor (BinaryData::PoppinsRegular_ttf, BinaryData::PoppinsRegular_ttfSize),
                  juce::Typeface::createSystemTypefaceFor (BinaryData::PoppinsMedium_ttf,  BinaryData::PoppinsMedium_ttfSize),
                  juce::Typeface::createSystemTypefaceFor (BinaryData::PoppinsBold_ttf,    BinaryData::PoppinsBold_ttfSize) };
    proc.glow = (float) NineHandsGlow::percent (JucePlugin_Name) / 100.0f;       // Glow : commun a toutes les fenetres
    setOpaque (true);
    auto img = [] (const char* d, int s) { return juce::ImageCache::getFromMemory (d, s); };
    bg          = img (BinaryData::background_png,   BinaryData::background_pngSize);
    toggleStrip = img (BinaryData::switch_strip_png, BinaryData::switch_strip_pngSize);
    ledOn       = img (BinaryData::led_on_png,       BinaryData::led_on_pngSize);
    ledGlow     = img (BinaryData::led_glow_png,     BinaryData::led_glow_pngSize);
    learnGlow   = img (BinaryData::learn_glow_png,   BinaryData::learn_glow_pngSize);
    learnOn     = img (BinaryData::learn_on_png,     BinaryData::learn_on_pngSize);
    knobCrown   = img (BinaryData::knob_couronne_png,   BinaryData::knob_couronne_pngSize);
    knobCap     = img (BinaryData::knob_centre_png,     BinaryData::knob_centre_pngSize);
    knobReflet  = img (BinaryData::knob_reflet_png,     BinaryData::knob_reflet_pngSize);
    knobMarker  = img (BinaryData::knob_indicateur_png, BinaryData::knob_indicateur_pngSize);
    hushLogo = juce::Drawable::createFromImageData (BinaryData::HushLogoWhite_svg, BinaryData::HushLogoWhite_svgSize);
    nhLogo   = juce::Drawable::createFromImageData (BinaryData::NineHandsLogoWhite_svg, BinaryData::NineHandsLogoWhite_svgSize);

    for (int i = 0; i < 3; ++i)
    {
        // calques Knobsmith : couronne, centre et indicateur tournent ; reflet fixe masque par couronne + centre
        nh::Knob::Layers L;
        L.crown = knobCrown;
        L.cap = knobCap;
        L.marker = knobMarker;
        L.highlight = knobReflet;
        nh::Knob::Style st;
        st.maskHighlight = true;
        knobs[i] = std::make_unique<nh::Knob> (*proc.param (i), L, st);
        const int idx = i;
        knobs[i]->onRightClick = [this, idx] (const juce::MouseEvent& e) { showMenu (e, idx); };
        addAndMakeVisible (*knobs[i]);
    }
    toggle = std::make_unique<Toggle> (*this); addAndMakeVisible (*toggle);
    learn  = std::make_unique<LearnButton> (*this); addAndMakeVisible (*learn);
    foot   = std::make_unique<Footswitch> (*this); addAndMakeVisible (*foot);
    pill   = std::make_unique<Pill> (*this); addAndMakeVisible (*pill);

    for (int i = 0; i < P::numParams; ++i) lastVals[i] = proc.param (i)->getValue();
    lastMidiEvent = proc.midiEvent.load();
    lastLearnedEvent = proc.learnedEvent.load();
    lastLearnedCount = proc.learnedCount();
    ledLevel = proc.param (P::pOn)->getValue() > 0.5f ? 1.0f : 0.0f;

    const int minW = juce::roundToInt (Layout::defaultH * Layout::W / Layout::H);
    const int maxW = juce::roundToInt (Layout::maxH * Layout::W / Layout::H);
    setResizable (true, true);
    setResizeLimits (minW, Layout::defaultH, maxW, Layout::maxH);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) Layout::W / (double) Layout::H);
    hostLock.setLimits (minW, Layout::defaultH, maxW, Layout::maxH);
    pill->line = proc.presetLine(); lastPresetCounter = proc.presetCounter.load();
    setWindowHeight (sizeHeight (NineHandsWindow::openIndex (JucePlugin_Name, proc.uiSizeIdx.load(), numSizes)));
    startTimerHz (30);
}

HushAudioProcessorEditor::~HushAudioProcessorEditor()
{
    juce::PopupMenu::dismissAllActiveMenus();
    stopTimer();
}

juce::Rectangle<int> HushAudioProcessorEditor::unitsToPx (float cx, float cy, float w, float h) const
{
    const float kk = k();
    return juce::Rectangle<float> ((cx - w * 0.5f) * kk, (cy - h * 0.5f) * kk, w * kk, h * kk).toNearestInt();
}

juce::Font HushAudioProcessorEditor::uiFont (float unitsHeight) const
{
    auto tf = tfMedium;
    juce::FontOptions o = tf != nullptr ? juce::FontOptions (tf) : juce::FontOptions();
    return juce::Font (o.withPointHeight (unitsHeight * k()));
}

void HushAudioProcessorEditor::setWindowHeight (int h)
{
    h = juce::jlimit (Layout::defaultH, Layout::maxH, h);
    setSize (juce::roundToInt ((float) h * Layout::W / Layout::H), h);
    hostLock.enforce();
}

void HushAudioProcessorEditor::resized()
{
    for (int i = 0; i < 3; ++i)
        knobs[i]->setBounds (unitsToPx (Layout::knobX[i], Layout::knobY, Layout::knobBox, Layout::knobBox));
    const auto* sb = Layout::switchBox;
    toggle->setBounds (unitsToPx ((sb[0] + sb[2]) * 0.5f, (sb[1] + sb[3]) * 0.5f, sb[2] - sb[0], sb[3] - sb[1]));
    learn->setBounds (unitsToPx (Layout::learnX, Layout::learnY, Layout::learnOnW * 1.1f, Layout::learnOnH * 1.1f));
    foot->setBounds (unitsToPx (Layout::fsX, Layout::fsY, Layout::footR * 2.2f, Layout::footR * 2.2f));
    pill->setBounds (unitsToPx ((Layout::screenX0 + Layout::screenX1) * 0.5f, (Layout::screenY0 + Layout::screenY1) * 0.5f,
                               Layout::screenX1 - Layout::screenX0, Layout::screenY1 - Layout::screenY0));
    resizeSettle = cache.isValid() ? 3 : 1;
}

void HushAudioProcessorEditor::parentHierarchyChanged()
{
    useSoftwareRenderer();
    hostLock.track (*this);
}

void HushAudioProcessorEditor::visibilityChanged()
{
    useSoftwareRenderer();
    if (isShowing()) repaint();
}

void HushAudioProcessorEditor::useSoftwareRenderer()
{
   #if JUCE_WINDOWS
    if (auto* peer = getPeer())
    {
        const auto engines = peer->getAvailableRenderingEngines();
        int idx = engines.indexOf ("Software Renderer");
        if (idx < 0) idx = 0;
        if (peer->getCurrentRenderingEngine() != idx) peer->setCurrentRenderingEngine (idx);
    }
   #endif
}

void HushAudioProcessorEditor::askRepaint (juce::Rectangle<int> r)
{
    if (pendingAskMs <= 0.0) pendingAskMs = nowMs();
    repaint (r);
}

// ------------------------------------------------------------------------------ dessin
void HushAudioProcessorEditor::rebuildCache()
{
    const float scale = juce::jmax (1.0f, juce::Component::getApproximateScaleFactorForComponent (this));
    const int w = juce::roundToInt (getWidth() * scale), h = juce::roundToInt (getHeight() * scale);
    if (w <= 0 || h <= 0) return;
    juce::Image img (juce::Image::ARGB, w, h, true);
    {
        juce::Graphics g (img);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (bg, juce::Rectangle<float> (0, 0, (float) w, (float) h));

        // serigraphie vectorielle (Arial, comme la maquette), dans le repere 617,5 x 900
        // positions = maquette Hush_Mockup_Design_v001 (x gauche, ligne de base), / 2, y - 1,59
        const float u = (float) h / Layout::H;
        const juce::Colour minMax (0xffbabcbe);
        auto font = [&] (float size, float trackingEm)
        {
            juce::FontOptions o = tfMedium != nullptr ? juce::FontOptions (tfMedium) : juce::FontOptions();
            juce::Font f (o.withPointHeight (size * u));
            if (trackingEm > 0.0f) f = f.withExtraKerningFactor (trackingEm * size * u / f.getHeight());
            return f;
        };
        auto text = [&] (const juce::String& s, float x, float baseline, float size, juce::Colour col, float tracking = 0.0f, float rotation = 0.0f)
        {
            juce::Graphics::ScopedSaveState ss (g);
            g.setFont (font (size, tracking));
            g.setColour (col);
            g.addTransform (juce::AffineTransform::rotation (rotation).translated (x * u, baseline * u));
            g.drawSingleLineText (s, 0, 0);
        };
        auto mk = [] (float px) { return px * 0.5f; };              // px maquette -> unites
        auto my = [] (float py) { return (py - 1.59f) * 0.5f; };
        text ("reduction",   mk (162.14f), my (178.56f), 22.5f, kWhite, 0.1f);
        text ("sensitivity", mk (495.22f), my (178.56f), 22.5f, kWhite, 0.1f);
        text ("smooth",      mk (870.22f), my (178.56f), 22.5f, kWhite, 0.1f);
        for (float x : { 138.04f, 478.04f, 818.04f })   text ("min", mk (x), my (528.65f), 15.0f, minMax);
        for (float x : { 360.29f, 700.29f, 1040.29f })  text ("max", mk (x), my (528.65f), 15.0f, minMax);
        text ("auto",  mk (206.07f), my (1144.94f), 20.0f, kWhite);
        text ("hold",  mk (207.19f), my (1401.58f), 20.0f, kWhite);
        text ("learn", mk (945.53f), my (1144.94f), 20.0f, kWhite);
        text ("out", mk (96.27f),   my (1042.69f), 20.0f, kWhite, 0.0f, -juce::MathConstants<float>::halfPi);
        text ("in",  mk (1137.98f), my (999.32f),  20.0f, kWhite, 0.0f,  juce::MathConstants<float>::halfPi);

        // graduations (inchangees) autour des potards
        g.setColour (kGrey);
        for (int i = 0; i < 3; ++i)
        {
            const float x = Layout::knobX[i], y = Layout::knobY, rr = Layout::knobR;
            const float R1 = rr + 7.0f, R2 = rr + 15.0f;
            for (int t = 0; t < 11; ++t)
            {
                const float a = juce::degreesToRadians (-135.0f + 27.0f * (float) t - 90.0f);
                const bool major = t == 0 || t == 5 || t == 10;
                const float r2 = major ? R2 : R1 + 5.0f;
                g.drawLine ((x + R1 * std::cos (a)) * u, (y + R1 * std::sin (a)) * u,
                            (x + r2 * std::cos (a)) * u, (y + r2 * std::sin (a)) * u, (major ? 2.0f : 1.75f) * u);
            }
        }

        // logos vectoriels : .hush. noise reduction (Hush_Logo_v002) et NINE HANDS | DSP
        auto drawLogo = [&] (juce::Drawable* d, const float* r)
        {
            if (d == nullptr) return;
            d->drawWithin (g, juce::Rectangle<float> (r[0] * u, r[1] * u, (r[2] - r[0]) * u, (r[3] - r[1]) * u),
                           juce::RectanglePlacement::centred, 1.0f);
        };
        drawLogo (hushLogo.get(), Layout::hushLogo);
        drawLogo (nhLogo.get(), Layout::nhLogo);
    }
    cache = img;
    cacheScale = scale;
}

void HushAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff121315));
    const auto b = getLocalBounds().toFloat();
    if (cache.isValid()) g.drawImage (cache, b);
    else if (bg.isValid()) g.drawImage (bg, b);

    const float kk = k();
    const float gl = proc.glow;
    if (learn != nullptr && learn->level > 0.002f && learnGlow.isValid())
    {
        g.setOpacity (juce::jlimit (0.0f, 1.0f, learn->level * gl));
        g.drawImage (learnGlow, juce::Rectangle<float> (Layout::learnGlowBox[0] * kk, Layout::learnGlowBox[1] * kk,
                                                        Layout::learnGlowBox[2] * kk, Layout::learnGlowBox[3] * kk));
    }
    if (ledLevel > 0.002f)
    {
        if (ledGlow.isValid())
        {
            g.setOpacity (juce::jlimit (0.0f, 1.0f, ledLevel * gl));
            g.drawImage (ledGlow, juce::Rectangle<float> (Layout::ledGlowBox[0] * kk, Layout::ledGlowBox[1] * kk,
                                                          Layout::ledGlowBox[2] * kk, Layout::ledGlowBox[3] * kk));
        }
        g.setOpacity (juce::jlimit (0.0f, 1.0f, ledLevel));
        const float s = Layout::ledOnSize * kk;
        g.drawImage (ledOn, juce::Rectangle<float> (Layout::ledX * kk - s * 0.5f, Layout::ledY * kk - s * 0.5f, s, s));
    }
    g.setOpacity (1.0f);
    lastPaintMs = nowMs();
    pendingAskMs = 0.0;
}

// ------------------------------------------------------------------------------ timer
void HushAudioProcessorEditor::timerCallback()
{
    // anti-gel : peer / moteur de rendu
    auto* peer = getPeer();
    void* peerId = peer != nullptr ? peer->getNativeHandle() : nullptr;
    if (peerId != lastPeer)
    {
        lastPeer = peerId;
        useSoftwareRenderer();
        repaint();
    }
    else if (++rendererTick >= 30) { rendererTick = 0; useSoftwareRenderer(); }
    hostLock.track (*this);
    sizeKeeper.tick (*this, getHeight(), [this] { return sizeHeight (NineHandsWindow::openIndex (JucePlugin_Name, proc.uiSizeIdx.load(), numSizes)); }, [this] (int h) { setWindowHeight (h); });

    if (pendingAskMs > 0.0 && isShowing() && nowMs() - pendingAskMs > 1500.0)
    {
        lastPeer = nullptr;
        useSoftwareRenderer();
        pendingAskMs = nowMs();
        repaint();
    }

    if (++scaleTick >= 8)
    {
        scaleTick = 0;
        const float s = juce::jmax (1.0f, juce::Component::getApproximateScaleFactorForComponent (this));
        if (std::abs (s - cacheScale) > 0.01f && resizeSettle == 0) resizeSettle = 1;
    }
    if (resizeSettle > 0 && --resizeSettle == 0) { rebuildCache(); askRepaint (getLocalBounds()); }

    // Glow choisi dans une autre fenetre : relu toutes les ~3 s
    if (++settingsTick >= 90)
    {
        settingsTick = 0;
        const float gl = (float) NineHandsGlow::percent (JucePlugin_Name) / 100.0f;
        if (std::abs (gl - proc.glow) > 0.001f) { proc.glow = gl; drawnLed = -1.0f; learn->drawnLevel = -1.0f; repaint(); }
    }

    // apprentissage
    const float lp = proc.learnProgress();
    const bool learning = lp > 0.0f;
    if (learning) showStatus ("LEARNING NOISE  " + juce::String (juce::roundToInt (lp * 100.0f)) + " %");
    if (proc.learnedCount() != lastLearnedCount)
    {
        lastLearnedCount = proc.learnedCount();
        showStatus ("NOISE PROFILE LEARNED");
    }
    wasLearning = learning;

    // MIDI Learn
    const int armed = proc.armedParam();
    if (armed >= 0) showStatus (juce::String (juce::CharPointer_UTF8 ("MIDI LEARN \xc2\xb7 ")) + P::paramNames[armed]);
    if (proc.learnedEvent.load() != lastLearnedEvent)
    {
        lastLearnedEvent = proc.learnedEvent.load();
        const int lp2 = proc.lastLearnedParam.load();
        if (lp2 >= 0)
            showStatus ("MIDI CC " + juce::String (proc.lastLearnedCC.load()) + juce::String (juce::CharPointer_UTF8 (" \xc2\xb7 ")) + P::paramNames[lp2]);
    }

    // valeurs -> ligne d'etat
    //   (plus de 2 réglages qui bougent dans la même image = changement de preset : on garde le nom du preset)
    int nhChanged = 0, nhLast = -1;
    for (int i = 0; i < P::numParams; ++i)
    {
        const float v = proc.param (i)->getValue();
        if (std::abs (v - lastVals[i]) > 0.002f)
        {
            lastVals[i] = v;
            if (i != P::pLearn) { ++nhChanged; nhLast = i; }
        }
    }
    const int pc = proc.presetCounter.load();
    const bool loaded = pc != lastPresetCounter; lastPresetCounter = pc;
    if (nhLast >= 0 && nhChanged <= 2 && ! learning && ! loaded) showStatus (statusFor (nhLast));

    // LED : allumee si l'effet est actif, clignote pendant l'apprentissage
    ++blinkTick;
    float ledTarget = proc.param (P::pOn)->getValue() > 0.5f ? 1.0f : 0.0f;
    if (learning) ledTarget = (blinkTick / 4) % 2 == 0 ? 1.0f : 0.15f;
    ledLevel += (ledTarget - ledLevel) * (ledTarget > ledLevel ? 0.45f : 0.28f);
    if (std::abs (ledTarget - ledLevel) < 0.002f) ledLevel = ledTarget;
    if (std::abs (ledLevel - drawnLed) > 0.002f)
    {
        drawnLed = ledLevel;
        const float kk = k();
        askRepaint (juce::Rectangle<float> (Layout::ledGlowBox[0] * kk, Layout::ledGlowBox[1] * kk,
                                            Layout::ledGlowBox[2] * kk, Layout::ledGlowBox[3] * kk).toNearestInt().expanded (2));
    }

    // anneau LEARN
    const float lt = learning ? 1.0f : 0.0f;
    learn->level += (lt - learn->level) * (lt > learn->level ? 0.45f : 0.28f);
    if (std::abs (lt - learn->level) < 0.002f) learn->level = lt;
    if (std::abs (learn->level - learn->drawnLevel) > 0.002f)
    {
        learn->drawnLevel = learn->level;
        const float kk = k();
        askRepaint (juce::Rectangle<float> (Layout::learnGlowBox[0] * kk, Layout::learnGlowBox[1] * kk,
                                            Layout::learnGlowBox[2] * kk, Layout::learnGlowBox[3] * kk).toNearestInt().expanded (2));
    }

    // relache du parametre Learn (front montant deja vu par le thread audio)
    if (auto* lpar = proc.param (P::pLearn); lpar->getValue() > 0.5f)
    {
        if (++learnRelease >= 3) { learnRelease = 0; setParam (lpar, 0.0f); }
    }
    else learnRelease = 0;

    toggle->update();
    foot->update();

    pill->update (proc.presetLine(), loaded);
}

juce::String HushAudioProcessorEditor::statusFor (int i) const
{
    const float v = proc.param (i)->getValue();
    switch (i)
    {
        case P::pReduction:   return "REDUCTION  " + juce::String (juce::roundToInt (v * 100.0f)) + " %";
        case P::pSensitivity: return "SENSITIVITY  " + juce::String (juce::roundToInt (v * 100.0f)) + " %";
        case P::pSmooth:      return "SMOOTH  " + juce::String (juce::roundToInt (v * 100.0f)) + " %";
        case P::pMode:        return v > 0.5f ? "MODE  HOLD" : "MODE  AUTO";
        case P::pOn:          return v > 0.5f ? "HUSH  ON" : "BYPASS";
        default:              return {};
    }
}

// message bref a la place du nom, meme si un preset vient d'etre charge ou enregistre
void HushAudioProcessorEditor::say (const juce::String& text)
{
    showStatus (text);
    lastPresetCounter = proc.presetCounter.load();
}

void HushAudioProcessorEditor::showStatus (const juce::String& text)
{
    if (pill != nullptr) pill->show (text);
}

void HushAudioProcessorEditor::triggerLearn()
{
    setParam (proc.param (P::pLearn), 1.0f);
    showStatus ("LEARNING NOISE  0 %");
}

void HushAudioProcessorEditor::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) showMenu (e, -1);
}

// ------------------------------------------------------------------------------ menus (design d'Octopus)
namespace
{
const juce::Colour kHushBlue (140, 190, 255);   // bleu pale de Hush
const char* displayName (int i)
{
    static const char* n[] = { "Reduction", "Sensitivity", "Smooth", "Auto/Hold", "Bypass", "Learn" };
    return n[i];
}
int controlIcon (int i)
{
    if (i == P::pMode) return NineHandsMenu::icoSwitch;
    if (i == P::pOn || i == P::pLearn) return NineHandsMenu::icoSwitch;
    return NineHandsMenu::icoKnob;
}
}

juce::PopupMenu HushAudioProcessorEditor::buildContextMenu (int pi)
{
    using namespace NineHandsMenu;
    juce::PopupMenu m;
    m.setLookAndFeel (&menuLnf);
    const int armed = proc.armedParam();
    if (pi >= 0)
    {
        // clic droit sur une commande : 4 lignes
        const int cc = proc.ccFor (pi);
        addHeader (m, menuLnf.f, controlIcon (pi), kHushBlue, displayName (pi),
                   cc >= 0 ? "MIDI: CC " + juce::String (cc) : juce::String ("MIDI: Not Assigned"));
        m.addItem (1, "MIDI Learn: " + juce::String (displayName (pi)), true, armed == pi);
        m.addItem (2, "Clear MIDI: " + juce::String (displayName (pi)), cc >= 0);
        m.addItem (61, "Cancel MIDI Learn", armed >= 0);
        return m;
    }

    // 1. en-tete
    addHeader (m, menuLnf.f, icoPedal, kHushBlue, "Hush", "Noise Reduction  v" + juce::String (JucePlugin_VersionString));

    // 2. presets
    juce::PopupMenu factory;
    addFactoryItems (factory);
    m.addSubMenu ("Factory Presets", factory);
    userPresets.add (m, proc.currentPreset());
    m.addSeparator();

    // 3. reglages propres a Hush
    juce::PopupMenu settings;
    settings.addSectionHeader ("Noise Profile");
    addItem (settings, 80, "Learn Noise Profile (1.5 s)", icoGate);
    settings.addItem (81, "Clear Learned Profile", proc.hasProfile());
    m.addSubMenu ("Settings", settings);
    m.addSeparator();

    // 4. MIDI
    juce::PopupMenu midi;
    midi.addSectionHeader ("MIDI Learn");
    const int order[] = { P::pReduction, P::pSensitivity, P::pSmooth, P::pMode, P::pLearn, P::pOn };
    for (int i : order)
    {
        const int cc = proc.ccFor (i);
        const juce::String t ("Learn: " + juce::String (displayName (i)) + " (" + (cc >= 0 ? "CC " + juce::String (cc) : juce::String ("Not Assigned")) + ")");
        if (i == P::pOn) addItem (midi, 50 + i, t, icoSwitch, true, armed == i);
        else midi.addItem (50 + i, t, true, armed == i);
    }
    midi.addSeparator();
    midi.addItem (61, "Cancel MIDI Learn", armed >= 0);
    midi.addItem (60, "Clear All MIDI Assignments");
    midi.addSeparator();
    NineHandsWindow::addMidiFootswitchMode (midi, proc.footMode.load() == 0);
    midi.addSeparator();
    midi.addSectionHeader ("Expression Pedal");
    bool inv = true;
    for (int i = 0; i <= P::pSmooth; ++i) inv = inv && proc.invertExpr[i].load();
    midi.addItem (70, "Invert Pedal Direction", true, inv);
    m.addSubMenu ("MIDI", midi);
    m.addSeparator();

    // 5. taille
    const char* labels[numSizes] = { "60 %", "75 %", "100 %" };
    m.addSubMenu ("Plugin Size", NineHandsWindow::sizeMenu (JucePlugin_Name, numSizes, labels, Layout::heights, getHeight()));

    // 6. halo des lumieres (LED, poussoir learn) : 25 / 50 / 75 / 100 %
    m.addSubMenu ("Glow Intensity", NineHandsWindow::glowMenu (juce::roundToInt (proc.glow * 100.0f)));
    return m;
}

void HushAudioProcessorEditor::handleMenu (int r, int pi)
{
    auto& pr = proc;
    if (r <= 0 || userPresets.handle (r)) return;
    if (r == 1) { pr.armMidiLearn (pr.armedParam() == pi ? -1 : pi); return; }
    if (r == 2) { pr.forgetMidi (pi); showStatus ("MIDI CLEARED"); return; }
    if (r == NineHandsWindow::idLatch || r == NineHandsWindow::idMomentary) { pr.footMode.store (r == NineHandsWindow::idMomentary ? 1 : 0); return; }
    int inst = pr.uiSizeIdx.load();
    if (const int sz = NineHandsWindow::handleSize (r, JucePlugin_Name, numSizes, inst); sz >= 0) { pr.uiSizeIdx = inst; setWindowHeight (sizeHeight (sz)); return; }
    if (const int pc = NineHandsWindow::handleGlow (r, JucePlugin_Name))
    {
        pr.glow = (float) pc / 100.0f;
        drawnLed = -1.0f; learn->drawnLevel = -1.0f;
        say ("Glow  " + juce::String (pc) + " %");
        repaint();
        return;
    }
    if (r >= 50 && r < 50 + P::numParams) { const int i = r - 50; pr.armMidiLearn (pr.armedParam() == i ? -1 : i); return; }
    if (r == 60) { for (int i = 0; i < P::numParams; ++i) pr.forgetMidi (i); showStatus ("MIDI CLEARED"); return; }
    if (r == 61) { pr.armMidiLearn (-1); return; }
    if (r == 70)
    {
        bool inv = true;
        for (int i = 0; i <= P::pSmooth; ++i) inv = inv && pr.invertExpr[i].load();
        for (int i = 0; i <= P::pSmooth; ++i) pr.invertExpr[i].store (! inv);
        return;
    }
    if (r == 80) { triggerLearn(); return; }
    if (r == 81) { pr.requestClearProfile(); showStatus ("NOISE PROFILE CLEARED"); return; }
    if (r >= 100 && r < 100 + (int) P::factoryPresets().size()) pr.applyFactoryPreset (r - 100);
}

void HushAudioProcessorEditor::showMenu (const juce::MouseEvent& e, int pi)
{
    juce::ignoreUnused (e);
    auto m = buildContextMenu (pi);
    juce::Component::SafePointer<HushAudioProcessorEditor> safe (this);
    // menu libre (fenetre au-dessus du plugin, comme sur toutes les pedales), ouvert a l endroit du clic
    m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(),
                     [safe, pi] (int r) { if (safe != nullptr) safe->handleMenu (r, pi); });
}

void HushAudioProcessorEditor::addFactoryItems (juce::PopupMenu& m) const
{
    const auto& fp = P::factoryPresets();
    for (int i = 0; i < (int) fp.size(); ++i)
        NineHandsMenu::addItem (m, 100 + i, juce::String (i + 1) + ". " + fp[(size_t) i].name, NineHandsMenu::icoDot, true, proc.currentPreset() == i);
}

void HushAudioProcessorEditor::showPresetMenu()
{
    juce::PopupMenu m;
    m.setLookAndFeel (&menuLnf);
    NineHandsMenu::addHeader (m, menuLnf.f, NineHandsMenu::icoPreset, kHushBlue, "Presets", proc.presetLine());
    addFactoryItems (m);
    m.addSeparator();
    userPresets.add (m, proc.currentPreset());
    juce::Component::SafePointer<HushAudioProcessorEditor> safe (this);
    m.showMenuAsync (NineHandsWindow::centredOn (m, menuLnf, pill->getScreenBounds()),
                     [safe] (int r) { if (safe != nullptr) safe->handleMenu (r, -1); });
}

void HushAudioProcessorEditor::stepPreset (int dir)       // presets d'usine, puis ceux du dossier
{
    userPresets.step (dir, proc.currentPreset(), (int) P::factoryPresets().size(), [this] (int i) { proc.applyFactoryPreset (i); });
}
