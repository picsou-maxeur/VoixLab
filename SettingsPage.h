#pragma once

#include "Widgets.h"
#include "../AppContext.h"

/** Une rubrique des Réglages : son titre, ses boutons en haut à droite et son contenu. */
class SettingsSection : public juce::Component
{
public:
    explicit SettingsSection (AppContext& c, juce::String t) : title (std::move (t)), ctx (c) { setTitle (title); setFocusContainerType (FocusContainerType::focusContainer); }
    /** ~30 fois par seconde, quand elle est à l'écran. */
    virtual void sync() {}
    /** Elle vient de s'ouvrir, ou les périphériques ont changé. */
    virtual void refresh() {}
    virtual void hidden() {}
    /** Un fichier qu'elle sait ouvrir (sauvegarde). */
    virtual void openFile (const juce::File&) {}
    /** Hauteur qu'il lui faut (au moins celle de la page à 1280 × 800). */
    virtual int idealHeight (int width) const { juce::ignoreUnused (width); return 514; }
    /** Boutons du titre, de droite à gauche. */
    std::vector<FlatButton*> tools;
    const juce::String title;

protected:
    AppContext& ctx;
};

/** Dessins communs aux rubriques. */
namespace settingsui
{
/** Carte avec son pictogramme et son titre. */
void card (juce::Graphics&, juce::Rectangle<int>, icons::Ui, const juce::String& title);
/** Pastille colorée (« OK », « En cours », « Indisponible »). Renvoie sa largeur. right : alignée à droite. */
float pill (juce::Graphics&, const juce::String& text, juce::Rectangle<float> area, juce::Colour, bool right = false);

/** Ligne « titre, explication, interrupteur ». Un clic n'importe où sur la ligne la bascule. */
class OptionRow : public juce::Component
{
public:
    OptionRow (juce::String title, juce::String note, std::function<void (bool)> onChange);
    void set (bool on) { sw.setToggleState (on, juce::dontSendNotification); }
    bool get() const { return sw.getToggleState(); }
    void setNote (const juce::String& n) { if (n != note) { note = n; repaint(); } }
    void paint (juce::Graphics&) override;
    void resized() override { sw.setBounds (getWidth() - 46, (getHeight() - 40) / 2, 52, 40); }
    void mouseUp (const juce::MouseEvent& e) override { if (isEnabled() && ! e.mouseWasDraggedSinceMouseDown() && contains (e.getPosition())) sw.triggerClick(); }
    void enablementChanged() override { sw.setEnabled (isEnabled()); repaint(); }
    static constexpr int height = 56;
private:
    juce::String title, note;
    Switch sw;
};
}

std::unique_ptr<SettingsSection> makeAudioSection (AppContext&);
std::unique_ptr<SettingsSection> makeLookSection (AppContext&);
std::unique_ptr<SettingsSection> makeProfilesSection (AppContext&);
std::unique_ptr<SettingsSection> makeMiniSection (AppContext&);
std::unique_ptr<SettingsSection> makeDiagnosticSection (AppContext&);
std::unique_ptr<SettingsSection> makeBackupSection (AppContext&);
std::unique_ptr<SettingsSection> makeUpdateSection (AppContext&);

/** Prend cette sortie vers l'appel. Si ce n'est pas un câble virtuel connu, demande d'abord : ta voix pourrait sortir dans des
    haut-parleurs. « C'est mon câble » est retenu. done : appelé dans tous les cas, une fois décidé. */
void askCable (AppContext&, const juce::String& output, std::function<void()> done);

/** Au démarrage : dit comment s'est terminée une restauration, ou propose d'annuler celle qui s'est arrêtée au milieu.
    Renvoie true si quelque chose s'affiche. */
bool showRestoreReport (AppContext&);

/** Page « Réglages » : une rubrique à la fois, choisie à gauche. Les rubriques se construisent à leur première ouverture. */
class SettingsPage : public juce::Component
{
public:
    explicit SettingsPage (AppContext&);
    ~SettingsPage() override;

    /** « audio », « apparence », « profils », « mini », « diagnostic », « sauvegardes », « maj ». */
    void open (const juce::String& section);
    void openBackup (const juce::File& f) { open ("sauvegardes"); if (auto* s = sections[current]) s->openFile (f); }
    void sync();
    /** Les périphériques ont changé (ou un réglage a été modifié ailleurs) : relit tout. */
    void refresh();
    /** « À propos de VoixLab ». */
    void showAbout();

    void paint (juce::Graphics&) override;
    void resized() override;
    std::unique_ptr<juce::ComponentTraverser> createKeyboardFocusTraverser() override { return std::make_unique<NoAutoFocusTraverser>(); }

private:
    struct Entry { const char* id; const char* name; icons::Ui icon; std::unique_ptr<SettingsSection> (*make) (AppContext&); };
    static const std::vector<Entry>& entries();
    class Menu;
    void show (int index);

    AppContext& ctx;
    std::unique_ptr<Menu> menu;
    FlatButton assistant { T ("Assistant audio"), icons::Ui::wand }, about { T ("À propos de VoixLab"), icons::Ui::info, FlatButton::Look::ghost };
    juce::OwnedArray<SettingsSection> sections;
    juce::Viewport viewport;
    int current = -1;
    juce::Rectangle<int> side, titleArea;
};
