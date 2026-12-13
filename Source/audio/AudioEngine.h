#pragma once

#include "VoiceEngine.h"
#include "Soundboard.h"
#include "MonitorBridge.h"
#include "UiSounds.h"

/**
    Le cœur audio de l'appli. Trois périphériques indépendants, chacun à son propre rythme :

      MICRO (entrée seule, son fil)
        canal du micro -> effet de voix -> limiteur ──VoiceBridge──> SORTIE CABLE (son fil)
                                         │                            + soundboard -> CABLE Input -> Discord
                                         └──pont──>  CASQUE (son fil) <──pont── soundboard

    Pourquoi le micro est séparé de la sortie (v1.8.1) : le micro et CABLE ont deux horloges
    différentes. Ouverts ensemble (périphérique « combiné » de JUCE), les petits décalages se
    traduisaient par des micro-trous et des paquets perdus, régulièrement : la voix sonnait
    « robot » / basse qualité. Chaque pont (DriftBridge) absorbe les irrégularités et la dérive
    d'horloge, et accepte même deux fréquences différentes. La voix est traitée dans le fil du
    micro : un seul pont vers CABLE, et un seul vers le casque (latence d'écoute minimale).
*/
class AudioEngine : private juce::AudioIODeviceCallback,
                    private juce::ChangeListener,
                    private juce::Timer
{
public:
    AudioEngine();
    ~AudioEngine() override;

    VoiceEngine voice;
    SoundPlayer sounds;
    UiSoundPlayer uiSounds;      // sons de l'interface + réécoute du test de voix (jamais vers CABLE)

    // --- « Tester ma voix » : enregistre ce que les autres entendent, puis le rejoue dans ton casque ---
    enum VoiceTestState { testIdle = 0, testRecording = 1, testReady = 2 };
    void startVoiceTest (double seconds);
    void cancelVoiceTest() { testState = testIdle; }
    int getVoiceTestState() const { return testState.load(); }
    float getVoiceTestProgress() const;
    /** Rejoue l'enregistrement terminé. Renvoie false s'il n'y a pas de sortie possible pour le rejouer. */
    bool playVoiceTest();

    // --- Périphériques (thread interface) ---
    juce::StringArray getDeviceTypeNames();
    juce::String getPreferredDeviceType();
    juce::String getDeviceType() const { return deviceTypeName; }
    void setDeviceType (const juce::String& typeName);

    juce::StringArray getInputNames();
    juce::StringArray getOutputNames();
    juce::String getDefaultInputName();
    juce::String getDefaultOutputName();

    /** Ouvre micro + sortie principale (deux périphériques séparés). Renvoie un message d'erreur, vide si OK.
        bufferSize s'applique à la sortie (CABLE) ; le micro garde la taille de son pilote (la plus sûre). */
    juce::String openMain (const juce::String& inputName, const juce::String& outputName, int bufferSize);
    /** Ouvre (ou ferme si nom vide) le périphérique du casque. */
    juce::String openMonitor (const juce::String& outputName);

    /** Problème en cours avec les périphériques (ex. micro débranché, en attente), vide si tout va bien.
        VoixLab rouvre tout seul les périphériques choisis dès qu'ils reviennent (rebranchement, sortie de veille),
        et ne bascule JAMAIS sur les haut-parleurs par défaut. */
    juce::String getDeviceProblem() const { return deviceProblem; }
    juce::String getMonitorProblem() const { return monSlot.problem; }
    /** Appelé (thread interface) quand VoixLab a fermé / rouvert un périphérique tout seul. */
    std::function<void()> onDevicesChanged;
    /** Appelé juste avant d'ouvrir un périphérique (0 = sortie, 1 = micro, 2 = casque) : écran de chargement. */
    std::function<void (int kind, const juce::String& name)> onOpening;
    /** Vérifie maintenant (appelé aussi toutes les 2 s et à chaque changement de périphériques). */
    void checkDevices();

    /** Tests : ajoute un type de périphérique (faux périphériques) et le sélectionne. */
    void addDeviceTypeForTests (std::unique_ptr<juce::AudioIODeviceType> forInput,
                                std::unique_ptr<juce::AudioIODeviceType> forMain,
                                std::unique_ptr<juce::AudioIODeviceType> forMonitor);

    juce::String getCurrentInputName() const;
    juce::String getCurrentOutputName() const;
    juce::String getCurrentMonitorName() const;
    /** Micro ET sortie actifs (ou sortie active si aucun micro n'est choisi). */
    bool isMainRunning() const;
    bool isOutputRunning() const;
    bool isInputRunning() const;
    bool isMonitorRunning() const;
    /** Fréquence du moteur (celle de la sortie CABLE). */
    double getSampleRate() const;
    double getInputSampleRate() const;
    int getBufferSize() const;
    juce::Array<int> getAvailableBufferSizes() const;

    // --- Micro ---
    /** 0 = auto, 1 = gauche, 2 = droite, 3 = mélange des deux (voir vdsp::MicChannelPicker). */
    std::atomic<int> micChannelMode { 0 };
    /** Ce que le mode auto a choisi : 0 = mélange, 1 = gauche, 2 = droite ; -1 = micro mono. */
    int getMicChannelInUse() const { return micChannelInUse.load(); }

    /** Télémétrie du pont micro (tests / diagnostic). */
    int getVoiceUnderruns() const { return voiceUnderruns.load(); }
    void setVoiceMarginMsForTests (double ms) { voiceBridge.setExtraMarginMs (ms); }
    void setVoiceTargetShapeForTests (double f, double c) { voiceBridge.setTargetShape (f, c); }
    void setVoiceAdaptiveForTests (double minMs, double stepMs, double maxMs) { voiceBridge.setAdaptiveMargin (minMs, stepMs, maxMs); }
    double getVoiceMarginMsForTests() const { return voiceBridge.getAdaptiveMarginMsForTests(); }

    // --- Écoute de soi ---
    enum MonitorMode { withEffect = 0, rawVoice = 1 };
    std::atomic<bool>  monitorEnabled { false };
    std::atomic<int>   monitorMode    { withEffect };
    std::atomic<float> monitorVolume  { 0.8f };   // volume général de l'écoute (0 … 1)
    std::atomic<bool>  monitorSounds  { true };
    std::atomic<float> monitorVoiceVolume  { 1.0f };   // 0 … 2 (200 %)
    std::atomic<float> monitorSoundsVolume { 1.0f };   // 0 … 2 (200 %)
    std::atomic<bool>  monitorProtect      { true };   // protection des oreilles
    std::atomic<float> monitorCeilingDb    { -6.0f };  // plafond (dB)

    // --- Niveaux pour les vu-mètres (crêtes, lues puis remises à zéro par l'UI) ---
    float takeInputPeak()   { return inPeak.exchange (0.0f); }
    float takeOutputPeak()  { return outPeak.exchange (0.0f); }
    float takeMonitorPeak() { return monPeak.exchange (0.0f); }
    /** Crête de la voix (avec effet) depuis le dernier appel : pour les petites animations de l'interface. */
    float getVoiceLevelForUi() { return voicePeakUi.exchange (0.0f); }
    /** Vu-mètre du volume (Naturel…) : crête de la voix AVANT limiteur (peut dépasser 1), et plus forte
        réduction du limiteur (gain linéaire, 1 = aucune) depuis le dernier appel. */
    float takeVoiceSendPeak()   { return voiceSendPeak.exchange (0.0f); }
    float takeLimiterGain()     { return limiterGainUi.exchange (1.0f); }

private:
    // Sortie principale (CABLE) : voix reçue du pont + soundboard
    void audioDeviceIOCallbackWithContext (const float* const* inputs, int numInputs,
                                           float* const* outputs, int numOutputs,
                                           int numSamples,
                                           const juce::AudioIODeviceCallbackContext&) override;
    void audioDeviceAboutToStart (juce::AudioIODevice*) override;
    void audioDeviceStopped() override { sounds.clearAll(); }

    void changeListenerCallback (juce::ChangeBroadcaster*) override { checkDevices(); }
    void timerCallback() override { checkDevices(); }
    juce::String openInputInternal (const juce::String& inputName);
    juce::String openOutputInternal (const juce::String& outputName, int bufferSize);
    juce::String openMonitorInternal (const juce::String& outputName);

    /** Un périphérique surveillé (micro, sortie CABLE, casque). La surveillance est basée sur le TEMPS
        (pas sur le nombre de vérifications : les messages de changement arrivent par rafales, deux
        vérifications à 1 ms d'écart ne veulent pas dire « carte figée »). */
    struct Slot
    {
        Slot (juce::AudioDeviceManager& d, bool input) : dm (d), isInput (input) {}
        juce::AudioDeviceManager& dm;
        bool isInput;
        juce::String wanted, problem;
        bool missing = false;
        std::atomic<juce::uint32> callbacks { 0 };
        juce::uint32 lastCallbacks = 0;
        juce::uint32 openedAt = 0;         // dernière (ré)ouverture
        juce::uint32 progressAt = 0;       // dernier appel audio constaté
        juce::uint32 retryMs = 3000;       // s'allonge (jusqu'à 30 s) si ça échoue encore

        juce::String currentName() const;
        bool running() const;
        void markOpened();
    };
    /** Surveille un périphérique : débranché -> fermé (jamais de bascule sur les haut-parleurs),
        revenu / figé / mauvais nom -> rouvert. Renvoie true si quelque chose a changé. */
    bool supervise (Slot&, const std::function<juce::String()>& reopen, const juce::String& missingMessage);
    void updateDeviceProblem();

    static constexpr juce::uint32 kStallMs = 4500;               // plus aucun son depuis 4,5 s = figée
    static constexpr juce::uint32 kRetryMs = 3000;               // au plus une réouverture « de secours » / 3 s

    // Périphériques voulus (choisis dans Réglages) et surveillance
    juce::String deviceProblem;
    int wantedBuffer = 0;
    bool mainWanted = false, checking = false;

    void processOutput (float* const* outputs, int numOutputs, int offset, int n);

    /** Filtre anti-repliement quand on passe d'une fréquence plus haute à une plus basse
        (ex. micro à 96 kHz -> CABLE à 48 kHz) : Butterworth d'ordre 8 sous la moitié de la sortie. */
    struct AntiAlias
    {
        void update (double srcRate, double dstRate) noexcept;
        void process (float* x, int n) noexcept;
        void reset() noexcept { for (auto& f : f4) f.reset(); }
        vdsp::Biquad f4[4];
        double src = -1, dst = -1;
        bool on = false;
    };

    // Périphérique du casque : voix (pont du micro) + sons (pont de la sortie), protection, volume
    struct MonitorCallback : juce::AudioIODeviceCallback
    {
        explicit MonitorCallback (AudioEngine& e) : owner (e) {}
        void audioDeviceIOCallbackWithContext (const float* const*, int, float* const* outputs, int numOutputs,
                                               int numSamples, const juce::AudioIODeviceCallbackContext&) override;
        void audioDeviceAboutToStart (juce::AudioIODevice*) override;
        void audioDeviceStopped() override {}

        AudioEngine& owner;
        double rate = 48000.0;
        int block = 512;
        std::vector<float> tmpV, tmpL, tmpR;
        vdsp::EarProtector protector;
    };

    // Micro (entrée seule) : choisit le canal, applique l'effet et le limiteur, et pousse dans les ponts
    struct InputCallback : juce::AudioIODeviceCallback
    {
        explicit InputCallback (AudioEngine& e) : owner (e) {}
        void audioDeviceIOCallbackWithContext (const float* const* inputs, int numInputs, float* const* outputs, int numOutputs,
                                               int numSamples, const juce::AudioIODeviceCallbackContext&) override;
        void audioDeviceAboutToStart (juce::AudioIODevice*) override;
        void audioDeviceStopped() override {}
        void processChunk (const float* c0, const float* c1, int n);

        AudioEngine& owner;
        double rate = 48000.0;
        vdsp::MicChannelPicker picker;
        vdsp::LookaheadLimiter limiter;
        AntiAlias aaCable, aaMonitor;
        std::vector<float> mono, voiceOut, monV, cableV;
    };

    static juce::AudioIODeviceType* currentType (juce::AudioDeviceManager&);

    juce::AudioDeviceManager inputDM, mainDM, monitorDM;
    Slot inSlot  { inputDM, true }, outSlot { mainDM, false }, monSlot { monitorDM, false };
    InputCallback inputCallback { *this };
    MonitorCallback monitorCallback { *this };
    VoiceBridge voiceBridge;          // micro -> CABLE
    VoiceBridge monitorVoiceBridge;   // micro -> casque
    MonitorBridge monitorSoundBridge; // soundboard (fil CABLE) -> casque
    juce::String deviceTypeName;
    std::atomic<double> outRate { 48000.0 }, monRate { 48000.0 };
    std::atomic<int> outBlock { 480 }, micChannelInUse { -1 }, voiceUnderruns { 0 };
    std::atomic<bool> obsOutput { false };    // l'effet entendu est une recréation OBS (écrêtage « comme OBS »)

    static constexpr int kChunk = 2048;
    static constexpr double kVoiceMarginMs = 3.0;
    std::vector<float> voiceIn, sbL, sbR, sbML, sbMR;
    std::atomic<float> inPeak { 0.0f }, outPeak { 0.0f }, monPeak { 0.0f }, voicePeakUi { 0.0f };
    std::atomic<float> voiceSendPeak { 0.0f }, limiterGainUi { 1.0f };

    // Test de voix (tampon alloué une fois : le fil audio n'alloue jamais)
    std::vector<float> testBuf;
    std::atomic<int> testState { testIdle }, testLen { 0 }, testPos { 0 };
    std::atomic<double> testRate { 48000.0 };
    juce::AudioIODeviceType* uiDeviceType();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioEngine)
};
