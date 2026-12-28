#pragma once

#include "Widgets.h"
#include "../AppContext.h"

/**
    Page « Raccourcis » : clavier AZERTY, pavé numérique et souris, avec les touches déjà prises colorées selon
    l'action ; dessous, les commandes (générales, voix, sons) et leurs touches.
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
    std::unique_ptr<juce::ComponentTraverser> createKeyboardFocusTraverser() override { return std::make_unique<NoAutoFocusTraverser>(); }

    static juce::Colour colourFor (const juce::String& action);
    static icons::Ui iconFor (const juce::String& action);

private:
    class KeyboardView;
    class Row;
    enum Family { general = 0, voices, sounds };

    void handleAsyncUpdate() override;
    void rebuildList();
    void setKeyFilter (int vk);
    void edit (const juce::String& action);
    juce::StringArray actionsOf (Family, bool onlyBound) const;

    AppContext& ctx;
    std::unique_ptr<KeyboardView> keyboard;
    FlatButton suggest { T ("Proposer F7 à F10"), icons::Ui::keyboard };
    FlatButton add { T ("Ajouter une action"), icons::Ui::plus, FlatButton::Look::primary };
    FlatButton more { {}, icons::Ui::more };
    FlatButton clearFilter { T ("Tout afficher"), icons::Ui::close, FlatButton::Look::ghost };
    Segments family;
    int keyFilter = 0;                     // 0 = toutes les touches
    juce::Rectangle<int> titleArea, listTitle, listPanel;
    juce::String listName, note;

    juce::Viewport viewport;
    juce::Component holder;
    juce::OwnedArray<Row> rows;

    friend class AddActionDialog;
};
