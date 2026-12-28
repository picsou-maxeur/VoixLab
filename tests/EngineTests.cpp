// Ce qui ne doit jamais se perdre : les effets, les voix partagées, les filtres OBS, et le son entre des appareils mal accordés.
#include "TestKit.h"
#include "AudioSetup.h"
#include "Cables.h"
#include "Hotkeys.h"
#include "Presets.h"
#include "audio/CustomChain.h"

using namespace testkit;

namespace
{
/** Plus grand saut entre deux échantillons qui se suivent. */
float biggestStep (const std::vector<float>& x, size_t a, size_t b)
{
    float p = 0; b = juce::jmin (b, x.size());
    for (size_t i = juce::jmax ((size_t) 1, a); i < b; ++i) p = juce::jmax (p, std::abs (x[i] - x[i - 1]));
    return p;
}

/** Deux horloges : le micro tourne `drift` fois plus vite que prévu. frozen (t) : le micro ne donne plus rien. */
void runDrifting (Rig& rig, double seconds, double drift, const std::function<bool (double)>& frozen)
{
    auto* in = FakeDevice::find (&rig, "Micro test");
    auto* out = FakeDevice::find (&rig, "CABLE test");
    std::vector<float> x ((size_t) rig.inBlock), l ((size_t) rig.block), r ((size_t) rig.block);
    double micTime = rig.time;
    for (const double end = rig.time + seconds; rig.time < end; rig.time += rig.block / rig.rate)
    {
        for (; micTime <= rig.time; micTime += rig.inBlock / (rig.inRate * drift))
        {
            if (frozen && frozen (micTime)) continue;
            for (auto& v : x) v = 0.25f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 300.0 * (double) rig.micPos++ / rig.inRate);
            in->pump (x.data(), nullptr, nullptr, rig.inBlock);
        }
        out->pump (nullptr, l.data(), r.data(), rig.block);
        rig.call.insert (rig.call.end(), l.begin(), l.end());
    }
}
}

void engineTests (Report& r)
{
    //------------------------------------------------------------------
    r.title (u8 ("Couper l'effet pendant une phrase (T03)").toRawUTF8());
    {
        auto phrase = [] (bool cutIt)
        {
            auto rig = std::make_unique<Rig>();
            auto& v = rig->engine.voice;
            v.selected = v.indexOf ("robot"); v.enabled = cutIt;
            const Speech s (7);
            rig->run (5.0, [&] (juce::int64 i) { return s (i); }, [&] (double t) { if (t >= 2.0) v.enabled = false; });
            return rig;
        };
        const auto cut = phrase (true), natural = phrase (false);
        double quietest = 0.0;
        for (double t = 1.5; t < 3.5; t += 0.25) quietest = juce::jmin (quietest, rmsDb (cut->call, cut->at (t), cut->at (t + 0.25)) - rmsDb (natural->call, natural->at (t), natural->at (t + 0.25)));
        r.check (distance (cut->call, natural->call, cut->at (0.5), cut->at (1.9)) > 0.05f, u8 ("avant : ta voix est transformée"));
        r.check (distance (cut->call, natural->call, cut->at (2.5), cut->call.size()) == 0.0f, u8 ("après : ta voix naturelle, identique au bit près"));
        r.check (quietest > -12.0 && cut->engine.gate.read().voiceOpen(), u8 ("sans trou dans la phrase, et le micro reste ouvert"));
    }

    //------------------------------------------------------------------
    r.title (u8 ("Appareils mal accordés : fréquences, blocs et vitesses différentes (T29)").toRawUTF8());
    {
        struct { double in, out; int inBlock, outBlock; double drift; } cases[] = {
            { 48000, 48000, 480, 480, 1.003 }, { 44100, 48000, 441, 480, 0.997 }, { 48000, 44100, 1024, 128, 1.001 }, { 96000, 48000, 960, 480, 1.0 } };
        for (auto& c : cases)
        {
            Rig rig (c.in, c.out, c.inBlock, c.outBlock);
            rig.engine.voice.enabled = false;
            runDrifting (rig, 40.0, c.drift, {});
            const auto h = rig.engine.getHealth();
            const float step = biggestStep (rig.call, rig.at (2.0), rig.call.size());
            const float clean = 0.25f * (float) (2.0 * juce::MathConstants<double>::pi * 300.0 / c.out) * 1.05f;
            r.check (h.callCuts == 0 && step < clean, juce::String (c.in / 1000.0, 1) + " -> " + juce::String (c.out / 1000.0, 1) + u8 (" kHz, blocs ") + juce::String (c.inBlock) + " / " + juce::String (c.outBlock)
                       + u8 (", dérive ") + juce::String ((c.drift - 1.0) * 100.0, 1) + u8 (" % : 40 s sans coupure ni clic"));
        }

        Rig rig;
        rig.engine.voice.enabled = false;
        auto stops = [] (double t) { return (t > 5.0 && t < 5.3) || (t > 10.0 && t < 10.2) || (t > 15.0 && t < 15.5); };
        runDrifting (rig, 25.0, 1.0, stops);
        const int cuts = rig.engine.getHealth().callCuts;
        r.check (cuts == 3, u8 ("micro figé trois fois : ") + juce::String (cuts) + u8 (" coupures comptées"));
        r.check (rmsDb (rig.call, rig.at (6.0), rig.at (9.9)) > -16.0 && rmsDb (rig.call, rig.at (16.5), rig.at (24.9)) > -16.0, u8 ("le son revient à chaque fois"));
        rig.engine.setGate (CallGate::muted, true);
        runDrifting (rig, 3.0, 1.0, stops);
        r.check (peak (rig.call, rig.at (25.1), rig.call.size()) == 0.0f, u8 ("et la coupure du micro tient toujours"));
    }

    //------------------------------------------------------------------
    r.title (u8 ("Micro et casque absents au lancement : on les attend (T02, T16)").toRawUTF8());
    {
        Rig rig;
        Settings s;
        s.set ("audio.type", "Test"); s.set ("audio.in", "Micro (USB)"); s.set ("audio.out", "CABLE test"); s.set ("monitor.device", u8 ("Casque éteint"));
        AudioSetup setup (rig.engine, s);
        setup.openSaved();
        r.check (rig.engine.isInputMissing() && ! rig.engine.isInputRunning() && rig.engine.isOutputRunning(), u8 ("aucun autre micro n'est pris à sa place : ") + setup.getProblem());
        r.check (s.getString ("audio.in") == "Micro (USB)" && s.getString ("monitor.device") == u8 ("Casque éteint"), u8 ("tes choix sont gardés"));
        FakeType::mics().add ("Micro (2- USB)");                       // rebranché sur une autre prise : Windows le numérote
        rig.engine.checkDevices();
        r.check (rig.engine.isInputRunning() && rig.engine.getCurrentInputName() == "Micro (2- USB)", u8 ("il revient, même sur une autre prise"));
        FakeType::mics().removeString ("Micro (2- USB)");
        s.set ("audio.in", juce::String()); s.set ("monitor.device", juce::String());
        setup.openSaved();
        r.check (rig.engine.getCurrentInputName() == "Micro test" && s.getString ("monitor.device") == "Casque test", u8 ("rien de choisi : le micro et la sortie par défaut, jamais le câble au casque"));
        for (auto* k : { "audio.type", "audio.in", "audio.out", "monitor.device", "audio.buffer" }) s.remove (k);
    }

    //------------------------------------------------------------------
    r.title (u8 ("Chacun son câble : VB-CABLE, Voicemeeter, Virtual Audio Cable, ou un autre").toRawUTF8());
    {
        // Noms tels que Windows les donne : { sortie de VoixLab, micro à choisir dans l'appli d'appel }
        struct Pair { const char* out; const char* mic; const char* say; };
        const Pair pairs[] = {
            { "CABLE Input (VB-Audio Virtual Cable)", "CABLE Output (VB-Audio Virtual Cable)", "CABLE Output" },
            { "CABLE In 16ch (VB-Audio Virtual Cable)", "CABLE Output (VB-Audio Virtual Cable)", "CABLE Output" },
            { "CABLE-A Input (VB-Audio Cable A)", "CABLE-A Output (VB-Audio Cable A)", "CABLE-A Output" },
            { "CABLE-B Input (2- VB-Audio Cable B)", "CABLE-B Output (2- VB-Audio Cable B)", "CABLE-B Output" },
            { "Hi-Fi Cable Input (VB-Audio Hi-Fi Cable)", "Hi-Fi Cable Output (VB-Audio Hi-Fi Cable)", "Hi-Fi Cable Output" },
            { "Line 1 (Virtual Audio Cable)", "Line 1 (Virtual Audio Cable)", "Line 1" },
            { "Voicemeeter Input (VB-Audio Voicemeeter VAIO)", "Voicemeeter Out B1 (VB-Audio Voicemeeter VAIO)", "Voicemeeter Out B1" },
            { "Voicemeeter In 3 (VB-Audio Voicemeeter VAIO)", "Voicemeeter Out B2 (VB-Audio Voicemeeter VAIO)", "Voicemeeter Out B1" },
            { "VoiceMeeter Aux Input (VB-Audio VoiceMeeter AUX VAIO)", "Voicemeeter Out A1 (VB-Audio Voicemeeter VAIO)", "Voicemeeter Out B1" },
            { "Line (Voicemod Virtual Audio Device (WDM))", "Microphone (Voicemod Virtual Audio Device (WDM))", "Microphone (Voicemod Virtual Audio Device (WDM))" },
            { "Speakers (Steam Streaming Microphone)", "Microphone (Steam Streaming Microphone)", "Microphone (Steam Streaming Microphone)" },
        };
        juce::StringArray inputs { "Microphone (Realtek(R) Audio)", "Micro (HyperX Cloud II)", "Microphone (Realtek(R) Audio) (2)" }, wrong;
        for (auto& p : pairs) inputs.addIfNotAlreadyThere (p.mic);
        for (auto& p : pairs) if (! cables::isKnown (p.out) || cables::micFor (p.out, inputs) != p.say) wrong.add (juce::String (p.out) + " -> " + cables::micFor (p.out, inputs));
        r.check (wrong.isEmpty(), juce::String ((int) std::size (pairs)) + u8 (" câbles reconnus, chacun avec le bon micro à choisir ") + wrong.joinIntoString (", "));
        r.check (cables::micFor ("VoiceMeeter Input (VB-Audio VoiceMeeter VAIO)", { "VoiceMeeter Aux Output (VB-Audio VoiceMeeter AUX VAIO)", "VoiceMeeter Output (VB-Audio VoiceMeeter VAIO)" }) == "VoiceMeeter Output"
                   && cables::extraStep ("VoiceMeeter Input (VB-Audio VoiceMeeter VAIO)").contains ("B1") && cables::extraStep (pairs[0].out).isEmpty(), u8 ("ancien Voicemeeter : son micro s'appelle autrement"));
        r.check (cables::micFor (pairs[0].out, {}) == "CABLE Output" && cables::micText ({}, {}) == u8 ("le micro CABLE Output"), u8 ("câble tout juste installé : le bon nom, même si son micro n'est pas encore dans la liste"));

        juce::StringArray taken;
        for (auto* n : { "Haut-parleurs (Realtek(R) Audio)", "Casque (HyperX Cloud II)", "Speakers (USB Audio Device)", "Line 1/2 (Focusrite USB Audio)", "SteelSeries Sonar - Gaming (SteelSeries Sonar Virtual Audio Device)",
                          "Speakers (NVIDIA Broadcast)", "Speakers (Steam Streaming Speakers)", "Digital Audio (S/PDIF) (High Definition Audio Device)" })
            if (cables::isCable (u8 (n))) taken.add (n);
        r.check (taken.isEmpty(), u8 ("un casque, des enceintes ou une carte son ne sont jamais pris pour un câble ") + taken.joinIntoString (", "));

        const juce::String vb (pairs[0].out), a ("CABLE-A Input (VB-Audio Cable A)"), line ("Line 1 (Virtual Audio Cable)"), meeter ("Voicemeeter Input (VB-Audio Voicemeeter VAIO)"), aux ("Voicemeeter AUX Input (VB-Audio Voicemeeter VAIO)"),
                           mod ("Line (Voicemod Virtual Audio Device (WDM))"), mine (u8 ("Sortie spéciale (Pilote Maison)")), phones ("Casque test");
        r.check (cables::best ({ phones, aux, meeter, line, a, vb }, true) == vb && cables::best ({ phones, aux, meeter, line }, true) == line && cables::best ({ phones, aux, meeter }, true) == meeter
                   && cables::best ({ phones, aux, meeter }, false).isEmpty() && cables::best ({ phones, mod }, true).isEmpty(), u8 ("pris d'office : le plus simple d'abord, jamais celui d'une autre appli"));

        r.check (cables::isOtherEnd ("CABLE Output (VB-Audio Virtual Cable)", vb, inputs) && cables::isOtherEnd ("Microphone (Voicemod Virtual Audio Device (WDM))", mod, inputs) && ! cables::isOtherEnd ("Micro (HyperX Cloud II)", vb, inputs)
                   && ! cables::isOtherEnd ("CABLE Output (VB-Audio Virtual Cable)", meeter, inputs), u8 ("choisir l'autre bout du câble comme micro : c'est vu"));

        const auto mics = FakeType::mics(), outs = FakeType::outs();
        Rig rig;
        Settings s;
        AudioSetup setup (rig.engine, s);
        s.set ("audio.type", "Test"); s.set ("audio.out", juce::String());
        FakeType::outs() = { phones, meeter };
        setup.openSaved();
        const bool silentStart = rig.engine.getWantedOutput().isEmpty() && ! rig.engine.isOutputRunning();
        FakeType::mics() = { "CABLE Output (VB-Audio Virtual Cable)", "Micro test" };
        s.set ("audio.in", juce::String());
        setup.openSaved();
        r.check (rig.engine.getWantedInput() == "Micro test", u8 ("câble devenu micro par défaut de Windows : le vrai micro est pris"));
        setup.useCable();
        r.check (silentStart && rig.engine.getCurrentOutputName() == meeter && setup.callMic() == u8 ("le micro Voicemeeter Out B1"), u8 ("Voicemeeter seul : rien ne part au lancement, l'assistant le propose"));
        FakeType::outs() = { phones, meeter, vb, a };
        setup.setOutput (a);
        setup.useCable();
        r.check (rig.engine.getCurrentOutputName() == a && setup.callMic() == u8 ("le micro CABLE-A Output"), u8 ("un câble choisi n'est jamais remplacé par VB-CABLE"));
        FakeType::outs() = { phones, vb };
        Rig later;
        AudioSetup launch (later.engine, s);
        launch.openSaved();
        const bool waits = later.engine.isOutputMissing() && ! later.engine.isOutputRunning() && s.getString ("audio.out") == a;
        FakeType::outs() = { phones, vb, a };
        later.engine.checkDevices();
        r.check (waits && later.engine.isOutputRunning() && later.engine.getCurrentOutputName() == a, u8 ("absent au lancement, il est attendu, puis repris"));

        const bool before = cables::isCable (mine);
        cables::trust (s, mine);
        cables::trust (s, vb);                                     // déjà connu : inutile de le noter
        s.saveNow();
        FakeType::outs() = { phones, vb, mine };
        FakeType::mics() = { "Micro test", u8 ("Entrée spéciale (Pilote Maison)") };
        Settings again;                                            // comme au prochain lancement
        cables::load (again);
        r.check (! before && cables::isCable (mine) && ! cables::isKnown (mine) && s.getString ("audio.cables") == mine && setup.findCable() == mine && cables::micFor (mine, rig.engine.getInputNames()) == u8 ("Entrée spéciale"),
                 u8 ("« c'est mon câble » : retenu, avec le micro du même pilote"));
        FakeType::mics() = { "Micro test" };
        r.check (cables::micText (mine, rig.engine.getInputNames()) == u8 ("le micro qui va avec ton câble"), u8 ("et sans micro reconnaissable, je ne donne pas un faux nom"));
        setup.setHeadset (mine, true);
        r.check (! cables::isCable (mine) && s.getString ("monitor.cable") == mine, u8 ("dit par erreur : le choisir comme casque l'annule"));
        for (auto* k : { "audio.type", "audio.in", "audio.out", "audio.cables", "monitor.device", "monitor.cable", "audio.buffer" }) s.remove (k);
        cables::load (s);
        FakeType::mics() = mics; FakeType::outs() = outs;
    }

    //------------------------------------------------------------------
    r.title (u8 ("Rien ne disparaît : effets, voix partagées, filtres OBS (T33)").toRawUTF8());
    {
        AudioEngine engine; Settings settings; HotkeyManager hotkeys;
        PresetManager voices (engine.voice, settings, hotkeys);
        const char* const all[] = { "natural", "obs_zbeul", "obs_zbeul2", "obs_talki", "custom", "broken", "lag", "cassette", "walkie", "phone", "space", "megaphone", "station",
                                    "underwater", "room", "box", "robot", "demon", "alien", "angel", "clones", "old", "whisper", "chipmunk", "pitch", "gender", "autotune", "vocoder", "retro8" };
        juce::StringArray missing;
        for (auto* id : all) if (engine.voice.indexOf (id) < 0) missing.add (id);
        r.check (missing.isEmpty() && engine.voice.getNumEffects() == (int) std::size (all), juce::String (engine.voice.getNumEffects()) + u8 (" effets, avec leurs identifiants de toujours ") + missing.joinIntoString (", "));

        // Voix partagées : telles que les écrivaient la 1.10 (sans apparence) puis la 1.12 (icône, couleur, image, chaîne)
        juce::Image square (juce::Image::ARGB, 128, 128, true); square.clear (square.getBounds(), juce::Colours::orange);
        juce::MemoryOutputStream png; juce::PNGImageFormat().writeImageToStream (square, png);
        const auto image = juce::Base64::toBase64 (png.getData(), png.getDataSize());
        const auto dir = Settings::folderForTests().getChildFile ("partage"); dir.createDirectory();
        const auto old = dir.getChildFile (u8 ("Vieille voix.voixlab")), chain = dir.getChildFile (u8 ("Chaîne à moi.voixlab")), odd = dir.getChildFile ("autre.voixlab"), unknown = dir.getChildFile ("futur.voixlab");
        old.replaceWithText (u8 (R"({"format":"voixlab-voix","version":1,"name":"Vieille voix","effect":"gender","params":{"voice":0.8,"timbre":0.6},"dosage":1.0,"volume":0.55,"effect2":"space","params2":{"place":0.3},"dosage2":0.4,"volume2":0.5})"));
        chain.replaceWithText (u8 (R"({"format":"voixlab-voix","version":1,"name":"Chaîne à moi","effect":"custom","params":{"n":0.03125},"dosage":1.0,"volume":0.5,"icon":"robot","colour":"#ff8800","image":")") + image + "\"}");
        odd.replaceWithText ("{\"format\":\"autre\"}");
        unknown.replaceWithText (R"({"format":"voixlab-voix","version":1,"name":"Futur","effect":"pas_encore","params":{}})");
        juce::String error;
        const auto* a = voices.find (voices.importFrom (old, error));
        r.check (a != nullptr && a->name == "Vieille voix" && a->main.effectId == "gender" && a->hasSecond && a->second.effectId == "space" && a->main.params.count ("crisp") == 1 && a->main.params.at ("crisp") == 0.0f,
                 u8 ("une voix de la 1.10, avec deuxième effet, garde son son d'origine ") + error);
        const auto* b = voices.find (voices.importFrom (chain, error));
        r.check (b != nullptr && b->iconId == "robot" && (b->colour & 0xffffff) == 0xff8800 && b->image.isValid(), u8 ("une chaîne partagée retrouve son icône, sa couleur et son image ") + error);
        const auto again = dir.getChildFile ("copie.voixlab");
        r.check (b != nullptr && voices.exportTo (b->uid, again) && voices.find (voices.importFrom (again, error)) != nullptr, u8 ("exportée puis reprise"));
        r.check (voices.importFrom (odd, error).isEmpty() && error.isNotEmpty() && voices.importFrom (unknown, error).isEmpty() && error.contains ("Mets VoixLab"), u8 ("autre fichier, ou effet d'une version future : refusés avec une explication"));

        // Filtres d'une collection de scènes OBS
        const auto scenes = dir.getChildFile ("scenes.json");
        scenes.replaceWithText (u8 (R"({"sources":[{"name":"Micro","filters":[
            {"id":"noise_gate_filter","name":"Porte","enabled":true,"settings":{"open_threshold":-30.0}},
            {"id":"gain_filter","name":"Gain","enabled":true,"settings":{"db":6.0}},
            {"id":"basic_eq_filter","name":"EQ","enabled":false,"settings":{"low":3.0,"mid":-3.0,"high":5.0}},
            {"id":"compressor_filter","name":"Compresseur","enabled":true,"settings":{"ratio":4.0,"threshold":-20.0}},
            {"id":"limiter_filter","name":"Limiteur","enabled":true,"settings":{"threshold":-3.0}},
            {"id":"vst_filter","name":"Un VST","enabled":true,"settings":{}}]}]})"));
        const auto found = chain::readObsScenes (scenes, error);
        using chain::Type;
        r.check (found.size() == 1 && found[0].chain.size() == 5 && found[0].chain[0].type == Type::gate && found[0].chain[1].type == Type::gain && std::abs (found[0].chain[1].values[0] - 0.625f) < 1.0e-6f
                   && found[0].chain[2].type == Type::eq3 && ! found[0].chain[2].on && found[0].chain[3].type == Type::compressor && found[0].chain[4].type == Type::limiter,
                 u8 ("cinq filtres OBS repris, dans l'ordre, avec leurs réglages"));
        r.check (found.size() == 1 && found[0].skipped.size() == 1 && found[0].skipped[0] == "Un VST", u8 ("le filtre impossible à reprendre est nommé"));
    }
}
