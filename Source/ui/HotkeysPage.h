#pragma once

#include "Widgets.h"
#include "../AppContext.h"

/**
    Page « Raccourcis » : clavier AZERTY dessiné avec les touches déjà prises (colorées
    selon le type d'action), et liste de tous les raccourcis pour les modifier / supprimer.
*/
class HotkeysPage : public juce::Component, private juce::AsyncUpdater
{
public:
    explicit HotkeysPage (AppContext&);
    ~HotkeysPage() override;

    /** À appeler quand les raccourcis ont changé (reconstruit l'affichage en différé). */
    void bindingsChanged() { triggerAsyncUpdate(); }

    void paint (juce::Graphics&) override;
    void resized() override;
    void visibilityChanged() override { if (isVisible()) triggerAsyncUpdate(); }

    /** Couleur associée à une action (effet = sa couleur, son = violet, général = vert…). */
    static juce::Colour colourFor (AppContext&, const juce::String& action);

private:
    class KeyboardView;
    class BindingRow;

    void handleAsyncUpdate() override;
    void rebuildList();
    void rebuildAddBox();
    void setKeyFilter (int vk);

    AppContext& ctx;
    std::unique_ptr<KeyboardView> keyboard;
    juce::Rectangle<int> keyboardPanel, listPanel, legendArea, listHeaderArea;

    int keyFilter = 0;   // 0 = toutes les touches
    juce::TextButton showAllButton;

    ListComboBox addBox;
    juce::StringArray addActions;
    std::unique_ptr<HotkeyButton> addHotkey;

    juce::Viewport listViewport;
    juce::Component listHolder;
    juce::OwnedArray<BindingRow> rows;
};
