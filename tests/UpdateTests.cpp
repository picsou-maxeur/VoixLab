// Mises à jour : description signée, téléchargement, remplacement de l'exe. Tout est faux ici (serveur, clé, versions), rien ne sort du PC.
#include "TestKit.h"
#include "Updates.h"

using namespace testkit;

namespace
{
/** Clé d'essai, fabriquée pour ce fichier : elle ne signe aucune vraie version. */
const char* const kTestModulus =
        "f794182cf6ee18984cc3d6d146ff3148197c7739b03682e9cba1b0f0dc469f9e7645bd796bea511785a639f975b05f26bbfba51a9543d58648ba44852bce774b"
        "37c143f485111fb0da677e7425f216dc704800b6cb105792003c5a7d1956d8befb9d9a50927986978935af967316b4a8a042f7ad89083da5451aa83f7aed3a41";
const char* const kTestPrivate =
        "db9bc4fa15ab4babc4e42ea80277192ae05894955a6670279c9677929f8211d2890d01ae33f86c28164845c2af0f5cc7ca15c4f558940c528a2e97db1ce98ecc"
        "2e27038307328e6c760639d1db804293a50e488ed5e358ae47139912595b790bc403327b6777c9a9b778411f42243e0d322e9ad2353d6cff2b12ddc21d369cc1";
/** Clé et signature faites avec la commande openssl de docs/PUBLIER.md, pour vérifier qu'on se comprend. */
const char* const kOpenSslModulus =
        "e72e9bc4de9ecca8b89646f0c36ac45b9a22e9f7c3c00a0c21bdab3dfa23edafb53a9b999422776cabccd0376e5cc5084ca10ba6c0ebcff392124c5500079323"
        "41875107d7fcf1a4e7c1074cea695b1d600cff1cf88804820c241e3e691deaf99333df6f8276e7aa7d1b3d64920fa5581bcbc616904cc648fcf50a2ce84e1baa"
        "f186b539d5bebf3b80f3b34218ea607a194715ba67dba58f8f0024c0c0b77410911a751d9ac39198c318aacd1c2ad05b23b41af67544aeafb2d31c3401f31298"
        "a204c666892c88e41505dd091323d61567256b5a7fda823e828b7e14644cf1372f0a7fad27d7d953cd2d2fefd2118dcf3c74c971c05445745f6e0339f2a05a27";
const char* const kOpenSslSignature =
        "dedee2b0648d92f51c6706b6a17fb431d86c9f67a9d4b24a250bfbf6bcea7df842483634c323863b88e4f36987711eba71bb4f4decfa324c376ec28b9881b143"
        "e781f9557e41b6ce07cb529ceec96c18303ed0a0440ee6859a13bdcfd3d5712dfbf5f71ba406d9677b94f4951591117711bac286d2ec8e549de5860f6c726639"
        "e5d56b17b5f0496336166c1f021adb3c153e712599a224919a5c0ebe9399dfeb726f775f13acea03714888614046c42596a7a53094a61988b8487160c4d96867"
        "363fdf946bdc92be8d0217fb0ec6a9875cf1f9d5a76e19b40f10967edf2d88e97b6a65bf18c49e15e8b3042ccae014d5bb4e70b1ec1e6e4f6419c6e39ca6673b";

juce::MemoryBlock bytes (const juce::String& s) { return { s.toRawUTF8(), s.getNumBytesAsUTF8() }; }
juce::MemoryBlock fromHex (const juce::String& s) { juce::MemoryBlock m; m.loadFromHexString (s); return m; }
juce::String shaOf (const juce::MemoryBlock& m) { juce::MemoryInputStream in (m, false); return UpdateChecker::sha256 (in); }

/** Signe comme le ferait l'auteur (essais seulement). */
juce::MemoryBlock sign (const juce::MemoryBlock& text)
{
    juce::BigInteger n, d, m;
    n.parseString (kTestModulus, 16);
    d.parseString (kTestPrivate, 16);
    const int size = juce::String (kTestModulus).length() / 2;
    const auto tail = "003031300d060960864801650304020105000420" + shaOf (text);
    m.parseString ("0001" + juce::String::repeatedString ("ff", size - 2 - tail.length() / 2) + tail, 16);
    m.exponentModulo (d, n);
    return fromHex (m.toString (16, size * 2));
}

/** Une page de projet imaginaire. */
struct Site
{
    Site (const juce::String& v, const juce::String& program) : version (v)
    {
        exe = bytes (program);
        juce::ZipFile::Builder z;
        z.addEntry (new juce::MemoryInputStream (exe, true), 5, "VoixLab/VoixLab.exe", juce::Time());
        z.addEntry (new juce::MemoryInputStream ("lis-moi", 7, true), 5, "VoixLab/LISEZ-MOI.txt", juce::Time());
        juce::MemoryOutputStream out;
        z.writeToStream (out, nullptr);
        zip = out.getMemoryBlock();
        describe (version);
    }
    void describe (const juce::String& v, const juce::String& exeName = "VoixLab/VoixLab.exe")
    {
        manifest = bytes ("{\"version\":\"" + v + "\",\"file\":\"" + name() + "\",\"size\":" + juce::String (zip.getSize()) + ",\"sha256\":\"" + shaOf (zip) + "\",\"exe\":\"" + exeName + "\",\"exeSha256\":\"" + shaOf (exe) + "\"}");
        signature = sign (manifest);
    }
    juce::String name() const { return "VoixLab-v" + version + ".zip"; }
    juce::String page (bool withSignature = true) const
    {
        const auto base = juce::String (UpdateChecker::kProjectPage) + "/releases/download/v" + version + "/";
        const auto asset = [&] (const juce::String& n, size_t size, const juce::String& digest = {}) { return "{\"name\":\"" + n + "\",\"size\":" + juce::String (size) + ",\"digest\":\"" + digest + "\",\"browser_download_url\":\"" + base + n + "\"}"; };
        return "{\"tag_name\":\"v" + version + "\",\"html_url\":\"" + UpdateChecker::kProjectPage + "/releases/tag/v" + version + "\",\"body\":\"Notes\",\"assets\":["
             + asset ("VoixLab-github-v" + version + ".zip", 5) + "," + asset (name(), zip.getSize(), "sha256:" + shaOf (zip))
             + (withSignature ? "," + asset (update::kManifest, manifest.getSize()) + "," + asset (update::kSignature, signature.getSize()) : juce::String()) + "]}";
    }
    /** Branche un UpdateChecker dessus. */
    void serve (UpdateChecker& u, bool withSignature = true)
    {
        u.fetch = [this, withSignature] (const juce::String& url, juce::OutputStream& out, std::function<bool (juce::int64)> onBytes)
        {
            ++asked;
            const auto body = url.contains ("api.github.com") ? bytes (page (withSignature)) : url.endsWith (update::kSignature) ? signature : url.endsWith (update::kManifest) ? manifest : url.endsWith (name()) ? zip : juce::MemoryBlock();
            const auto size = cutAt >= 0 && url.endsWith (name()) ? juce::jmin ((size_t) cutAt, body.getSize()) : body.getSize();
            out.write (body.getData(), size);
            return (onBytes == nullptr || onBytes ((juce::int64) size)) && size == body.getSize() && body.getSize() > 0;
        };
    }
    juce::String version;
    juce::MemoryBlock exe, zip, manifest, signature;
    int cutAt = -1, asked = 0;
};

/** Un VoixLab installé quelque part, et le parcours complet jusqu'à la fermeture. */
struct Run
{
    explicit Run (Site& s, const juce::String& current = "2.8.0") : home (Settings::folderForTests().getChildFile ("maj-essai")), u (current)
    {
        home.deleteRecursively();
        home.createDirectory();
        target = home.getChildFile ("Mon VoixLab").getChildFile ("VoixLab.exe");
        target.getParentDirectory().createDirectory();
        target.replaceWithText ("ancien programme");
        u.publicKey = kTestModulus;
        u.workFolder = home.getChildFile ("maj");
        u.downloadFolder = home.getChildFile ("Downloads");
        u.tryOut = [this] (const juce::File& f) { ++tried; return works && f.existsAsFile(); };
        s.serve (u);
    }
    void go()
    {
        u.check ({});
        pumpMessages (4000, [this] { return ! u.isBusy(); });
        u.download();
        pumpMessages (4000, [this] { return ! u.isBusy(); });
    }
    /** VoixLab se ferme. */
    juce::Result quit() { const auto fn = u.getInstaller (target, home); return fn ? fn() : juce::Result::fail ("rien"); }
    bool untouched() const { return target.loadFileAsString() == "ancien programme" && target.getParentDirectory().getNumberOfChildFiles (juce::File::findFilesAndDirectories) == 1; }
    juce::File home, target;
    UpdateChecker u;
    int tried = 0;
    bool works = true;
};
} // namespace

void updateTests (Report& r)
{
    r.title (u8 ("Mise à jour : la signature").toRawUTF8());
    {
        const auto text = bytes (u8 ("{\"version\":\"2.9.0\",\"note\":\"é\"}"));
        const auto sig = sign (text);
        r.check (update::signatureIsGood (text, sig, kTestModulus), u8 ("bonne signature acceptée"));
        r.check (update::signatureIsGood (bytes ("{\"version\":\"9.9.9\",\"essai\":\"openssl\"}"), fromHex (kOpenSslSignature), kOpenSslModulus), u8 ("signature faite avec openssl acceptée (2048 bits)"));
        auto changed = text;
        changed[13] = '3';
        auto broken = sig;
        broken[40] = (char) (broken[40] ^ 1);
        juce::MemoryBlock zero (sig.getSize(), true), shorter (sig.getData(), sig.getSize() - 1);
        r.check (! update::signatureIsGood (changed, sig, kTestModulus) && ! update::signatureIsGood (text, broken, kTestModulus), u8 ("un caractère changé, un bit changé : refusés"));
        r.check (! update::signatureIsGood (text, sig, kOpenSslModulus) && ! update::signatureIsGood (text, zero, kTestModulus) && ! update::signatureIsGood (text, shorter, kTestModulus) && ! update::signatureIsGood (text, {}, kTestModulus) && ! update::signatureIsGood (text, sig, {}), u8 ("autre clé, signature vide, coupée ou nulle, pas de clé : refusés"));
    }

    r.title (u8 ("Mise à jour : ce que dit le serveur").toRawUTF8());
    {
        r.check (UpdateChecker::compareVersions ("2.10", "2.9.3") > 0 && UpdateChecker::compareVersions ("v2.8", "2.8.0") == 0 && UpdateChecker::compareVersions ("2.7.9", "2.8") < 0, u8 ("2.10 est après 2.9.3, 2.8 égale 2.8.0"));
        Site s ("2.9.0", "nouveau");
        const auto good = UpdateChecker::parse (s.page(), "2.8.0");
        r.check (good.ok && good.newer && good.assetName == "VoixLab-v2.9.0.zip" && good.manifest.isNotEmpty() && good.signature.isNotEmpty(), u8 ("bonne archive choisie (pas celle du code source), description trouvée"));
        const auto evil = UpdateChecker::parse (s.page().replace ("github.com/picsou-maxeur/VoixLab", "github.com/un-autre/VoixLab"), "2.8.0");
        r.check (evil.asset.isEmpty() && evil.manifest.isEmpty() && evil.url.startsWith (UpdateChecker::kProjectPage), u8 ("un lien hors du projet est ignoré"));
        r.check (! UpdateChecker::parse ("<html>", "2.8.0").ok && ! UpdateChecker::parse ("{\"tag_name\":\"2.9; rm\"}", "2.8.0").ok, u8 ("réponse illisible : refusée"));
    }

    r.title (u8 ("Mise à jour : installée à la fermeture, puis retour en arrière (T32)").toRawUTF8());
    {
        Site s ("2.9.0", "nouveau programme");
        Run t (s);
        t.go();
        r.check (t.u.isInstallable() && t.tried == 1 && t.untouched() && t.quit().failed(), u8 ("téléchargée, vérifiée, essayée ; rien ne s'installe sans l'avoir demandé"));
        t.u.installOnExit = true;
        const bool done = t.quit().wasOk();
        r.check (done && t.target.loadFileAsString() == "nouveau programme" && update::previousOf (t.target).loadFileAsString() == "ancien programme" && ! t.u.workFolder.exists(), u8 ("à la fermeture : la nouvelle prend la place, l'ancienne reste à côté"));
        juce::String from;
        r.check (update::countStart (t.home, "2.9.0", &from) == 1 && from == "2.8.0" && update::countStart (t.home, "2.9.0") == 2 && update::countStart (t.home, "2.9.0") == 3, u8 ("elle ne démarre pas : les essais sont comptés"));
        r.check (update::goBack (t.target).wasOk() && t.target.loadFileAsString() == "ancien programme" && update::countStart (t.home, "2.8.0") == 0, u8 ("retour à l'ancienne version"));
        update::markInstalled (t.home, "2.8.0", "2.9.0");
        update::countStart (t.home, "2.9.0");
        update::confirmStart (t.home);
        r.check (update::countStart (t.home, "2.9.0") == 0, u8 ("un démarrage réussi arrête la surveillance"));

        Run a (s);
        a.u.automatic = true;
        a.go();
        r.check (a.u.installOnExit && a.quit().wasOk() && a.target.loadFileAsString() == "nouveau programme", u8 ("option automatique : même chemin, sans clic"));
    }

    r.title (u8 ("Mise à jour : tout ce qui doit être refusé (T31)").toRawUTF8());
    {
        const auto refused = [&r] (Run& t, const char* what)
        {
            t.u.automatic = true;
            t.go();
            const auto e = t.u.getDownloadError();
            r.check (! t.u.isInstallable() && t.quit().failed() && t.untouched() && e.isNotEmpty() && t.home.getChildFile ("maj").getNumberOfChildFiles (juce::File::findFiles) == 0, u8 (what) + " : " + e);
        };
        { Site s ("2.9.0", "n"); s.cutAt = 60; Run t (s); refused (t, "connexion coupée au milieu"); s.cutAt = -1; t.go(); r.check (t.u.isInstallable(), u8 ("(et le deuxième essai marche)")); }
        { Site s ("2.9.0", "n"); s.zip[30] = (char) (s.zip[30] ^ 1); Run t (s); refused (t, "archive modifiée en route"); }
        { Site s ("2.9.0", "n"); s.manifest[20] = 'x'; Run t (s); refused (t, "description modifiée"); r.check (s.asked == 3, u8 ("(l'archive n'a même pas été demandée)")); }
        { Site s ("2.9.0", "n"); s.signature.setSize (0); s.signature = bytes ("faux"); Run t (s); refused (t, "fausse signature"); }
        { Site s ("2.9.0", "n"); s.describe ("2.7.0"); Run t (s); refused (t, "ancienne version bien signée, rejouée"); }
        { Site s ("2.9.0", "n"); s.describe ("2.8.0"); Run t (s); refused (t, "même version"); }
        { Site s ("2.9.0", "n"); s.describe ("3.0.0"); Run t (s); refused (t, "description d'une autre version"); }
        { Site s ("2.9.0", "n"); s.describe ("2.9.0", "VoixLab/LISEZ-MOI.txt"); Run t (s); refused (t, "mauvais fichier dans l'archive"); }
        { Site s ("2.9.0", "n"); Run t (s); t.works = false; refused (t, "la nouvelle version ne démarre pas ici"); }
        {
            Site s ("2.9.0", "n");
            Run t (s);
            t.u.automatic = true;
            t.go();
            update::previousOf (t.target).getChildFile ("x").create();                 // l'ancien exe ne peut pas être mis de côté
            const auto res = t.quit();
            r.check (res.failed() && t.target.loadFileAsString() == "ancien programme" && ! t.target.getSiblingFile ("VoixLab.nouveau.exe").exists(), u8 ("remplacement impossible : l'ancienne reste en place : ") + res.getErrorMessage());
        }
    }

    r.title (u8 ("Mise à jour : version pas signée").toRawUTF8());
    {
        Site s ("2.9.0", "n");
        Run t (s);
        s.serve (t.u, false);
        t.u.automatic = true;
        t.go();
        r.check (t.u.getState() == UpdateChecker::State::ready && ! t.u.isInstallable() && t.quit().failed() && t.u.getDownloadedFile().getParentDirectory() == t.u.downloadFolder && t.untouched(), u8 ("rangée dans Téléchargements, jamais installée toute seule"));
        Run b (s);
        b.u.publicKey = {};                                                           // VoixLab tel qu'il est publié aujourd'hui
        b.u.automatic = true;
        b.go();
        r.check (! b.u.canInstall() && b.u.getDownloadedFile().existsAsFile() && b.quit().failed(), u8 ("sans clé publique : téléchargement seulement"));
        Site c ("2.9.0", "n");
        Run d (c);
        d.u.publicKey = {};
        d.u.fetch = [&c, inner = d.u.fetch] (const juce::String& url, juce::OutputStream& out, std::function<bool (juce::int64)> f) { if (url.endsWith (c.name())) { auto bad = c.zip; bad[5] = (char) (bad[5] ^ 1); out.write (bad.getData(), bad.getSize()); return f ((juce::int64) bad.getSize()); } return inner (url, out, f); };
        d.go();
        r.check (d.u.getDownloadError().isNotEmpty() && d.home.getChildFile ("Downloads").getNumberOfChildFiles (juce::File::findFiles) == 0, u8 ("fichier différent de celui publié : supprimé"));
        juce::MemoryInputStream abc ("abc", 3, false);
        r.check (UpdateChecker::sha256 (abc) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", "SHA-256 (exemple officiel)");
    }
}
