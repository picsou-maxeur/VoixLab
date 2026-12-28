#include "Updates.h"
#include "Packs.h"

namespace update
{
namespace
{
juce::String tr (const char* s) { return juce::String::fromUTF8 (s); }
juce::Result fail (const char* why) { return juce::Result::fail (tr (why)); }
juce::String hashOf (const juce::File& f) { juce::FileInputStream in (f); return in.openedOk() ? UpdateChecker::sha256 (in) : juce::String(); }
juce::File startsFile (const juce::File& folder) { return folder.getChildFile ("maj.json"); }
}

bool signatureIsGood (const juce::MemoryBlock& text, const juce::MemoryBlock& signature, const juce::String& key)
{
    juce::BigInteger n, s, m;
    n.parseString (key, 16);
    const size_t size = (size_t) (n.getHighestBit() + 8) / 8;
    if (key.isEmpty() || size < 64 || signature.getSize() != size) return false;
    s.parseString (juce::String::toHexString (signature.getData(), (int) signature.getSize(), 0), 16);
    if (s.isZero() || s.compare (n) >= 0) return false;
    // s puissance 65537 modulo n : seize carrés, puis une multiplication
    m = s;
    for (int i = 0; i < 16; ++i) { m *= m; m %= n; }
    m *= s;
    m %= n;
    // 00 01 FF … FF 00, puis « SHA-256 » en ASN.1, puis l'empreinte : comparé en entier, rien n'est laissé libre
    juce::MemoryInputStream in (text, false);
    const auto tail = "003031300d060960864801650304020105000420" + UpdateChecker::sha256 (in);
    const auto expected = "0001" + juce::String::repeatedString ("ff", (int) size - 2 - tail.length() / 2) + tail;
    return m.toString (16, (int) size * 2) == expected;
}

Release read (const juce::MemoryBlock& text, const juce::MemoryBlock& signature, const juce::String& key, const juce::String& current)
{
    Release r;
    const auto refuse = [&r] (const char* why) { r = {}; r.error = tr (why); return r; };
    if (! signatureIsGood (text, signature, key)) return refuse ("Cette version n'est pas signée par l'auteur de VoixLab : rien n'a été installé.");
    const auto v = juce::JSON::parse (text.toString());
    r.version = v["version"].toString();
    r.file = v["file"].toString();
    r.sha256 = v["sha256"].toString().toLowerCase();
    r.exe = v["exe"].toString();
    r.exeSha256 = v["exeSha256"].toString().toLowerCase();
    r.size = (juce::int64) v["size"];
    const auto isHash = [] (const juce::String& s) { return s.length() == 64 && s.containsOnly ("0123456789abcdef"); };
    if (r.version.isEmpty() || ! r.version.containsOnly ("0123456789.") || r.size <= 0 || ! isHash (r.sha256) || ! isHash (r.exeSha256) || r.exe.isEmpty() || r.file != juce::File::createLegalFileName (r.file))
        return refuse ("La description de cette version est illisible : rien n'a été installé.");
    if (UpdateChecker::compareVersions (r.version, current) <= 0) return refuse ("Cette version n'est pas plus récente que la tienne : rien n'a été installé.");
    return r;
}

juce::Result extract (const juce::File& zip, const Release& r, const juce::File& exe)
{
    if (zip.getSize() != r.size || hashOf (zip) != r.sha256) return fail ("Le fichier reçu ne correspond pas à celui publié : il a été supprimé.");
    juce::ZipFile z (zip);
    const auto* e = z.getEntry (r.exe);
    exe.deleteFile();
    if (e == nullptr || e->isSymbolicLink || e->uncompressedSize > (200 << 20) || exe.getParentDirectory().createDirectory().failed()
        || ! packs::unpack (z, r.exe, exe, e->uncompressedSize, nullptr, false) || hashOf (exe) != r.exeSha256)
    {
        exe.deleteFile();
        return fail ("L'archive reçue ne contient pas le bon VoixLab.exe : rien n'a été installé.");
    }
    exe.setExecutePermission (true);
    return juce::Result::ok();
}

bool tryOut (const juce::File& exe)
{
    juce::ChildProcess p;
    return p.start (juce::StringArray { exe.getFullPathName(), kSelfTest }, 0) && p.waitForProcessToFinish (30000) && p.getExitCode() == 0;
}

juce::File previousOf (const juce::File& target) { return target.getSiblingFile (target.getFileNameWithoutExtension() + ".ancien" + target.getFileExtension()); }

juce::Result install (const juce::File& target, const juce::File& fresh, const juce::String& sha256)
{
    const auto old = previousOf (target), next = target.getSiblingFile (target.getFileNameWithoutExtension() + ".nouveau" + target.getFileExtension());
    next.deleteFile();
    // d'abord à côté, et relu : le disque peut être plein, ou un antivirus passer par là
    if (! fresh.copyFileTo (next) || hashOf (next) != sha256) { next.deleteFile(); return fail ("Impossible d'écrire à côté de VoixLab.exe : l'ancienne version reste en place."); }
    next.setExecutePermission (true);
    if ((old.exists() && ! old.deleteFile()) || ! target.moveFileTo (old)) { next.deleteFile(); return fail ("L'ancienne version n'a pas pu être mise de côté : elle reste en place."); }
    if (! next.moveFileTo (target)) { old.moveFileTo (target); next.deleteFile(); return fail ("La nouvelle version n'a pas pu être mise en place : l'ancienne est revenue."); }
    return juce::Result::ok();
}

juce::Result goBack (const juce::File& target)
{
    const auto old = previousOf (target), bad = target.getSiblingFile (target.getFileNameWithoutExtension() + ".rate" + target.getFileExtension());
    if (! old.existsAsFile()) return fail ("L'ancienne version n'est plus là.");
    bad.deleteFile();
    if (! target.moveFileTo (bad)) return fail ("La version actuelle n'a pas pu être retirée.");
    if (! old.moveFileTo (target)) { bad.moveFileTo (target); return fail ("L'ancienne version n'a pas pu être remise."); }
    return juce::Result::ok();
}

void markInstalled (const juce::File& folder, const juce::String& from, const juce::String& to)
{
    auto* o = new juce::DynamicObject();
    const juce::var v (o);
    o->setProperty ("from", from);
    o->setProperty ("to", to);
    o->setProperty ("starts", 0);
    startsFile (folder).replaceWithText (juce::JSON::toString (v));
}

int countStart (const juce::File& folder, const juce::String& version, juce::String* from)
{
    const auto f = startsFile (folder);
    const auto v = juce::JSON::parse (f.loadFileAsString());
    if (v.getDynamicObject() == nullptr) return 0;
    if (v["to"].toString() != version) { f.deleteFile(); return 0; }             // l'ancienne a été remise à la main
    const int n = (int) v["starts"] + 1;
    v.getDynamicObject()->setProperty ("starts", n);
    f.replaceWithText (juce::JSON::toString (v));
    if (from != nullptr) *from = v["from"].toString();
    return n;
}

void confirmStart (const juce::File& folder) { startsFile (folder).deleteFile(); }
}

//==============================================================================
UpdateChecker::UpdateChecker (juce::String v) : juce::Thread ("VoixLab - nouvelle version ?"), current (std::move (v))
{
    fetch = [this] (const juce::String& url, juce::OutputStream& out, std::function<bool (juce::int64)> onBytes) { return fetchFromWeb (url, out, std::move (onBytes)); };
}

UpdateChecker::~UpdateChecker()
{
    signalThreadShouldExit();
    {
        const juce::ScopedLock sl (streamLock);
        if (stream != nullptr) stream->cancel();        // ne pas attendre le réseau à la fermeture
    }
    stopThread (8000);
    masterReference.clear();
}

/** Le fil précédent a rendu son résultat, mais il peut lui rester quelques instructions à finir. */
bool UpdateChecker::rested() { return ! isThreadRunning() || waitForThreadToExit (2000); }

void UpdateChecker::check (std::function<void (Result)> done)
{
    if (isBusy() || ! rested()) return;
    callback = std::move (done);
    state = State::checking;
    ++changes;
    startThread (juce::Thread::Priority::low);
}

void UpdateChecker::download()
{
    if (isBusy() || ! canDownload() || ! rested()) return;
    state = State::downloading;
    downloadError = {};
    progress = 0.0f;
    ++changes;
    startThread (juce::Thread::Priority::low);
}

void UpdateChecker::cancelDownload()
{
    if (state != State::downloading) return;
    signalThreadShouldExit();
    const juce::ScopedLock sl (streamLock);
    if (stream != nullptr) stream->cancel();
}

int UpdateChecker::compareVersions (const juce::String& a, const juce::String& b)
{
    auto parts = [] (const juce::String& v)
    {
        juce::StringArray p;
        p.addTokens (v.trim().trimCharactersAtStart ("vV"), ".-+ ", "");
        return p;
    };
    const auto x = parts (a), y = parts (b);
    for (int i = 0; i < juce::jmax (x.size(), y.size()); ++i)
    {
        const int p = i < x.size() ? x[i].getIntValue() : 0, q = i < y.size() ? y[i].getIntValue() : 0;
        if (p != q) return p < q ? -1 : 1;
    }
    return 0;
}

UpdateChecker::Result UpdateChecker::parse (const juce::String& text, const juce::String& current)
{
    Result r;
    const auto json = juce::JSON::parse (text);
    const auto tag = json.getProperty ("tag_name", {}).toString().trim();
    if (tag.isEmpty() || ! tag.trimCharactersAtStart ("vV").containsOnly ("0123456789.")) { r.error = juce::String::fromUTF8 ("La réponse du projet est illisible. Réessaie plus tard."); return r; }
    r.ok = true;
    r.version = tag.trimCharactersAtStart ("vV");
    const int order = compareVersions (tag, current);
    r.newer = order > 0;
    r.ahead = order < 0;
    r.notes = json.getProperty ("body", {}).toString().replace ("\r\n", "\n").substring (0, 20000).trim();
    // On n'ouvre et on ne télécharge que ce qui appartient au projet, quoi que réponde le serveur
    const auto base = juce::String (kProjectPage) + "/";
    const auto url = json.getProperty ("html_url", {}).toString();
    r.url = url.startsWith (base) ? url : base + "releases";
    if (const auto* assets = json["assets"].getArray())
        for (auto& a : *assets)
        {
            const auto name = a["name"].toString(), link = a["browser_download_url"].toString();
            const bool archive = name.endsWithIgnoreCase (".zip") && name.startsWithIgnoreCase ("VoixLab") && ! name.containsIgnoreCase ("github") && ! name.containsAnyOf ("/\\:");
            if (! link.startsWith (base + "releases/download/")) continue;
            if (name == update::kManifest) r.manifest = link;
            if (name == update::kSignature) r.signature = link;
            if (! archive || r.asset.isNotEmpty()) continue;
            r.asset = link;
            r.assetName = name;
            r.size = (juce::int64) a["size"];
            const auto digest = a["digest"].toString();
            if (digest.startsWith ("sha256:")) r.sha256 = digest.substring (7).toLowerCase();
        }
    return r;
}

bool UpdateChecker::fetchFromWeb (const juce::String& url, juce::OutputStream& out, std::function<bool (juce::int64)> onBytes)
{
    {
        const juce::ScopedLock sl (streamLock);
        stream = std::make_unique<juce::WebInputStream> (juce::URL (url), false);
        stream->withExtraHeaders ("User-Agent: VoixLab\r\nAccept: " + juce::String (url.contains ("api.github.com") ? "application/vnd.github+json" : "application/octet-stream")).withConnectionTimeout (9000).withNumRedirectsToFollow (5);
    }
    bool ok = ! threadShouldExit() && stream->connect (nullptr);
    httpStatus = ok ? stream->getStatusCode() : 0;
    ok = ok && httpStatus == 200;
    juce::HeapBlock<char> buf (1 << 16);
    for (juce::int64 total = 0; ok;)
    {
        const int n = stream->read (buf, 1 << 16);
        if (n < 0) ok = false;
        if (n <= 0) break;
        total += n;
        ok = out.write (buf, (size_t) n) && ! threadShouldExit() && (onBytes == nullptr || onBytes (total));
    }
    const juce::ScopedLock sl (streamLock);
    stream = nullptr;
    return ok && ! threadShouldExit();
}

void UpdateChecker::post (std::function<void()> fn)
{
    juce::WeakReference<UpdateChecker> weak (this);
    juce::MessageManager::callAsync ([weak, fn = std::move (fn)] { if (weak != nullptr) fn(); });
}

void UpdateChecker::run()
{
    auto u8 = [] (const char* s) { return juce::String::fromUTF8 (s); };
    if (state == State::checking)
    {
        juce::MemoryOutputStream out;
        const bool got = fetch ("https://api.github.com/repos/picsou-maxeur/VoixLab/releases/latest", out, [] (juce::int64 n) { return n < (4 << 20); });
        Result r;
        if (got) r = parse (out.toUTF8(), current);
        else if (httpStatus == 404) { r.nothing = true; r.error = u8 ("La page du projet ne propose aucune version pour l'instant. Ta version marche normalement."); }
        else r.error = u8 ("Impossible de joindre la page du projet. Vérifie ta connexion, puis réessaie.");
        post ([this, r]
        {
            last = r;
            if (state == State::checking) state = State::idle;
            ++changes;
            if (onResult) onResult (r);
            if (const auto fn = std::exchange (callback, nullptr)) fn (r);
        });
        return;
    }

    // Version signée : sa description d'abord. Une signature fausse arrête tout avant le moindre téléchargement
    const auto r = last;
    juce::String error;
    update::Release signedRelease;
    const bool installable = canInstall() && r.manifest.isNotEmpty() && r.signature.isNotEmpty();
    if (installable)
    {
        juce::MemoryOutputStream text, sig;
        const auto small = [this] (juce::int64 n) { return n < (64 << 10) && ! threadShouldExit(); };
        if (! fetch (r.manifest, text, small) || ! fetch (r.signature, sig, small)) error = u8 ("Téléchargement interrompu. Rien n'a changé, tu peux réessayer.");
        else signedRelease = update::read (text.getMemoryBlock(), sig.getMemoryBlock(), publicKey, current);
        if (error.isEmpty()) error = signedRelease.error;
        if (error.isEmpty() && (compareVersions (signedRelease.version, r.version) != 0 || signedRelease.file != r.assetName)) error = u8 ("La description signée ne correspond pas à la version publiée : rien n'a été installé.");
    }

    // Téléchargement : à côté, contrôlé, puis mis en place d'un coup
    const auto folder = installable ? workFolder : downloadFolder;
    const auto size = installable ? signedRelease.size : r.size;
    const auto dest = folder.getChildFile (juce::File::createLegalFileName (r.assetName)), exe = workFolder.getChildFile ("VoixLab.exe");
    if (error.isEmpty())
    {
        juce::TemporaryFile temp (dest);
        juce::int64 lastBytes = 0;
        {
            const bool folderOk = folder.createDirectory().wasOk();          // (avant d'ouvrir le fichier)
            juce::FileOutputStream out (temp.getFile());
            if (! folderOk || ! out.openedOk()) error = u8 (installable ? "Impossible d'écrire sur ce disque." : "Impossible d'écrire dans Téléchargements.");
            else if (! fetch (r.asset, out, [&] (juce::int64 n) { lastBytes = n; progress = size > 0 ? juce::jlimit (0.0f, 1.0f, (float) ((double) n / (double) size)) : 0.0f; return ! threadShouldExit() && (size <= 0 || n <= size); }))
                error = threadShouldExit() ? u8 ("Téléchargement annulé.") : u8 ("Téléchargement interrompu. Rien n'a changé, tu peux réessayer.");
        }
        if (error.isEmpty() && size > 0 && lastBytes != size) error = u8 ("Le fichier reçu est incomplet : il a été supprimé.");
        if (error.isEmpty() && ! installable && r.sha256.isNotEmpty())
        {
            juce::FileInputStream in (temp.getFile());
            if (sha256 (in) != r.sha256) error = u8 ("Le fichier reçu ne correspond pas à celui publié : il a été supprimé.");
        }
        if (error.isEmpty() && installable)
        {
            if (const auto done = update::extract (temp.getFile(), signedRelease, exe); done.failed()) error = done.getErrorMessage();
            else if (! tryOut (exe)) { exe.deleteFile(); error = u8 ("La nouvelle version ne démarre pas sur ce PC : rien n'a été installé."); }
        }
        else if (error.isEmpty() && ! temp.overwriteTargetFileWithTemporary()) error = u8 ("Impossible d'écrire dans Téléchargements.");
    }
    post ([this, error, dest, exe, installable, signedRelease]
    {
        downloadError = error;
        file = error.isEmpty() && ! installable ? dest : juce::File();
        fresh = error.isEmpty() && installable ? exe : juce::File();
        release = signedRelease;
        state = error.isEmpty() ? State::ready : State::idle;
        installOnExit = automatic && isInstallable();
        ++changes;
    });
}

std::function<juce::Result()> UpdateChecker::getInstaller (const juce::File& target, const juce::File& settingsFolder) const
{
    if (! isInstallable() || ! installOnExit) return {};
    return [target, settingsFolder, exe = fresh, r = release, from = current, folder = workFolder]
    {
        const auto done = update::install (target, exe, r.exeSha256);
        if (done.wasOk()) { update::markInstalled (settingsFolder, from, r.version); folder.deleteRecursively(); }
        return done;
    };
}

/** SHA-256 (FIPS 180-4). */
juce::String UpdateChecker::sha256 (juce::InputStream& in)
{
    static const juce::uint32 k[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
        0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
        0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2 };
    juce::uint32 h[8] = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 };
    auto rot = [] (juce::uint32 x, int n) { return (x >> n) | (x << (32 - n)); };
    auto block = [&] (const juce::uint8* p)
    {
        juce::uint32 w[64];
        for (int i = 0; i < 16; ++i) w[i] = juce::ByteOrder::bigEndianInt (p + 4 * i);
        for (int i = 16; i < 64; ++i) w[i] = w[i - 16] + (rot (w[i - 15], 7) ^ rot (w[i - 15], 18) ^ (w[i - 15] >> 3)) + w[i - 7] + (rot (w[i - 2], 17) ^ rot (w[i - 2], 19) ^ (w[i - 2] >> 10));
        juce::uint32 v[8];
        std::copy (h, h + 8, v);
        for (int i = 0; i < 64; ++i)
        {
            const auto t1 = v[7] + (rot (v[4], 6) ^ rot (v[4], 11) ^ rot (v[4], 25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + k[i] + w[i];
            const auto t2 = (rot (v[0], 2) ^ rot (v[0], 13) ^ rot (v[0], 22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
            for (int j = 7; j > 0; --j) v[j] = v[j - 1];
            v[4] += t1;
            v[0] = t1 + t2;
        }
        for (int i = 0; i < 8; ++i) h[i] += v[i];
    };
    juce::HeapBlock<juce::uint8> buf (1 << 16);
    juce::uint8 rest[128] = {};
    int held = 0;
    juce::uint64 total = 0;
    for (;;)
    {
        int n = in.read (buf, 1 << 16);
        if (n <= 0) break;
        total += (juce::uint64) n;
        const auto* p = buf.get();
        while (n > 0)
        {
            const int take = juce::jmin (64 - held, n);
            std::copy (p, p + take, rest + held);
            held += take; p += take; n -= take;
            if (held == 64) { block (rest); held = 0; }
        }
    }
    rest[held++] = 0x80;
    std::fill (rest + held, rest + 128, (juce::uint8) 0);
    const int end = held > 56 ? 128 : 64;
    for (int i = 0; i < 8; ++i) rest[end - 1 - i] = (juce::uint8) ((total * 8) >> (8 * i));
    block (rest);
    if (end == 128) block (rest + 64);
    juce::String out;
    for (auto x : h) out << juce::String::toHexString ((int) x).paddedLeft ('0', 8);
    return out;
}
