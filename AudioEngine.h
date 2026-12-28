#pragma once

#include "CallGate.h"
#include "VoiceEngine.h"
#include "Soundboard.h"
#include "MonitorBridge.h"
#include "NoiseReducer.h"
#include "UiSounds.h"

/**
    Le cœur audio de l'appli. Trois périphériques indépendants, chacun à son propre rythme :

      MICRO (entrée seule, son fil)
        canal du micro -> volume -> réduction de bruit -> effet de voix -> limiteur
              ├──VoiceBridge──> SORTIE CABLE (son fil) + soundboard -> CABLE Input -> Discord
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

    /** Ce qui a le droit de partir dans l'appel. À changer avec setGate() (fil interface). */
    CallGate gate;
    /** Coupe ou rétablit la voix (et les sons pour le silence général). La coupure est effective au plus
        tard au bloc audio suivant ; à la reprise, seules les nouvelles paroles sont transmises. */
    void setGate (CallGate::Reason, bool on);

    VoiceEngine voice;
    SoundPlayer sounds;
    UiSoundPlayer uiSounds;      // sons de l'interface + réécoute du test de voix (jamais vers CABLE)

    // --- « Tester ma voix » : enregistre ce que les autres entendent, puis le rejoue dans ton casque ---
    enum VoiceTestState { testIdle = 0, testRecording = 1, testReady = 2 };
    /** Qui a lancé l'enregistrement : la page Effets (test) ou la soundboard (nouveau son). */
    enum class Recorder { voiceTest, soundboard };
    /** Renvoie false si l'enregistrement ne peut pas démarrer (micro coupé, périphériques fermés). */
    bool startVoiceTest (double seconds, Recorder who = Recorder::voiceTest);
    /** Le dernier enregistrement a été arrêté par une coupure du micro (il s'arrête juste avant). */
    bool wasRecordingCut() const { return testCut.load(); }
    Recorder getRecorder() const { return recorder; }
    /** Enregistrement terminé : le garde pour saveVoiceRecording() sans le rejouer. */
    bool takeVoiceRecording();
    /** Termine l'enregistrement en cours sans attendre la durée prévue. */
    void finishVoiceTest() { testStop = true; }
    void cancelVoiceTest() { testState = testIdle; }
    int getVoiceTestState() const { return testState.load(); }
    float getVoiceTestProgress() const;
    /** Rejoue l'enregistrement terminé. Renvoie false s'il n'y a pas de sortie possible pour le rejouer. */
    bool playVoiceTest();
    /** Un test de voix terminé peut être enregistré en fichier (« Ajouter à la soundboard »). */
    bool hasVoiceRecording() const { return testState.load() != testRecording && recordedLen > 0; }
    double getVoiceRecordingSeconds() const { return recordedLen / juce::jmax (1.0, testRate.load()); }
    bool saveVoiceRecording (const juce::File& wavFile) const;

    // --- Essai privé : le micro (canal, gain, nettoyage) sans effet, enregistré hors de l'appel ---
    enum CaptureState { captureIdle = 0, captureArmed, captureRecording, captureReady };
    /** À appeler avec la voix coupée par CallGate::trial. L'enregistrement ne commence qu'une fois la sortie
        réellement protégée ; toute nouvelle coupure demandée entre-temps l'arrête. */
    bool startCapture (double seconds);
    void finishCapture() { capStop = true; }
    void cancelCapture() { capState = captureIdle; }
    int getCaptureState() const { return capState.load (std::memory_order_acquire); }
    bool wasCaptureCut() const { return capCut.load(); }
    float getCaptureProgress() const;
    /** Enregistrement terminé, brut et nettoyé (alignés). Libère la mémoire du moteur. */
    bool takeCapture (std::vector<float>& raw, std::vector<float>& clean, double& rate);

    // --- Périphériques (thread interface) ---
    juce::StringArray getDeviceTypeNames();
    juce::String getPreferredDeviceType();
    juce::String getDeviceType() const { return deviceTypeName; }
    void setDeviceType (const juce::String& typeName);

    juce::StringArray getInputNames();
    juce::StringArray getOutputNames();
    /** Nom exact s'il est dans la liste, sinon la même chose rebranchée ailleurs (« 2- … »), sinon vide. */
    static juce::String findPresent (const juce::StringArray& names, const juce::String& wanted);
    juce::String getDefaultInputName();
    juce::String getDefaultOutputName();

    /** Ouvre micro + sortie principale (deux périphériques séparés). Renvoie un message d'erreur, vide si OK.
        bufferSize s'applique à la sortie (CABLE) ; le micro garde la taille de son pilote (la plus sûre). */
    juce::String openMain (const juce::String& inputName, const juce::String& outputName, int bufferSize);
    /** Ouvre (ou ferme si nom vide) le périphérique du casque. */
    juce::String openMonitor (const juce::String& outputName);

    /** Délai estimé entre ta bouche et la sortie de VoixLab, étape par étape (ms). Calculé d'après les
        périphériques réellement ouverts ; `known` est faux si l'un d'eux est fermé. Le retard volontaire
        d'un effet (« Connexion qui lag ») est à part. */
    struct Delay
    {
        bool known = false;
        double capture = 0, noise = 0, effect = 0, safety = 0, output = 0, wanted = 0;
        double total() const { return capture + noise + effect + safety + output; }
    };
    Delay getDelay() const;

    /** Le micro choisi / la sortie choisie est absent (débranché, éteint). */
    bool isInputMissing() const   { return inSlot.missing; }
    bool isOutputMissing() const  { return outSlot.missing; }
    bool isMonitorMissing() const { return monSlot.missing; }
    juce::String getWantedInput() const  { return inSlot.wanted; }
    juce::String getWantedOutput() const { return outSlot.wanted; }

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
    /** Volume du micro avant les effets (gain linéaire, 1 = tel quel). */
    std::atomic<float> micGain { 1.0f };
    /** Réduction de bruit, avant les effets (coupée par défaut). */
    NoiseReducer noise;

    // --- Réserve de sécurité et mesures (Réglages > Audio, Diagnostic) ---
    /** Réserve entre le micro et l'appel : courte (moins de retard), normale, ou confortable (moins de coupures). */
    enum class Reserve { shortest, normal, comfortable };
    void setReserve (Reserve);
    Reserve getReserve() const { return reserve; }

    /** Relevé de ce que mesure le moteur. Les compteurs partent du lancement de VoixLab. */
    struct Health
    {
        double micLoad = 0, outLoad = 0;      // temps de calcul d'un bloc / temps disponible (1 = 100 %)
        int late = 0;                         // blocs calculés trop tard
        int callCuts = 0;                     // trous dans la voix envoyée
        int phoneCuts = 0, phoneResyncs = 0;  // trous et recalages du retour casque
        double reserveMs = 0;                 // réserve du pont micro -> appel
        double inRate = 0, outRate = 0, phoneRate = 0;
        int inBlock = 0, outBlock = 0, phoneBlock = 0;
    };
    Health getHealth() const;
    int getWantedBuffer() const { return wantedBuffer; }
    int getVoiceUnderruns() const { return voiceBridge.getUnderruns(); }
    void setVoiceMarginMsForTests (double ms) { voiceBridge.setExtraMarginMs (ms); }
    void setVoiceTargetShapeForTests (double f, double c) { voiceBridge.setTargetShape (f, c); }
    void setVoiceAdaptiveForTests (double minMs, double stepMs, double maxMs) { voiceBridge.setAdaptiveMargin (minMs, stepMs, maxMs); }
    double getVoiceMarginMsForTests() const { return voiceBridge.getAdaptiveMarginMsForTests(); }

    // --- Soundboard ---
    /** Baisse les sons de la soundboard pendant que tu parles (les autres t'entendent par-dessus la musique). */
    std::atomic<bool> duckSounds { false };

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
    /** Crête du micro après son volume, pour les vu-mètres des réglages et de l'assistant. */
    float takeMicPeakForSetup() { return micPeakSetup.exchange (0.0f); }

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
        void audioDeviceStopped() override { owner.talking = false; }
        void processChunk (const float* c0, const float* c1, int n);
        void capture (const float* c0, const float* c1, int n, CallGate::View);
        /** Micro coupé : vide tous les traitements et les ponts. */
        void forget() noexcept;

        AudioEngine& owner;
        double rate = 48000.0;
        vdsp::MicChannelPicker picker;
        vdsp::LookaheadLimiter limiter;
        vdsp::TalkDetector talk;
        AntiAlias aaCable, aaMonitor;
        std::vector<float> mono, voiceOut, monV, cableV;
        float gainNow = 1.0f;
        std::uint32_t epochSeen = 0;      // dernière coupure traitée
        bool closed = false;
        int priming = 0;                  // reprise : silence encore à donner aux traitements
        std::uint32_t capEpoch = 0;       // coupure sous laquelle l'essai privé a commencé
        int capWait = 0;
    };

    static juce::AudioIODeviceType* currentType (juce::AudioDeviceManager&);

    juce::AudioDeviceManager inputDM, mainDM, monitorDM;
    Slot inSlot  { inputDM, true }, outSlot { mainDM, false }, monSlot { monitorDM, false };
    InputCallback inputCallback { *this };
    MonitorCallback monitorCallback { *this };
    VoiceBridge voiceBridge;          // micro -> CABLE
    VoiceBridge monitorVoiceBridge;   // micro -> casque
    MonitorBridge monitorSoundBridge; // soundboard (fil CABLE) -> casque
    juce::String deviceTypeName, testTypeName;
    std::atomic<double> outRate { 48000.0 }, monRate { 48000.0 };
    std::atomic<int> outBlock { 480 }, micChannelInUse { -1 };
    Reserve reserve = Reserve::normal;
    juce::AudioProcessLoadMeasurer inLoad, outLoad;
    std::atomic<bool> obsOutput { false };    // l'effet entendu est une recréation OBS (écrêtage « comme OBS »)

    static constexpr int kChunk = 2048;
    static constexpr double kVoiceMarginMs = 3.0;
    std::vector<float> voiceIn, sbL, sbR, sbML, sbMR;
    std::atomic<float> inPeak { 0.0f }, outPeak { 0.0f }, monPeak { 0.0f }, voicePeakUi { 0.0f };
    std::atomic<float> voiceSendPeak { 0.0f }, limiterGainUi { 1.0f }, micPeakSetup { 0.0f };

    // « Baisser les sons quand je parle » : tu parles (fil du micro) -> volume des sons (fil de la sortie)
    std::atomic<bool> talking { false };
    float duckGain = 1.0f;
    int duckHold = 0;

    // Essai privé (tampons remplis par le fil du micro, alloués et relus par l'interface)
    std::vector<float> capRaw, capClean;
    std::atomic<int> capState { captureIdle }, capPos { 0 };
    std::atomic<bool> capStop { false }, capCut { false };
    std::atomic<std::uint32_t> outEpoch { 0 };        // dernière coupure appliquée par la sortie
    double capRate = 48000.0;
    int capLead = 0;

    // Coupures, côté sortie
    std::atomic<std::uint32_t> cleanEpoch { 0 };      // le fil du micro a tout vidé pour cette coupure
    float voiceFade = 0.0f, voiceTail = 0.0f, outTail[2] = {};

    // Test de voix (tampon alloué une fois : le fil audio n'alloue jamais)
    std::vector<float> testBuf;
    std::atomic<int> testState { testIdle }, testLen { 0 }, testPos { 0 };
    std::atomic<double> testRate { 48000.0 };
    std::atomic<bool> testStop { false }, testCut { false };
    Recorder recorder = Recorder::voiceTest;
    int recordedLen = 0;                       // dernier enregistrement complet (thread interface)
    juce::AudioIODeviceType* uiDeviceType();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioEngine)
};
