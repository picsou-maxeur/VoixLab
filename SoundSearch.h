#pragma once
#include <string>
#include <algorithm>

/*
    Recherche « floue » de sons par nom.

    On veut retrouver un son même si on ne se souvient que vaguement de son nom :
      - majuscules / accents / tirets / underscores ignorés   ("Bruit_de_Pet" == "bruit de pet")
      - mots dans le désordre                                  ("pet bruit")
      - début de mot                                           ("applau" -> "applaudissements")
      - fautes de frappe (distance de Damerau-Levenshtein)     ("aplaudisement", "airhron")
      - écrit « à l'oreille » (clé phonétique simplifiée FR)   ("fé ta fète" ~ "fait ta fête")
      - lettres dans l'ordre (sous-séquence, façon fzf)        ("brdpt" -> "bruit de pet")
      - le nom du dossier compte aussi, avec un poids moindre

    score() renvoie ~0..1.3 ; en dessous de kMinScore le son n'est pas affiché.
*/

#include "../JuceIncludes.h"
#include <vector>

namespace soundsearch
{
constexpr float kMinScore = 0.42f;

/** minuscules, sans accents, tout ce qui n'est pas lettre/chiffre -> espace, espaces fusionnés.
    Coupe aussi les mots collés en camelCase ("BruitDePet" -> "bruit de pet"). */
inline juce::String normalise (const juce::String& input)
{
    juce::String out;
    out.preallocateBytes ((size_t) input.length() + 8);
    juce::juce_wchar prev = 0;

    for (auto p = input.getCharPointer(); ! p.isEmpty(); ++p)
    {
        juce::juce_wchar c = *p;

        // camelCase : minuscule suivie d'une majuscule -> espace
        if (juce::CharacterFunctions::isUpperCase (c) && juce::CharacterFunctions::isLowerCase (prev))
            out << ' ';
        prev = c;

        c = juce::CharacterFunctions::toLowerCase (c);
        switch (c)
        {
            case 0xe0: case 0xe1: case 0xe2: case 0xe3: case 0xe4: case 0xe5: c = 'a'; break;
            case 0xe7: c = 'c'; break;
            case 0xe8: case 0xe9: case 0xea: case 0xeb: c = 'e'; break;
            case 0xec: case 0xed: case 0xee: case 0xef: c = 'i'; break;
            case 0xf1: c = 'n'; break;
            case 0xf2: case 0xf3: case 0xf4: case 0xf5: case 0xf6: c = 'o'; break;
            case 0xf9: case 0xfa: case 0xfb: case 0xfc: c = 'u'; break;
            case 0xfd: case 0xff: c = 'y'; break;
            case 0x153: out << "oe"; continue;
            case 0xe6:  out << "ae"; continue;
            default: break;
        }

        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'))
            out << juce::String::charToString (c);
        else if (! out.endsWithChar (' ') && out.isNotEmpty())
            out << ' ';
    }
    return out.trim();
}

/** Clé phonétique très simplifiée (français + quelques cas anglais) pour un mot déjà normalisé. */
inline juce::String phoneticWord (juce::String w)
{
    if (w.length() <= 1) return w;

    auto rep = [&w] (const char* a, const char* b) { w = w.replace (a, b); };

    rep ("eaux", "o"); rep ("eau", "o"); rep ("au", "o");
    rep ("ph", "f"); rep ("qu", "k"); rep ("ck", "k"); rep ("sch", "x"); rep ("ch", "x"); rep ("sh", "x");
    rep ("ain", "in"); rep ("ein", "in"); rep ("aim", "in");
    rep ("ai", "e"); rep ("ei", "e"); rep ("ay", "e"); rep ("ey", "e");
    rep ("ee", "i"); rep ("oo", "ou");
    rep ("an", "a"); rep ("am", "a"); rep ("en", "a"); rep ("em", "a");
    rep ("on", "o"); rep ("om", "o"); rep ("un", "i"); rep ("in", "i"); rep ("im", "i");

    juce::String out;
    for (int i = 0; i < w.length(); ++i)
    {
        juce::juce_wchar c = w[i];
        const juce::juce_wchar next = i + 1 < w.length() ? w[i + 1] : 0;
        if (c == 'c') c = (next == 'e' || next == 'i' || next == 'y') ? 's' : 'k';
        else if (c == 'g' && (next == 'e' || next == 'i')) c = 'j';
        else if (c == 'q') c = 'k';
        else if (c == 'y') c = 'i';
        else if (c == 'z') c = 's';
        else if (c == 'w') c = 'v';
        else if (c == 'h') continue;                     // h muet
        if (out.isNotEmpty() && out.getLastCharacter() == c) continue;   // lettres doublées
        out << juce::String::charToString (c);
    }

    // lettres finales souvent muettes
    while (out.length() > 3)
    {
        const auto last = out.getLastCharacter();
        if (last == 's' || last == 't' || last == 'x' || last == 'd' || last == 'e' || last == 'p')
            out = out.dropLastCharacters (1);
        else
            break;
    }
    return out;
}

inline juce::String phonetic (const juce::String& normalised)
{
    juce::StringArray words;
    words.addTokens (normalised, " ", "");
    for (auto& w : words) w = phoneticWord (w);
    return words.joinIntoString (" ");
}

/** Chaîne en UTF-32 : accès direct à chaque lettre (l'UTF-8 de juce::String oblige à reparcourir). */
using U32 = std::u32string;

inline U32 toU32 (const juce::String& s)
{
    U32 out;
    out.reserve ((size_t) s.length());
    for (auto p = s.getCharPointer(); ! p.isEmpty();)
        out.push_back ((char32_t) p.getAndAdvance());
    return out;
}

inline bool startsWith (const U32& s, const U32& prefix)
{
    return s.size() >= prefix.size() && std::equal (prefix.begin(), prefix.end(), s.begin());
}

/** Distance de Damerau-Levenshtein restreinte (inversion de 2 lettres = 1 faute).
    S'arrête dès qu'on dépasse maxD (renvoie alors maxD + 1). */
inline int editDistance (const U32& a, const U32& b, int maxD = 1000)
{
    constexpr int kMax = 48;
    const int n = std::min ((int) a.size(), kMax), m = std::min ((int) b.size(), kMax);
    if (std::abs (n - m) > maxD) return maxD + 1;
    if (n == 0) return m;
    if (m == 0) return n;

    int rows[3][kMax + 1];
    int* prev2 = rows[0]; int* prev = rows[1]; int* cur = rows[2];
    for (int j = 0; j <= m; ++j) prev[j] = j;

    for (int i = 1; i <= n; ++i)
    {
        cur[0] = i;
        int rowMin = cur[0];
        for (int j = 1; j <= m; ++j)
        {
            const int cost = a[(size_t) i - 1] == b[(size_t) j - 1] ? 0 : 1;
            int v = std::min ({ prev[j] + 1, cur[j - 1] + 1, prev[j - 1] + cost });
            if (i > 1 && j > 1 && a[(size_t) i - 1] == b[(size_t) j - 2] && a[(size_t) i - 2] == b[(size_t) j - 1])
                v = std::min (v, prev2[j - 2] + 1);
            cur[j] = v;
            rowMin = std::min (rowMin, v);
        }
        if (rowMin > maxD) return maxD + 1;
        int* t = prev2; prev2 = prev; prev = cur; cur = t;
    }
    return prev[m];
}

inline int editDistance (const juce::String& a, const juce::String& b) { return editDistance (toU32 (a), toU32 (b)); }

/** Les lettres de q apparaissent-elles dans l'ordre dans s ? Renvoie un score 0..1 (compacité). */
inline float subsequence (const U32& q, const U32& s)
{
    if (q.empty()) return 0.0f;
    size_t qi = 0; int first = -1, last = -1;
    for (size_t i = 0; i < s.size() && qi < q.size(); ++i)
        if (s[i] == q[qi])
        {
            if (first < 0) first = (int) i;
            last = (int) i;
            ++qi;
        }
    if (qi < q.size()) return 0.0f;
    const float span = (float) (last - first + 1);
    return juce::jlimit (0.0f, 1.0f, (float) q.size() / span);
}

/** Texte pré-calculé d'un son (évite de tout recalculer à chaque frappe). */
struct Indexed
{
    juce::StringArray words, phonWords, folderWords;
    juce::String compact;          // nom sans espaces
    juce::String full;             // nom normalisé complet
    std::vector<U32> w32, p32, f32, fp32;
    U32 compact32, full32;

    void build (const juce::String& name, const juce::String& folder)
    {
        full = normalise (name);
        words.clear(); words.addTokens (full, " ", ""); words.removeEmptyStrings();
        phonWords.clear();
        for (auto& w : words) phonWords.add (phoneticWord (w));
        folderWords.clear(); folderWords.addTokens (normalise (folder), " ", ""); folderWords.removeEmptyStrings();
        compact = full.removeCharacters (" ");

        w32.clear(); p32.clear(); f32.clear(); fp32.clear();
        for (auto& w : words)       w32.push_back (toU32 (w));
        for (auto& w : phonWords)   p32.push_back (toU32 (w));
        for (auto& w : folderWords) f32.push_back (toU32 (w));
        fp32 = f32;                 // pour le dossier : la « phonétique » est le mot lui-même (comme avant)
        compact32 = toU32 (compact);
        full32 = toU32 (" " + full);
    }
};

/** Requête préparée une seule fois (et pas une fois par son). */
struct Query
{
    juce::String text;
    std::vector<U32> words, phon;
    U32 spaced;                    // " " + requête complète
    U32 compact;

    bool isEmpty() const { return words.empty(); }
};

inline Query prepareQuery (const juce::String& normalisedQuery)
{
    Query q;
    q.text = normalisedQuery;
    juce::StringArray tokens;
    tokens.addTokens (normalisedQuery, " ", "");
    tokens.removeEmptyStrings();
    for (auto& t : tokens)
    {
        q.words.push_back (toU32 (t.substring (0, 40)));
        q.phon.push_back (toU32 (phoneticWord (t.substring (0, 40))));
    }
    q.spaced = toU32 (" " + normalisedQuery);
    q.compact = toU32 (normalisedQuery);
    return q;
}

/** Score d'un mot de la requête contre une liste de mots. */
inline float wordScore (const U32& q, const U32& qPhon, const std::vector<U32>& words, const std::vector<U32>& phonWords)
{
    float best = 0.0f;
    const int ql = (int) q.size();
    const int allowed = ql <= 3 ? 0 : (ql <= 6 ? 1 : 2);

    for (size_t i = 0; i < words.size(); ++i)
    {
        const auto& w = words[i];
        if (w == q)                       { best = std::max (best, 1.05f); continue; }
        if (startsWith (w, q))            { best = std::max (best, 0.95f + 0.05f * (float) ql / (float) w.size()); continue; }
        if (ql >= 3 && w.find (q) != U32::npos) best = std::max (best, 0.80f);

        // Fautes de frappe : contre le mot entier et contre son début (requête partielle)
        if (allowed > 0 && best < 0.78f)
        {
            int d = editDistance (q, w, allowed);
            if (d > allowed && (int) w.size() > ql)
                d = std::min (d, editDistance (q, w.substr (0, (size_t) ql), allowed));
            if (d <= allowed)
                best = std::max (best, 0.78f - 0.12f * (float) d);
        }

        // Phonétique
        if (i < phonWords.size() && qPhon.size() >= 3 && best < 0.80f)
        {
            const auto& pw = phonWords[i];
            if (pw == qPhon)
                best = std::max (best, 0.80f);
            else if (qPhon.size() >= 4 && startsWith (pw, qPhon) && (float) qPhon.size() >= 0.6f * (float) pw.size())
                best = std::max (best, 0.72f);
            else if (qPhon.size() >= 5 && editDistance (qPhon, pw, 1) <= 1)
                best = std::max (best, 0.62f);
        }

        // Lettres dans l'ordre (abréviations)
        if (ql >= 3 && ! w.empty() && w[0] == q[0] && best < 0.65f)
        {
            const float sub = subsequence (q, w);
            if (sub > 0) best = std::max (best, 0.45f + 0.2f * sub);
        }
    }
    return best;
}

/** Score global d'un son pour une requête préparée. */
inline float score (const Query& query, const Indexed& item)
{
    if (query.isEmpty()) return 0.0f;

    float total = 0.0f;
    int misses = 0;
    for (size_t k = 0; k < query.words.size(); ++k)
    {
        const auto& q = query.words[k];
        const auto& qp = query.phon[k];
        float s = wordScore (q, qp, item.w32, item.p32);
        // Le dossier ne compte que s'il correspond nettement (début de mot ou mot exact)
        const float f = wordScore (q, qp, item.f32, item.fp32);
        if (f >= 0.9f) s = std::max (s, 0.6f * f);
        if (s <= 0.0f) ++misses;
        total += s;
    }

    float result = total / (float) query.words.size();
    if (misses > 0)
        result *= misses == (int) query.words.size() ? 0.0f : 0.6f;

    // Bonus : la requête complète apparaît telle quelle dans le nom
    if (query.compact.size() >= 3 && item.full32.find (query.spaced) != U32::npos)
        result += 0.25f;

    // Rattrapage : lettres tapées en vrac mais dans l'ordre ("brdpt")
    if (result < kMinScore && query.words.size() == 1 && query.compact.size() >= 3
        && ! item.compact32.empty() && item.compact32[0] == query.compact[0])
    {
        const float sub = subsequence (query.compact, item.compact32);
        if (sub > 0.0f)
            result = std::max (result, 0.42f + 0.25f * sub);
    }
    return result;
}

/** Ancienne signature (requête normalisée en texte). */
inline float score (const juce::String& normalisedQuery, const Indexed& item)
{
    return score (prepareQuery (normalisedQuery), item);
}
} // namespace soundsearch
