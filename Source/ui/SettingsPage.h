#pragma once

#include "Widgets.h"
#include "../AppContext.h"

/** Page « Réglages » : périphériques audio, écoute de soi, raccourcis généraux, aide. */
class SettingsPage : public juce::Component
{
public:
    explicit SettingsPage (AppContext&);
    ~SettingsPage() override;

    /** Ouvre les périphériques enregistrés (ou ceux par défaut). Appelé au démarrage. */
    void openSavedDevices();
    void sync();

    void resized() override;

private:
    class Content;
    std::unique_ptr<Content> content;
    juce::Viewport viewport;
};
