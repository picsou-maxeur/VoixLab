#pragma once

#include "Widgets.h"
#include "../audio/CustomChain.h"

/**
    Éditeur de « Mon effet » : la liste des effets de base, chacun avec ses curseurs, un interrupteur,
    monter / descendre / retirer ; en bas « Ajouter un effet » (avec des modèles tout prêts)
    et « Importer depuis OBS ».
*/
class ChainEditor : public juce::Component
{
public:
    ChainEditor (Effect& fx, juce::Colour colour);
    ~ChainEditor() override;

    /** Un réglage a changé (à sauvegarder). */
    std::function<void()> onEdited;
    /** La hauteur idéale a changé (brique ajoutée / retirée). */
    std::function<void()> onLayoutChanged;
    /** Message à afficher (import OBS…). */
    std::function<void (const juce::String&, bool warning)> onMessage;

    int getIdealHeight (int width) const;
    /** Relit la chaîne de l'effet (voix appliquée, annulée…). */
    void refresh();

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct BrickView;
    void rebuild();
    void edit (const std::function<void (chain::Desc&)>& change);
    void showAddMenu();
    void importObs();
    void applyObsSource (const chain::ObsSource&);

    Effect& fx;
    CustomEffectApi& api;
    juce::Colour colour;
    juce::OwnedArray<BrickView> views;
    FlatButton addButton { T ("Ajouter un effet"), icons::Ui::plus, FlatButton::Look::chosen };
    FlatButton obsButton { T ("Importer depuis OBS"), icons::Ui::download };
    std::unique_ptr<juce::FileChooser> chooser;
    juce::String emptyText;
};
