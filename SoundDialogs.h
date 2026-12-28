#pragma once

#include "Widgets.h"
#include "SoundboardPage.h"

/** Champ de durée : « 0,20 s ». Accepte 0,2 · 0.2 · 1:05. Flèches haut et bas pour ajuster. */
class TimeField : public juce::TextEditor
{
public:
    explicit TimeField (const juce::String& name);
    void setSeconds (double s);
    double getSeconds() const { return value; }
    std::function<void (double)> onCommit;
    bool keyPressed (const juce::KeyPress&) override;
    void focusLost (FocusChangeType) override;
    /** « 1:05 », « 0,2 s »… → secondes ; négatif si ce n'est pas une durée. */
    static double parse (juce::String);
private:
    void commit();
    double value = 0.0;
};

/** « Découpe et fondus » : tout s'essaie au casque ; rien ne change avant « Appliquer ». */
class TrimDialog : public Dialog, private juce::Timer
{
public:
    TrimDialog (AppContext&, juce::String key, std::function<void()> onApplied);
    ~TrimDialog() override;
protected:
    void layout (juce::Rectangle<int>) override;
    void paintContent (juce::Graphics&) override;
    bool mayClose() override;
private:
    enum Hearing { nothing = 0, original, selection };
    void timerCallback() override;
    void hear (Hearing);
    void edited();
    void fromField (int field, double seconds);
    AppContext& ctx;
    const juce::String key;
    std::function<void()> onApplied;
    SoundOptions o;
    Hearing hearing = nothing;
    bool applied = false;
    double length = 0.0;
    WaveEditor wave { true };
    juce::OwnedArray<TimeField> fields;
    FlatButton hearOriginal, hearSelection;
    FlatButton* reset = nullptr;
    juce::Rectangle<int> area, axis, labels, summary;
};

/** Choisir des sons dans la bibliothèque (pour une playlist, un pack…). */
class PickSoundsDialog : public Dialog
{
public:
    PickSoundsDialog (AppContext&, const juce::String& title, const juce::StringArray& ticked,
                      std::function<juce::String (int)> okText, std::function<void (juce::StringArray)> onOk);
    ~PickSoundsDialog() override;
    bool keyPressed (const juce::KeyPress&) override;
protected:
    void layout (juce::Rectangle<int>) override;
    void paintContent (juce::Graphics&) override;
private:
    struct Rows;
    void filter();
    void ticksChanged();
    AppContext& ctx;
    std::function<juce::String (int)> okText;
    std::function<void (juce::StringArray)> onOk;
    juce::StringArray ticked, shown;
    SearchField search { T ("Rechercher un son") };
    std::unique_ptr<Rows> rows;
    juce::Viewport viewport;
    FlatButton all;
    FlatButton* ok = nullptr;
};

/** Aperçu d'un pack reçu, avant d'importer quoi que ce soit. */
class ImportPackDialog : public Dialog, private juce::Timer
{
public:
    /** Vérifie le fichier en arrière-plan, puis ouvre l'aperçu (ou dit pourquoi le pack est refusé). */
    static void open (AppContext&, const juce::File&, std::function<void (juce::StringArray newKeys, juce::StringArray newLists)> onDone);
    ImportPackDialog (AppContext&, packs::Pack, std::function<void (juce::StringArray, juce::StringArray)> onDone);
    ~ImportPackDialog() override;
protected:
    void layout (juce::Rectangle<int>) override;
    void paintContent (juce::Graphics&) override;
    bool mayClose() override;
private:
    void timerCallback() override { repaint(); }
    void start();
    void finished (const packs::Result&);
    int toImport() const;
    AppContext& ctx;
    packs::Pack pack;
    std::function<void (juce::StringArray, juce::StringArray)> onDone;
    ListComboBox folder, twins;
    Switch hotkeys { T ("Importer les raccourcis libres") };
    juce::StringArray folders;
    FlatButton* ok = nullptr;
    juce::Rectangle<int> area;
    /** Partagé avec le fil qui importe. */
    struct Work { std::atomic<bool> cancelled { false }; std::atomic<double> progress { 0.0 }; };
    std::shared_ptr<Work> work;
};

/** Nom et contenu d'un pack à envoyer, puis choix du fichier. */
class ExportPackDialog : public Dialog, private juce::Timer
{
public:
    ExportPackDialog (AppContext&, packs::Export);
protected:
    void layout (juce::Rectangle<int>) override;
    void paintContent (juce::Graphics&) override;
    bool mayClose() override { return ! busy; }
private:
    void timerCallback() override { repaint(); }
    void save();
    AppContext& ctx;
    packs::Export what;
    int sounds = 0, bound = 0;
    juce::int64 bytes = 0;
    juce::TextEditor name;
    Switch hotkeys { T ("Joindre mes raccourcis") };
    FlatButton* ok = nullptr;
    juce::Rectangle<int> area;
    bool busy = false;
    std::shared_ptr<double> progress = std::make_shared<double> (0.0);
    std::unique_ptr<juce::FileChooser> chooser;
};

/** Recadrage carré d'une image, pour un son ou un profil. */
class CropDialog : public Dialog
{
public:
    /** Choisit un fichier, le lit en arrière-plan, puis ouvre le recadrage. */
    static void choose (juce::Component& owner, AppContext&, std::function<void (juce::Image, juce::Rectangle<float>)> onDone);
    CropDialog (juce::Image, std::function<void (juce::Image, juce::Rectangle<float>)> onDone);
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;
protected:
    void layout (juce::Rectangle<int>) override;
    void paintContent (juce::Graphics&) override;
private:
    void keepInside();
    float side() const { return (float) juce::jmin (image.getWidth(), image.getHeight()) / scale; }        // côté du carré, en pixels de l'image
    juce::Image image;
    std::function<void (juce::Image, juce::Rectangle<float>)> onDone;
    ParamSlider zoom;
    float scale = 1.0f;
    juce::Point<float> centre, grabbed;
    juce::Rectangle<int> frame;
};

/** « Paramètres de lecture ». */
class PlaybackDialog : public Dialog
{
public:
    PlaybackDialog (AppContext&, std::function<void()> onHistoryCleared);
protected:
    void layout (juce::Rectangle<int>) override;
    void paintContent (juce::Graphics&) override;
private:
    struct Row { juce::String title, note; juce::Component* control; juce::Rectangle<int> area; };
    AppContext& ctx;
    juce::OwnedArray<Switch> switches;
    ListComboBox again;
    FlatButton clear;
    std::vector<Row> rows;
};

/** Ce qui s'est passé pendant un ajout de fichiers. */
class ImportReportDialog : public Dialog
{
public:
    ImportReportDialog (const SoundLibrary::Import&, std::function<void()> addTwins);
protected:
    void layout (juce::Rectangle<int>) override;
private:
    struct List : juce::Component
    {
        struct Line { juce::String text; int level; juce::Colour colour; };
        std::vector<Line> lines;
        void paint (juce::Graphics&) override;
    } list;
    juce::Viewport viewport;
};

/** Petit panneau : les sons en cours, chacun avec sa progression et son arrêt. */
class ActiveSounds : public juce::Component, private juce::Timer
{
public:
    explicit ActiveSounds (AppContext&);
    /** Ouvre le panneau au-dessus de `anchor` (coordonnées écran). */
    static void open (juce::Component& window, AppContext&, juce::Rectangle<int> anchor);
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override;
    struct Row { juce::String key, detail; bool priv = false, waiting = false; SoundPlayer::Ticket ticket = 0; float progress = 0.0f; };
    std::vector<Row> read() const;
    AppContext& ctx;
    std::vector<Row> rows;
    juce::OwnedArray<FlatButton> stops;
    FlatButton all { T ("Tout arrêter"), icons::Ui::stop, FlatButton::Look::hot };
    static constexpr int kMaxRows = 8;
};
