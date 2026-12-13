#include "MonitorControls.h"

MonitorControls::MonitorControls (AppContext& c, bool withMeter) : ctx (c), hasMeter (withMeter)
{
    auto& e = ctx.engine;

    voiceSlider = std::make_unique<ParamSlider> (T ("Ma voix"), T ("Muet"), "200 %", volume200::format, Theme::green, 0.5f);
    voiceSlider->setMarker (0.5f, "100 %");
    voiceSlider->onChange = [this] (float v)
    {
        ctx.engine.monitorVoiceVolume = volume200::toGain (v);
        ctx.settings.set ("monitor.voiceVol", volume200::toGain (v));
    };
    addAndMakeVisible (*voiceSlider);

    soundsSlider = std::make_unique<ParamSlider> (T ("Sons de la soundboard"), T ("Muet"), "200 %", volume200::format, Theme::green, 0.5f);
    soundsSlider->setMarker (0.5f, "100 %");
    soundsSlider->onChange = [this] (float v)
    {
        ctx.engine.monitorSoundsVolume = volume200::toGain (v);
        ctx.settings.set ("monitor.soundsVol", volume200::toGain (v));
    };
    addAndMakeVisible (*soundsSlider);

    masterSlider = std::make_unique<ParamSlider> (T ("Volume général de l'écoute"), T ("Muet"), T ("Fort"), nullptr, Theme::green, 0.8f);
    masterSlider->onChange = [this] (float v)
    {
        ctx.engine.monitorVolume = v;
        ctx.settings.set ("monitor.volume", v);
    };
    addAndMakeVisible (*masterSlider);

    ceilingSlider = std::make_unique<ParamSlider> (T ("Volume max (rien ne dépasse)"), T ("Très bas"), T ("Sans limite"),
        [] (float v) { return juce::String (juce::roundToInt (sliderToCeiling (v))) + " dB"; },
        Theme::green, ceilingToSlider (-6.0f));
    ceilingSlider->onChange = [this] (float v)
    {
        ctx.engine.monitorCeilingDb = sliderToCeiling (v);
        ctx.settings.set ("monitor.ceiling", sliderToCeiling (v));
    };
    addAndMakeVisible (*ceilingSlider);

    protectButton.onClick = [this]
    {
        ctx.engine.monitorProtect = protectButton.getToggleState();
        ctx.settings.set ("monitor.protect", protectButton.getToggleState());
        ceilingSlider->setAlpha (protectButton.getToggleState() ? 1.0f : 0.4f);
        ceilingSlider->setEnabled (protectButton.getToggleState());
        repaint();
    };
    addAndMakeVisible (protectButton);

    if (hasMeter)
    {
        addAndMakeVisible (meter);
        startTimerHz (30);
    }

    juce::ignoreUnused (e);
    refresh();
}

void MonitorControls::refresh()
{
    auto& e = ctx.engine;
    auto setIfDifferent = [] (ParamSlider& s, float v) { if (std::abs (s.getValue() - v) > 0.001f) s.setValue (v); };
    setIfDifferent (*voiceSlider,   volume200::toSlider (e.monitorVoiceVolume.load()));
    setIfDifferent (*soundsSlider,  volume200::toSlider (e.monitorSoundsVolume.load()));
    setIfDifferent (*masterSlider,  e.monitorVolume.load());
    setIfDifferent (*ceilingSlider, ceilingToSlider (e.monitorCeilingDb.load()));

    const bool protect = e.monitorProtect.load();
    if (protectButton.getToggleState() != protect)
        protectButton.setToggleState (protect, juce::dontSendNotification);
    ceilingSlider->setAlpha (protect ? 1.0f : 0.4f);
    ceilingSlider->setEnabled (protect);
}

void MonitorControls::timerCallback()
{
    meter.pushPeak (ctx.engine.monitorEnabled.load() ? ctx.engine.takeMonitorPeak() : 0.0f);
}

void MonitorControls::paint (juce::Graphics& g)
{
    if (hasMeter)
    {
        g.setColour (Theme::textDim);
        g.setFont (Theme::font (12.0f, true));
        g.drawText (ctx.engine.monitorEnabled.load() ? T ("DANS TON CASQUE") : T ("DANS TON CASQUE  (écoute coupée)"),
                    meterLabel, juce::Justification::centredLeft);
    }

    drawWrappedText (g, protectButton.getToggleState()
                            ? T ("Les passages trop forts sont baissés automatiquement et rien ne dépasse le volume max.")
                            : T ("Aucune limite : un son trop fort arrivera tel quel dans ton casque."),
                     protectNote, Theme::font (12.5f), protectButton.getToggleState() ? Theme::textDim : Theme::orange);
}

void MonitorControls::resized()
{
    auto r = getLocalBounds();
    if (hasMeter)
    {
        meterLabel = r.removeFromTop (20);
        meter.setBounds (r.removeFromTop (12));
        r.removeFromTop (18);
    }
    voiceSlider->setBounds (r.removeFromTop (62));   r.removeFromTop (8);
    soundsSlider->setBounds (r.removeFromTop (62));  r.removeFromTop (8);
    masterSlider->setBounds (r.removeFromTop (62));  r.removeFromTop (12);
    protectButton.setBounds (r.removeFromTop (38));  r.removeFromTop (6);
    protectNote = r.removeFromTop (34);
    ceilingSlider->setBounds (r.removeFromTop (62));
}

//==============================================================================
MonitorPopup::MonitorPopup (AppContext& c) : ctx (c), controls (c, true)
{
    modeBox.addItem (T ("Ma voix avec l'effet (ce que les autres entendent)"), 1);
    modeBox.addItem (T ("Ma voix sans effet"), 2);
    modeBox.setSelectedId (ctx.engine.monitorMode.load() == AudioEngine::rawVoice ? 2 : 1, juce::dontSendNotification);
    modeBox.onChange = [this]
    {
        const int mode = modeBox.getSelectedId() == 2 ? AudioEngine::rawVoice : AudioEngine::withEffect;
        ctx.engine.monitorMode = mode;
        ctx.settings.set ("monitor.mode", mode);
    };
    addAndMakeVisible (modeBox);
    addAndMakeVisible (controls);
    setSize (400, 24 + 30 + 20 + 34 + 18 + MonitorControls::heightFor (true) + 20);
}

void MonitorPopup::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().reduced (20, 16);
    drawSectionTitle (g, r, T ("Ce que j'entends"), T ("N'agit que sur ton casque, pas sur ce que les autres entendent."));
}

void MonitorPopup::resized()
{
    auto r = getLocalBounds().reduced (20, 16);
    r.removeFromTop (24 + 30);
    modeBox.setBounds (r.removeFromTop (34));
    r.removeFromTop (18);
    controls.setBounds (r);
}
