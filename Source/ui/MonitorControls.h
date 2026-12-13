#pragma once

#include "Widgets.h"
#include "../AppContext.h"

/** Curseur de volume 0–200 % : la 1re moitié va de 0 à 100 %, la 2e de 100 à 200 %. */
namespace volume200
{
inline float toGain (float slider)  { return slider <= 0.5f ? slider * 2.0f : 1.0f + (slider - 0.5f) * 2.0f; }
inline float toSlider (float gain)  { return gain <= 1.0f ? gain * 0.5f : 0.5f + (gain - 1.0f) * 0.5f; }
inline juce::String format (float slider) { return juce::String (juce::roundToInt (toGain (slider) * 100.0f)) + " %"; }
}

/**
    Réglages de l'écoute dans le casque : volume de ma voix, des sons, volume général,
    protection des oreilles (volume homogène + plafond). N'agit que sur ce que TU entends.
*/
class MonitorControls : public juce::Component, private juce::Timer
{
public:
    MonitorControls (AppContext&, bool withMeter);

    /** Relit les valeurs du moteur (si elles ont été changées ailleurs). */
    void refresh();
    static int heightFor (bool withMeter) { return (withMeter ? 50 : 0) + 4 * 70 + 48 + 34; }

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    static float ceilingToSlider (float db) { return juce::jlimit (0.0f, 1.0f, (db + 30.0f) / 30.0f); }
    static float sliderToCeiling (float v)  { return -30.0f + 30.0f * v; }

    AppContext& ctx;
    bool hasMeter;
    LevelMeter meter;
    juce::Rectangle<int> meterLabel, protectNote;
    std::unique_ptr<ParamSlider> voiceSlider, soundsSlider, masterSlider, ceilingSlider;
    PillButton protectButton { T ("Protection des oreilles : activée"), T ("Protection des oreilles : coupée"), Theme::green };
};

/** Panneau rapide ouvert depuis le bouton à côté de « M'écouter » dans l'en-tête. */
class MonitorPopup : public juce::Component
{
public:
    explicit MonitorPopup (AppContext&);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    AppContext& ctx;
    ListComboBox modeBox;
    MonitorControls controls;
};
