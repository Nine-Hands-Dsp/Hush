#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "NHKnob.h"
#include "NineHandsMenu.h"
#include "NineHandsWindow.h"
#include "Layout.h"

class HushAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit HushAudioProcessorEditor (HushAudioProcessor&);
    ~HushAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void parentHierarchyChanged() override;
    void visibilityChanged() override;
    void mouseDown (const juce::MouseEvent&) override;

    // utilitaires communs aux commandes
    float k() const noexcept { return (float) getHeight() / Layout::H; }
    juce::Rectangle<int> unitsToPx (float cx, float cy, float w, float h) const;
    juce::Font uiFont (float unitsHeight) const;
    void showMenu (const juce::MouseEvent& e, int paramIndex);
    juce::PopupMenu buildContextMenu (int learnIdx = -1);
    void handleMenu (int result, int paramIndex);
    static juce::File settingsFile();
    void loadSettings();
    void saveSettings();
    int defaultSizeIdx = 0, settingsTick = 0;
    juce::Time settingsTime;
    void showPresetMenu (const juce::MouseEvent& e);
    void stepPreset (int dir);
    void showStatus (const juce::String& text);
    void triggerLearn();
    void askRepaint (juce::Rectangle<int> r);

    HushAudioProcessor& proc;
    NineHandsMenu::MenuLnf menuLnf;

    // ---- commandes
    struct Toggle;
    struct LearnButton;
    struct Footswitch;
    struct Pill;

private:
    void timerCallback() override;
    void rebuildCache();
    void useSoftwareRenderer();
    void applySize (int idx);
    void updateHostLock();
    juce::String statusFor (int paramIndex) const;

    juce::Image bg, toggleStrip, ledOn, ledGlow, learnGlow, learnOn;
    juce::Image knobCrown, knobCap, knobReflet, knobMarker;
    std::unique_ptr<juce::Drawable> hushLogo, nhLogo;
    juce::Image cache;
    juce::Typeface::Ptr tfMedium, tfBold;

    std::unique_ptr<nh::Knob> knobs[3];
    std::unique_ptr<Toggle> toggle;
    std::unique_ptr<LearnButton> learn;
    std::unique_ptr<Footswitch> foot;
    std::unique_ptr<Pill> pill;

    juce::ComponentBoundsConstrainer constrainer;
    NineHandsWindow::HostLock hostLock;

    // etat d'animation
    float ledLevel = 0.0f, drawnLed = -1.0f;
    float learnLevel = 0.0f;
    int   blinkTick = 0;
    float lastVals[HushAudioProcessor::numParams] {};
    int   lastMidiEvent = 0, lastLearnedEvent = 0, lastLearnedCount = 0;
    bool  wasLearning = false;
    int   learnRelease = 0;

    // anti-gel v2
    void* lastPeer = nullptr;
    int   resizeSettle = 1, scaleTick = 0, rendererTick = 0;
    float cacheScale = 0.0f;
    double lastPaintMs = 0.0, pendingAskMs = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HushAudioProcessorEditor)
};
