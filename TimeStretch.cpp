#include "TimeStretch.h"
#include "FFT.h"

namespace stretch
{
namespace
{
using cf = std::complex<float>;

std::vector<float> hann (int n)
{
    std::vector<float> w ((size_t) n);
    for (int i = 0; i < n; ++i) w[(size_t) i] = (float) (0.5 - 0.5 * std::cos (2.0 * juce::MathConstants<double>::pi * i / n));
    return w;
}

/** Correspondance entre le temps d'origine et le temps étiré : les attaques passent à vitesse normale (elles restent
    nettes), le reste absorbe la différence. La durée totale est exacte. */
struct TimeMap
{
    std::vector<double> in, out;             // points d'appui, croissants
    std::vector<double> locked;              // débuts (temps étiré) des passages à vitesse normale
    double toInput (double o) const
    {
        const auto it = std::upper_bound (out.begin(), out.end(), o);
        const size_t i = it == out.begin() ? 0 : juce::jmin ((size_t) (it - out.begin()) - 1, out.size() - 2);
        return in[i] + (o - out[i]) * (in[i + 1] - in[i]) / juce::jmax (1.0e-9, out[i + 1] - out[i]);
    }
};

/** Repère les attaques (hausse soudaine de l'énergie, surtout dans l'aigu). */
std::vector<double> findAttacks (const std::vector<std::vector<float>>& x, double rate)
{
    const int N = rate > 60000.0 ? 2048 : 1024, H = N / 4, bins = N / 2 + 1, len = (int) x[0].size();
    vdsp::RealFFT fft (N);
    const auto w = hann (N);
    std::vector<float> buf ((size_t) N), now ((size_t) bins), last ((size_t) bins, 0.0f), rise;
    std::vector<cf> s ((size_t) bins);
    for (int f = 0; f * H < len + N; ++f)
    {
        const int p0 = f * H - N / 2;
        for (int i = 0; i < N; ++i)
        {
            const int p = p0 + i;
            float v = 0.0f;
            if (p >= 0 && p < len) for (auto& c : x) v += c[(size_t) p];
            buf[(size_t) i] = v * w[(size_t) i];
        }
        fft.forward (buf.data(), s.data());
        double up = 0.0, all = 1.0e-9;
        for (int k = 2; k < bins; ++k)
        {
            now[(size_t) k] = std::sqrt (std::abs (s[(size_t) k]));                 // (échelle compressée : les attaques douces comptent aussi)
            up += juce::jmax (0.0f, now[(size_t) k] - last[(size_t) k]);
            all += now[(size_t) k] + last[(size_t) k];
        }
        rise.push_back ((float) (up / all) * (all > 1.0 * bins * 0.02 ? 1.0f : 0.0f));
        std::swap (now, last);
    }
    std::vector<double> found;
    const int around = juce::jmax (3, (int) (0.08 * rate / H));
    double lastAt = -1.0e9;
    for (int f = 1; f + 1 < (int) rise.size(); ++f)
    {
        const float v = rise[(size_t) f];
        if (v < 0.22f || v < rise[(size_t) (f - 1)] || v <= rise[(size_t) (f + 1)]) continue;
        double mean = 0; int n = 0;
        for (int k = juce::jmax (0, f - around); k < juce::jmin ((int) rise.size(), f + around); ++k, ++n) mean += rise[(size_t) k];
        if (v < 2.0 * mean / n) continue;
        // position précise : là où l'énergie monte le plus d'un coup
        const int ms = juce::jmax (1, (int) (rate * 0.001));
        auto energy = [&] (int a, int b) { double e = 0; for (int i = juce::jmax (0, a); i < juce::jmin (len, b); ++i) for (auto& c : x) e += (double) c[(size_t) i] * c[(size_t) i]; return e / juce::jmax (1, b - a); };
        int at = f * H;
        double best = -1.0;
        const double floor = 1.0e-3 * energy (f * H - 10 * ms, f * H + 25 * ms) + 1.0e-12;
        for (int j = f * H - 6 * ms; j < f * H + 20 * ms; j += juce::jmax (1, ms / 2))
            if (const double r = std::log ((energy (j, j + 3 * ms) + floor) / (energy (j - 6 * ms, j) + floor)); r > best) { best = r; at = j; }
        if (at - lastAt < 0.05 * rate) continue;
        found.push_back (lastAt = at);
    }
    return found;
}

TimeMap makeMap (const std::vector<double>& attacks, int len, int outLen, double factor, double before, double after)
{
    TimeMap m;
    m.in.push_back (0.0);
    m.out.push_back (0.0);
    const double room = before + after;
    for (size_t i = 0; i < attacks.size(); ++i)
    {
        const double p = attacks[i], q = p * factor;
        const double ia = p - before, ib = p + after, oa = q - before, ob = q + after;
        // il faut de la place avant (depuis le dernier point) et après (jusqu'à la fin)
        if (ia - m.in.back() < room * 0.25 || oa - m.out.back() < room * 0.25 || ib > len - 8 || ob > outLen - 8) continue;
        m.locked.push_back (oa);
        m.in.push_back (ia);  m.out.push_back (oa);
        m.in.push_back (ib);  m.out.push_back (ob);
    }
    m.in.push_back (len);
    m.out.push_back (outLen);
    return m;
}

/** Vocodeur de phase : la phase de chaque pic avance comme dans l'original, ses voisins le suivent. Aux attaques, les
    sons qui démarrent reprennent leur phase d'origine : ils claquent comme avant. */
bool vocode (const std::vector<std::vector<float>>& in, std::vector<std::vector<float>>& out, const TimeMap& map, int N, double rate,
             double loHz, double hiHz, const std::function<bool()>& stop)
{
    const int H = N / 4, bins = N / 2 + 1, chans = (int) in.size(), len = (int) in[0].size(), outLen = (int) out[0].size();
    vdsp::RealFFT fft (N);
    const auto w = hann (N);
    std::vector<float> buf ((size_t) N), mag ((size_t) bins), magBefore ((size_t) bins);
    using Spec = std::vector<std::vector<cf>>;
    Spec now ((size_t) chans, std::vector<cf> ((size_t) bins)), before = now, prev = now;       // analyse à t, à t - H, synthèse précédente
    auto load = [&] (int c, double centre, std::vector<cf>& s)
    {
        const int p0 = (int) std::lround (centre) - N / 2;
        for (int i = 0; i < N; ++i) { const int p = p0 + i; buf[(size_t) i] = p >= 0 && p < len ? in[(size_t) c][(size_t) p] * w[(size_t) i] : 0.0f; }
        fft.forward (buf.data(), s.data());
    };
    std::vector<int> peaks;
    std::vector<cf> rotor, part;
    size_t nextLock = 0;
    const float norm = 1.0f / 1.5f;                      // somme des Hann² à 75 % de recouvrement
    // Bande de fréquences dont s'occupe ce passage (raccords complémentaires de 60 Hz)
    std::vector<float> band ((size_t) bins);
    for (int k = 0; k < bins; ++k)
    {
        const double hz = k * rate / N;
        auto edge = [hz] (double at) { return juce::jlimit (0.0, 1.0, (hz - at) / 60.0 + 0.5); };
        band[(size_t) k] = (float) ((loHz <= 0.0 ? 1.0 : edge (loHz)) * (hiHz <= 0.0 ? 1.0 : 1.0 - edge (hiHz)));
    }
    for (int f = 0; f * H - N / 2 < outLen; ++f)
    {
        if (stop && stop()) return false;
        const double t = map.toInput ((double) f * H);
        bool attack = false;
        while (nextLock < map.locked.size() && map.locked[nextLock] <= (double) f * H) { attack = true; ++nextLock; }
        std::fill (mag.begin(), mag.end(), 0.0f);
        std::fill (magBefore.begin(), magBefore.end(), 0.0f);
        for (int c = 0; c < chans; ++c)
        {
            load (c, t, now[(size_t) c]);
            if (f > 0) load (c, t - H, before[(size_t) c]);
            for (int k = 0; k < bins; ++k) { mag[(size_t) k] += std::norm (now[(size_t) c][(size_t) k]); magBefore[(size_t) k] += std::norm (before[(size_t) c][(size_t) k]); }
        }
        if (f > 0)
        {
            peaks.clear();
            for (int k = 1; k < bins - 1; ++k)
            {
                const float m = mag[(size_t) k];
                if (m >= mag[(size_t) (k - 1)] && m > mag[(size_t) (k + 1)] && (k < 2 || m > mag[(size_t) (k - 2)]) && (k > bins - 3 || m > mag[(size_t) (k + 2)])) peaks.push_back (k);
            }
            if (peaks.empty()) peaks.push_back (1);
            rotor.assign (peaks.size(), cf (1.0f, 0.0f));
            for (size_t i = 0; i < peaks.size(); ++i)
            {
                const auto p = (size_t) peaks[i];
                if (attack && mag[p] > 2.0f * magBefore[p]) continue;                 // ce son démarre : phase d'origine
                cf z (0.0f, 0.0f);
                for (int c = 0; c < chans; ++c) z += prev[(size_t) c][p] * std::conj (before[(size_t) c][p]);
                const float a = std::abs (z);
                if (a > 1.0e-20f) rotor[i] = z / a;
            }
            // zone d'un pic : jusqu'au creux qui le sépare du suivant
            size_t i = 0;
            int edge = 0;
            auto findEdge = [&] { edge = bins; if (i + 1 < peaks.size()) { edge = peaks[i]; float lo = mag[(size_t) edge]; for (int k = peaks[i]; k <= peaks[i + 1]; ++k) if (mag[(size_t) k] < lo) { lo = mag[(size_t) k]; edge = k; } } };
            findEdge();
            for (int k = 0; k < bins; ++k)
            {
                while (k >= edge && i + 1 < peaks.size()) { ++i; findEdge(); }
                for (int c = 0; c < chans; ++c) now[(size_t) c][(size_t) k] *= rotor[i];
            }
        }
        for (int c = 0; c < chans; ++c)
        {
            auto& s = now[(size_t) c];
            s[0].imag (0.0f);
            s[(size_t) (bins - 1)].imag (0.0f);
            part.resize ((size_t) bins);
            for (int k = 0; k < bins; ++k) part[(size_t) k] = s[(size_t) k] * band[(size_t) k];
            fft.inverse (part.data(), buf.data());
            const int p0 = f * H - N / 2;
            for (int k = juce::jmax (0, -p0); k < N && p0 + k < outLen; ++k) out[(size_t) c][(size_t) (p0 + k)] += buf[(size_t) k] * w[(size_t) k] * norm;
        }
        std::swap (prev, now);
    }
    return true;
}
/** À quel point une fenêtre de N échantillons étale le son dans cette bande (0 = concentré sur peu de cases). */
double spread (const std::vector<std::vector<float>>& x, double rate, double loHz, double hiHz, int N)
{
    const int len = (int) x[0].size(), H = N / 4, k0 = (int) std::ceil (loHz * N / rate), k1 = (int) (hiHz * N / rate);
    const int step = juce::jmax (1, len / H / 700);                        // (700 trames suffisent pour juger)
    vdsp::RealFFT fft (N);
    const auto w = hann (N);
    std::vector<float> buf ((size_t) N);
    std::vector<cf> s ((size_t) (N / 2 + 1));
    double l1 = 0.0, l2 = 1.0e-12, count = 1.0;
    for (int f = 0; f * H < len + N / 2; f += step)
    {
        const int p0 = f * H - N / 2;
        for (int i = 0; i < N; ++i)
        {
            const int p = p0 + i;
            float v = 0.0f;
            if (p >= 0 && p < len) for (auto& c : x) v += c[(size_t) p];
            buf[(size_t) i] = v * w[(size_t) i];
        }
        fft.forward (buf.data(), s.data());
        for (int k = k0; k <= k1; ++k) { const double m = std::norm (s[(size_t) k]); l1 += std::sqrt (m); l2 += m; ++count; }
    }
    return l1 / std::sqrt (l2 * count);
}

/** Des notes tenues gagnent à être analysées avec une fenêtre plus longue ; une voix ou une grosse caisse, non.
    (Seuils réglés sur des voix enregistrées et des accords : 0,87 à 1,04 pour les unes, 0,68 à 0,77 pour les autres.) */
bool sustained (const std::vector<std::vector<float>>& x, double rate, double loHz, double hiHz, int N, int longer, double limit)
{
    return spread (x, rate, loHz, hiHz, longer) < limit * spread (x, rate, loHz, hiHz, N);
}
} // namespace

bool process (const SoundData& in, int from, int to, double factor, juce::AudioBuffer<float>& out, const std::function<bool()>& stop)
{
    from = juce::jlimit (0, juce::jmax (0, in.frames - 1), from);
    to = juce::jlimit (from + 1, in.frames, to);
    factor = juce::jlimit (0.2, 5.0, factor);
    const int len = to - from, outLen = juce::jmax (2, (int) std::lround (len * factor));
    std::vector<std::vector<float>> x ((size_t) in.channels, std::vector<float> ((size_t) len)), y ((size_t) in.channels, std::vector<float> ((size_t) outLen, 0.0f));
    for (int c = 0; c < in.channels; ++c)
    {
        const auto* p = in.pcm.data() + (size_t) from * (size_t) in.channels + (size_t) c;
        for (int i = 0; i < len; ++i, p += in.channels) x[(size_t) c][(size_t) i] = (float) *p * in.scale;
    }
    int N = 512;                                              // ~ 43 ms à 48 kHz : le meilleur compromis pour une voix
    while (N < in.sampleRate * 0.03) N *= 2;
    const auto map = makeMap (findAttacks (x, in.sampleRate), len, outLen, factor, 0.014 * in.sampleRate, 0.012 * in.sampleRate);
    constexpr double low = 380.0, mid = 1500.0;
    const double fs = in.sampleRate;
    const int nLow = sustained (x, fs, 40.0, low, N, 4 * N, 0.82) ? 4 * N : N, nMid = sustained (x, fs, low, mid, N, 2 * N, 0.90) ? 2 * N : N;
    if (nLow == N && nMid == N) { if (! vocode (x, y, map, N, fs, 0.0, 0.0, stop)) return false; }
    else if (nLow == nMid)      { if (! vocode (x, y, map, nLow, fs, 0.0, mid, stop) || ! vocode (x, y, map, N, fs, mid, 0.0, stop)) return false; }
    else if (nMid == N)         { if (! vocode (x, y, map, nLow, fs, 0.0, low, stop) || ! vocode (x, y, map, N, fs, low, 0.0, stop)) return false; }
    else if (! vocode (x, y, map, nLow, fs, 0.0, low, stop) || ! vocode (x, y, map, nMid, fs, low, mid, stop) || ! vocode (x, y, map, N, fs, mid, 0.0, stop)) return false;
    out.setSize (in.channels, outLen);
    for (int c = 0; c < in.channels; ++c) out.copyFrom (c, 0, y[(size_t) c].data(), outLen);
    return true;
}
} // namespace stretch

//==============================================================================
StretchCache::StretchCache() : juce::Thread ("VoixLab hauteur et vitesse") { startThread (juce::Thread::Priority::low); }

StretchCache::~StretchCache()
{
    abandon = true;
    signalThreadShouldExit();
    notify();
    stopThread (5000);
    masterReference.clear();
}

StretchCache::Request StretchCache::describe (const SoundPtr& base, const SoundOptions& o)
{
    Request r;
    r.base = base;
    r.factor = stretch::factorFor (o);
    r.to = base->frames;
    if (base->lengthSeconds() > kWholeSeconds && o.isTrimmed())
    {
        r.from = (int) ((double) o.start * base->frames);
        r.to = (int) ((double) o.end * base->frames);
    }
    return r;
}

bool StretchCache::covers (const Item& i, const Request& r)
{
    return i.base == r.base && std::abs (i.factor - r.factor) < 1.0e-6 && i.from <= r.from && i.to >= r.to;
}

SoundPtr StretchCache::find (const SoundPtr& base, const SoundOptions& o)
{
    if (base == nullptr || stretch::factorFor (o) == 1.0) return base;
    const auto r = describe (base, o);
    const juce::ScopedLock sl (lock);
    for (auto& i : items) if (covers (i, r)) { i.used = ++clock; return i.data; }
    return nullptr;
}

void StretchCache::prepare (const SoundPtr& base, const SoundOptions& o, std::function<void (SoundPtr)> done)
{
    if (auto ready = find (base, o)) { waiting.erase (base->key); if (done) done (ready); return; }
    auto r = describe (base, o);
    if ((r.to - r.from) / base->sampleRate * r.factor > kMaxSeconds) { waiting.erase (base->key); if (done) done (nullptr); return; }
    {
        const juce::ScopedLock sl (lock);
        r.id = ++clock;
        // un calcul plus ancien pour ce son ne sert plus à rien
        queue.erase (std::remove_if (queue.begin(), queue.end(), [&] (const Request& q) { return q.base->key == base->key; }), queue.end());
        if (const auto it = waiting.find (base->key); it != waiting.end() && running.load() == it->second.id) abandon = true;
        queue.push_back (r);
    }
    waiting[base->key] = { r.id, std::move (done) };
    notify();
}

void StretchCache::cancel (const juce::String& key) { waiting.erase (key); }
void StretchCache::cancelAll() { waiting.clear(); }
bool StretchCache::isPreparing (const juce::String& key) const { return waiting.count (key) != 0; }
int StretchCache::countPreparing() const { return (int) waiting.size(); }

juce::int64 StretchCache::getBytes() const
{
    const juce::ScopedLock sl (lock);
    juce::int64 n = 0;
    for (auto& i : items) n += i.data->bytes();
    return n;
}

void StretchCache::run()
{
    while (! threadShouldExit())
    {
        Request r;
        {
            const juce::ScopedLock sl (lock);
            if (! queue.empty())
            {
                r = queue.back();                    // le dernier demandé d'abord
                queue.pop_back();
                running = r.id;
                abandon = false;
            }
        }
        if (r.base == nullptr) { wait (-1); continue; }

        juce::AudioBuffer<float> audio;
        std::shared_ptr<SoundData> made;
        if (stretch::process (*r.base, r.from, r.to, r.factor, audio, [this] { return threadShouldExit() || abandon.load(); }))
        {
            made = std::make_shared<SoundData>();
            made->key = r.base->key;
            made->displayName = r.base->displayName;
            made->file = r.base->file;
            made->setAudio (audio, r.base->sampleRate);
            // mêmes repères que l'original : partie utile, égalisation, place dans le fichier
            made->normGain = r.base->normGain;
            made->firstFrame = juce::jlimit (0, made->frames, (int) std::lround ((r.base->firstFrame - r.from) * r.factor));
            made->lastFrame = juce::jlimit (made->firstFrame, made->frames, (int) std::lround ((r.base->lastFrame - r.from) * r.factor));
            made->origin = (double) r.from / r.base->frames;
            made->span = (double) (r.to - r.from) / r.base->frames;
            const juce::ScopedLock sl (lock);
            items.push_back ({ r.base, made, r.factor, r.from, r.to, ++clock });
            // budget : les plus anciennes s'en vont (une version en cours de lecture reste vivante tant qu'on l'écoute)
            juce::int64 bytes = 0;
            for (auto& i : items) bytes += i.data->bytes();
            while (bytes > kBudget && items.size() > 1)
            {
                auto old = std::min_element (items.begin(), items.end(), [] (auto& a, auto& b) { return a.used < b.used; });
                bytes -= old->data->bytes();
                items.erase (old);
            }
        }
        running = 0;
        const bool dropped = made == nullptr && ! threadShouldExit();
        juce::WeakReference<StretchCache> weak (this);
        SoundPtr result = made;
        const auto key = r.base->key;
        const auto id = r.id;
        r = {};
        if (! dropped)
            juce::MessageManager::callAsync ([weak, key, id, result]
            {
                auto* self = weak.get();
                if (self == nullptr) return;
                const auto it = self->waiting.find (key);
                if (it == self->waiting.end() || it->second.id != id) return;     // demande plus récente, ou annulée
                auto fn = std::move (it->second.done);
                self->waiting.erase (it);
                if (fn) fn (result);
            });
    }
}
