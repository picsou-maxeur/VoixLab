#include "Icons.h"
#include "VoixLabGlyphs.h"
#include <map>
#include <optional>

namespace icons
{
namespace
{
using P = juce::Path;

void line (P& p, float x0, float y0, float x1, float y1) { p.startNewSubPath (x0, y0); p.lineTo (x1, y1); }
void circle (P& p, float cx, float cy, float r) { p.addEllipse (cx - r, cy - r, 2 * r, 2 * r); }
void rrect (P& p, float x, float y, float w, float h, float r) { p.addRoundedRectangle (x, y, w, h, r); }
void arc (P& p, float cx, float cy, float r, float a0, float a1)
{
    p.addCentredArc (cx, cy, r, r, 0.0f, a0, a1, true);
}
constexpr float deg = juce::MathConstants<float>::pi / 180.0f;

void micShape (P& p, float ox = 0, float oy = 0)
{
    rrect (p, 9 + ox, 3 + oy, 6, 11, 3);
    p.startNewSubPath (6 + ox, 11 + oy);
    p.quadraticTo (6 + ox, 17 + oy, 12 + ox, 17 + oy);
    p.quadraticTo (18 + ox, 17 + oy, 18 + ox, 11 + oy);
    line (p, 12 + ox, 17 + oy, 12 + ox, 21 + oy);
    line (p, 8.5f + ox, 21 + oy, 15.5f + ox, 21 + oy);
}

void lightning (P& p, float ox = 0, float oy = 0, float s = 1)
{
    p.startNewSubPath (13 * s + ox, 2 * s + oy);
    p.lineTo (5 * s + ox, 13.5f * s + oy);
    p.lineTo (11.5f * s + ox, 13.5f * s + oy);
    p.lineTo (10.5f * s + ox, 22 * s + oy);
    p.lineTo (19 * s + ox, 10 * s + oy);
    p.lineTo (12.5f * s + ox, 10 * s + oy);
    p.closeSubPath();
}

void sparkle (P& p, float cx, float cy, float r)
{
    p.startNewSubPath (cx, cy - r);
    p.quadraticTo (cx, cy, cx + r, cy);
    p.quadraticTo (cx, cy, cx, cy + r);
    p.quadraticTo (cx, cy, cx - r, cy);
    p.quadraticTo (cx, cy, cx, cy - r);
    p.closeSubPath();
}

void walkie (P& p)
{
    rrect (p, 7, 7, 10, 15, 2.5f);
    line (p, 14.5f, 7, 14.5f, 2);
    line (p, 9.5f, 11, 14.5f, 11);
    line (p, 9.5f, 13.5f, 14.5f, 13.5f);
    line (p, 9.5f, 16, 14.5f, 16);
}

P build (const juce::String& id)
{
    P p;
    if (id == "natural")       { micShape (p); }
    else if (id == "obs_zbeul")     { lightning (p); }
    else if (id == "obs_zbeul2")    { lightning (p, -2.5f, 0); sparkle (p, 19.5f, 5, 3.2f); sparkle (p, 19, 18, 2.2f); }
    else if (id == "obs_talki")
    {
        line (p, 12, 10, 12, 22); line (p, 8, 22, 16, 22);
        line (p, 12, 10, 8.5f, 22); line (p, 12, 10, 15.5f, 22);
        circle (p, 12, 8, 1.6f);
        arc (p, 12, 8, 5, -60 * deg, 60 * deg);  arc (p, 12, 8, 5, 120 * deg, 240 * deg);
        arc (p, 12, 8, 8.5f, -55 * deg, 55 * deg); arc (p, 12, 8, 8.5f, 125 * deg, 235 * deg);
    }
    else if (id == "broken")
    {
        micShape (p);
        p.startNewSubPath (10.5f, 4); p.lineTo (13, 7.5f); p.lineTo (11, 9.5f); p.lineTo (13.5f, 13);
    }
    else if (id == "lag")
    {
        arc (p, 12, 19, 13, -42 * deg, 42 * deg);
        arc (p, 12, 19, 8.5f, -42 * deg, 42 * deg);
        arc (p, 12, 19, 4, -42 * deg, 42 * deg);
        circle (p, 12, 19, 0.9f);
        line (p, 4, 3, 20, 21);
    }
    else if (id == "cassette")
    {
        rrect (p, 2.5f, 5.5f, 19, 13, 2);
        circle (p, 8, 11, 2.2f); circle (p, 16, 11, 2.2f);
        line (p, 10.2f, 11, 13.8f, 11);
        p.startNewSubPath (6, 18.5f); p.lineTo (7.5f, 15.5f); p.lineTo (16.5f, 15.5f); p.lineTo (18, 18.5f);
    }
    else if (id == "walkie") { walkie (p); }
    else if (id == "phone")
    {
        p.startNewSubPath (6.5f, 3.5f);
        p.lineTo (9.5f, 3.5f); p.lineTo (11, 8); p.lineTo (8.8f, 9.6f);
        p.quadraticTo (10.5f, 13.8f, 14.4f, 15.2f);
        p.lineTo (16, 13); p.lineTo (20.5f, 14.5f); p.lineTo (20.5f, 17.5f);
        p.quadraticTo (20.5f, 20.5f, 17.5f, 20.5f);
        p.quadraticTo (3.5f, 19.5f, 3.5f, 6.5f);
        p.quadraticTo (3.5f, 3.5f, 6.5f, 3.5f);
        p.closeSubPath();
    }
    else if (id == "space")
    {
        circle (p, 12, 11, 8.5f);
        rrect (p, 6.5f, 7.5f, 11, 7, 3.5f);
        line (p, 7, 19, 5.5f, 22); line (p, 17, 19, 18.5f, 22);
        sparkle (p, 15.5f, 10, 1.4f);
    }
    else if (id == "megaphone")
    {
        p.startNewSubPath (3.5f, 9.5f); p.lineTo (8, 9.5f); p.lineTo (18, 4); p.lineTo (18, 20); p.lineTo (8, 14.5f);
        p.lineTo (3.5f, 14.5f); p.closeSubPath();
        p.startNewSubPath (8, 14.5f); p.lineTo (9.5f, 20); p.lineTo (12, 20); p.lineTo (11, 15.8f);
        arc (p, 18.5f, 12, 3.5f, 40 * deg, 140 * deg);
    }
    else if (id == "station")
    {
        rrect (p, 5, 3, 14, 15, 4);
        rrect (p, 7.5f, 6, 9, 5, 1.5f);
        circle (p, 9, 14.5f, 1); circle (p, 15, 14.5f, 1);
        line (p, 7.5f, 18, 5, 21.5f); line (p, 16.5f, 18, 19, 21.5f);
    }
    else if (id == "underwater")
    {
        for (int k = 0; k < 2; ++k)
        {
            const float y = 15.0f + (float) k * 4.5f;
            p.startNewSubPath (2.5f, y);
            for (int i = 0; i < 4; ++i)
                p.quadraticTo (2.5f + (float) i * 4.75f + 2.4f, y + (i % 2 == 0 ? -2.4f : 2.4f), 2.5f + (float) (i + 1) * 4.75f, y);
        }
        circle (p, 9, 9, 2); circle (p, 14.5f, 5, 1.4f); circle (p, 15.5f, 10.5f, 1);
    }
    else if (id == "room")
    {
        circle (p, 5, 12, 1.6f);
        arc (p, 5, 12, 5.5f, 45 * deg, 135 * deg);
        arc (p, 5, 12, 10, 50 * deg, 130 * deg);
        arc (p, 5, 12, 14.5f, 55 * deg, 125 * deg);
    }
    else if (id == "box")
    {
        p.startNewSubPath (12, 2.5f); p.lineTo (20.5f, 7); p.lineTo (20.5f, 17); p.lineTo (12, 21.5f);
        p.lineTo (3.5f, 17); p.lineTo (3.5f, 7); p.closeSubPath();
        p.startNewSubPath (3.5f, 7); p.lineTo (12, 11.5f); p.lineTo (20.5f, 7);
        line (p, 12, 11.5f, 12, 21.5f);
    }
    else if (id == "robot")
    {
        rrect (p, 4.5f, 7, 15, 12, 3);
        line (p, 12, 7, 12, 3.5f); circle (p, 12, 2.6f, 1);
        circle (p, 9, 12, 1.4f); circle (p, 15, 12, 1.4f);
        line (p, 9, 16, 15, 16);
        line (p, 2.5f, 11, 2.5f, 15); line (p, 21.5f, 11, 21.5f, 15);
    }
    else if (id == "demon")
    {
        circle (p, 12, 14, 7);
        p.startNewSubPath (6.5f, 9.5f); p.quadraticTo (4, 6, 4.5f, 2.5f); p.quadraticTo (7.5f, 5, 9.5f, 7.6f);
        p.startNewSubPath (17.5f, 9.5f); p.quadraticTo (20, 6, 19.5f, 2.5f); p.quadraticTo (16.5f, 5, 14.5f, 7.6f);
        line (p, 8.5f, 13, 10.5f, 14); line (p, 15.5f, 13, 13.5f, 14);
        p.startNewSubPath (9.5f, 17); p.quadraticTo (12, 18.6f, 14.5f, 17);
    }
    else if (id == "alien")
    {
        p.startNewSubPath (12, 2.5f);
        p.cubicTo (19, 2.5f, 21, 8, 19.5f, 12);
        p.cubicTo (18, 16, 14.5f, 21.5f, 12, 21.5f);
        p.cubicTo (9.5f, 21.5f, 6, 16, 4.5f, 12);
        p.cubicTo (3, 8, 5, 2.5f, 12, 2.5f);
        p.closeSubPath();
        p.startNewSubPath (7, 11); p.quadraticTo (9.5f, 10.5f, 10.5f, 13.5f); p.quadraticTo (8, 14, 7, 11); p.closeSubPath();
        p.startNewSubPath (17, 11); p.quadraticTo (14.5f, 10.5f, 13.5f, 13.5f); p.quadraticTo (16, 14, 17, 11); p.closeSubPath();
    }
    else if (id == "angel")
    {
        p.addEllipse (6.5f, 2, 11, 4);
        circle (p, 12, 13, 4);
        p.startNewSubPath (8, 13); p.quadraticTo (3, 10, 2, 15); p.quadraticTo (5, 15, 8.5f, 16.5f);
        p.startNewSubPath (16, 13); p.quadraticTo (21, 10, 22, 15); p.quadraticTo (19, 15, 15.5f, 16.5f);
        p.startNewSubPath (8.5f, 21.5f); p.quadraticTo (12, 16.5f, 15.5f, 21.5f);
    }
    else if (id == "clones")
    {
        circle (p, 12, 8, 3.2f);
        p.startNewSubPath (6.5f, 19); p.quadraticTo (6.5f, 13, 12, 13); p.quadraticTo (17.5f, 13, 17.5f, 19);
        arc (p, 5, 9.5f, 2.6f, -150 * deg, 150 * deg);
        arc (p, 19, 9.5f, 2.6f, -150 * deg, 150 * deg);
        p.startNewSubPath (1.5f, 18); p.quadraticTo (1.5f, 14, 4.5f, 13.6f);
        p.startNewSubPath (22.5f, 18); p.quadraticTo (22.5f, 14, 19.5f, 13.6f);
    }
    else if (id == "old")
    {
        p.startNewSubPath (2, 12);
        for (int i = 0; i < 8; ++i)
        {
            const float x0 = 2.0f + (float) i * 2.5f;
            const float amp = (i % 2 == 0 ? -1.0f : 1.0f) * (2.0f + (float) ((i * 5) % 3));
            p.quadraticTo (x0 + 1.25f, 12 + amp * 1.4f, x0 + 2.5f, 12);
        }
    }
    else if (id == "whisper")
    {
        p.startNewSubPath (4, 5);
        p.lineTo (20, 5); p.quadraticTo (21.5f, 5, 21.5f, 6.5f); p.lineTo (21.5f, 14.5f);
        p.quadraticTo (21.5f, 16, 20, 16); p.lineTo (10, 16); p.lineTo (5.5f, 20); p.lineTo (6, 16); p.lineTo (4, 16);
        p.quadraticTo (2.5f, 16, 2.5f, 14.5f); p.lineTo (2.5f, 6.5f); p.quadraticTo (2.5f, 5, 4, 5);
        circle (p, 8, 10.5f, 0.6f); circle (p, 12, 10.5f, 0.6f); circle (p, 16, 10.5f, 0.6f);
    }
    else if (id == "pitch")
    {
        line (p, 8, 20, 8, 4); p.startNewSubPath (4, 8); p.lineTo (8, 4); p.lineTo (12, 8);
        line (p, 16, 4, 16, 20); p.startNewSubPath (12, 16); p.lineTo (16, 20); p.lineTo (20, 16);
    }
    else if (id == "gender")
    {
        circle (p, 8.5f, 14.5f, 4.5f);
        line (p, 8.5f, 19, 8.5f, 22.5f); line (p, 6.5f, 21, 10.5f, 21);
        circle (p, 15.5f, 9, 4.5f);
        line (p, 18.7f, 5.8f, 22, 2.5f); p.startNewSubPath (18.5f, 2.5f); p.lineTo (22, 2.5f); p.lineTo (22, 6);
    }
    else if (id == "autotune")
    {
        p.addEllipse (4, 15, 6, 4.5f);
        p.addEllipse (14, 13, 6, 4.5f);
        line (p, 10, 17, 10, 4.5f);
        line (p, 20, 15, 20, 2.5f);
        line (p, 10, 4.5f, 20, 2.5f);
        line (p, 10, 8, 20, 6);
    }
    else if (id == "vocoder")
    {
        const float h[] = { 6, 12, 18, 9, 14, 5 };
        for (int i = 0; i < 6; ++i)
        {
            const float x = 3.5f + (float) i * 3.4f;
            line (p, x, 12 - h[i] * 0.5f, x, 12 + h[i] * 0.5f);
        }
    }
    else if (id == "custom")
    {
        // briques empilées + petit curseur : « construis ton effet »
        p.addRoundedRectangle (4.5f, 15.0f, 15.0f, 4.5f, 1.5f);
        p.addRoundedRectangle (6.0f, 9.5f, 12.0f, 4.5f, 1.5f);
        p.addRoundedRectangle (7.5f, 4.0f, 9.0f, 4.5f, 1.5f);
    }
    else if (id == "chipmunk")
    {
        // gland : chapeau + fruit + petite queue
        p.startNewSubPath (5, 10); p.quadraticTo (5, 5.5f, 12, 5.5f); p.quadraticTo (19, 5.5f, 19, 10); p.closeSubPath();
        line (p, 12, 5.5f, 13.5f, 2.5f);
        p.startNewSubPath (6.5f, 10); p.quadraticTo (6.5f, 18, 12, 21); p.quadraticTo (17.5f, 18, 17.5f, 10);
        line (p, 8, 8, 16, 8);
    }
    else if (id == "retro8")
    {
        // petit envahisseur en pixels
        static const char* rows[] = { "..#...#..", "...#.#...", "..#####..", ".##.#.##.", "#########", "#.#####.#", "#.#...#.#", "...#.#..." };
        const float px = 2.2f, x0 = 12.0f - 4.5f * px, y0 = 12.0f - 4.0f * px;
        for (int r = 0; r < 8; ++r)
            for (int k = 0; k < 9; ++k)
                if (rows[r][k] == '#')
                    p.addRectangle (x0 + (float) k * px + 0.25f, y0 + (float) r * px + 0.25f, px - 0.5f, px - 0.5f);
    }
    else
    {
        circle (p, 12, 12, 8); circle (p, 12, 12, 2);
    }
    return p;
}

/** Pictogrammes du jeu commun (VoixLabGlyphs.h). */
std::optional<voixlab_art::Id> shared (Ui u)
{
    using Id = voixlab_art::Id;
    switch (u)
    {
        case Ui::search: return Id::iSearch;       case Ui::star: case Ui::starFilled: return Id::iStar;
        case Ui::play: return Id::iPlay;           case Ui::stop: return Id::iStop;
        case Ui::pause: return Id::iPause;         case Ui::forward: case Ui::back: return Id::iFwd;
        case Ui::mic: return Id::iMic;             case Ui::micOff: return Id::iMicOff;
        case Ui::mute: return Id::iMute;           case Ui::headphones: return Id::iListen;
        case Ui::speaker: return Id::iVol;         case Ui::gear: return Id::iGear;
        case Ui::keyboard: return Id::iKeys;       case Ui::grid: return Id::iGrid;
        case Ui::wand: return Id::iWand;           case Ui::reset: return Id::iReset;
        case Ui::loop: return Id::iLoop;           case Ui::shuffle: return Id::iShuffle;
        case Ui::list: return Id::iList;           case Ui::history: return Id::iHistory;
        case Ui::clock: return Id::iClock;         case Ui::timer: return Id::iTimer;
        case Ui::folder: return Id::iFolder;       case Ui::folderPlus: return Id::iFolderPlus;
        case Ui::check: return Id::iCheck;         case Ui::close: return Id::iClose;
        case Ui::record: return Id::iRecord;       case Ui::sparkle: return Id::iSpark;
        case Ui::chevronDown: case Ui::chevronUp: return Id::iChev;
        case Ui::chevronRight: return Id::iRight;  case Ui::chevronLeft: return Id::iLeft;
        case Ui::save: return Id::iSave;           case Ui::addVoice: return Id::iAddVoice;
        case Ui::compare: return Id::iCompare;     case Ui::plus: return Id::iPlus;
        case Ui::more: return Id::iDots;           case Ui::upload: return Id::iExport;
        case Ui::download: return Id::iImport;     case Ui::copy: return Id::iCopy;
        case Ui::drag: return Id::iDrag;           case Ui::noise: return Id::iNoise;
        case Ui::trend: return Id::iTrend;         case Ui::sliders: return Id::iSliders;
        case Ui::level: return Id::iLevel;         case Ui::screen: return Id::iScreen;
        case Ui::pop: return Id::iPop;             case Ui::compact: return Id::iCompact;
        case Ui::expand: return Id::iExpand;       case Ui::game: return Id::iGame;
        case Ui::info: return Id::iInfo;           case Ui::warning: return Id::iWarning;
        case Ui::lock: return Id::iLock;           case Ui::eye: return Id::iEye;
        case Ui::archive: return Id::iArchive;     case Ui::palette: return Id::iPalette;
        case Ui::chain: return Id::iChain;         case Ui::pin: return Id::iPin;
        case Ui::cloud: return Id::iCloud;         case Ui::light: return Id::iLight;
        case Ui::empty: return Id::iEmpty;         case Ui::multi: return Id::iMulti;
        case Ui::none: case Ui::refresh: case Ui::trash: case Ui::edit: case Ui::power: case Ui::arrowRight: case Ui::arrowLeft:
        case Ui::external: case Ui::window: break;
    }
    return {};
}

P buildUi (Ui u)
{
    P p;
    if (const auto id = shared (u))
    {
        voixlab_art::append (p, *id);
        if (u == Ui::back)      p.applyTransform (juce::AffineTransform::scale (-1.0f, 1.0f).translated (24.0f, 0.0f));
        if (u == Ui::chevronUp) p.applyTransform (juce::AffineTransform::scale (1.0f, -1.0f).translated (0.0f, 24.0f));
        return p;
    }
    switch (u)                      // les quelques dessins qui n'existent que chez nous
    {
        case Ui::refresh:
            arc (p, 12, 12, 7.5f, 30 * deg, 300 * deg);
            p.startNewSubPath (19.5f, 3.5f); p.lineTo (19.6f, 8.2f); p.lineTo (15, 8.4f);
            break;
        case Ui::arrowRight: line (p, 5, 12, 19, 12); p.startNewSubPath (13, 6); p.lineTo (19, 12); p.lineTo (13, 18); break;
        case Ui::arrowLeft:  line (p, 19, 12, 5, 12); p.startNewSubPath (11, 6); p.lineTo (5, 12); p.lineTo (11, 18); break;
        case Ui::external:
            p.startNewSubPath (10, 5); p.lineTo (5, 5); p.lineTo (5, 19); p.lineTo (19, 19); p.lineTo (19, 14);
            p.startNewSubPath (13.5f, 4.5f); p.lineTo (19.5f, 4.5f); p.lineTo (19.5f, 10.5f); line (p, 19, 5, 11.5f, 12.5f);
            break;
        case Ui::window:     rrect (p, 3.5f, 4.5f, 17, 15, 2.5f); line (p, 3.5f, 9, 20.5f, 9); break;
        case Ui::power:
            line (p, 12, 4, 12, 12);
            p.addCentredArc (12, 13, 7, 7, 0, juce::MathConstants<float>::pi * 0.22f, juce::MathConstants<float>::pi * 1.78f, true);
            break;
        case Ui::trash:
            line (p, 4.5f, 6.5f, 19.5f, 6.5f);
            p.startNewSubPath (9.5f, 6.5f); p.lineTo (9.5f, 4.5f); p.lineTo (14.5f, 4.5f); p.lineTo (14.5f, 6.5f);
            p.startNewSubPath (6.5f, 6.5f); p.lineTo (7.5f, 19.5f); p.lineTo (16.5f, 19.5f); p.lineTo (17.5f, 6.5f);
            line (p, 10.5f, 10, 10.5f, 16); line (p, 13.5f, 10, 13.5f, 16);
            break;
        case Ui::edit:
            p.startNewSubPath (5, 19); p.lineTo (5.8f, 15.2f); p.lineTo (15.5f, 5.5f); p.lineTo (18.5f, 8.5f);
            p.lineTo (8.8f, 18.2f); p.closeSubPath();
            line (p, 13.5f, 7.5f, 16.5f, 10.5f);
            break;
        default: break;
    }
    return p;
}

/** Voix dont le pictogramme fait partie du jeu commun. */
std::optional<voixlab_art::Id> sharedEffect (const juce::String& id)
{
    using Id = voixlab_art::Id;
    static const std::map<juce::String, Id> m { { "natural", Id::iMic }, { "demon", Id::iDemon }, { "robot", Id::iRobot }, { "lag", Id::iLag },
                                                { "walkie", Id::iWalkie }, { "underwater", Id::iWater }, { "autotune", Id::iTune },
                                                { "room", Id::iRoom }, { "cassette", Id::iTape } };
    if (const auto it = m.find (id); it != m.end()) return it->second;
    return {};
}
} // namespace

const juce::Path& forEffect (const juce::String& id)
{
    static std::map<juce::String, juce::Path> cache;
    auto it = cache.find (id);
    if (it == cache.end())
    {
        juce::Path p;
        if (const auto kit = sharedEffect (id)) voixlab_art::append (p, *kit);
        else p = build (id);
        it = cache.emplace (id, p).first;
    }
    return it->second;
}

const juce::Path& get (Ui u)
{
    static std::map<int, juce::Path> cache;
    auto it = cache.find ((int) u);
    if (it == cache.end()) it = cache.emplace ((int) u, buildUi (u)).first;
    return it->second;
}

static juce::AffineTransform fit (juce::Rectangle<float> area)
{
    const float s = juce::jmin (area.getWidth(), area.getHeight()) / 24.0f;
    return juce::AffineTransform::scale (s).translated (area.getCentreX() - 12.0f * s, area.getCentreY() - 12.0f * s);
}

void draw (juce::Graphics& g, const juce::Path& p, juce::Rectangle<float> area, juce::Colour c, float stroke)
{
    const auto tf = fit (area);
    const float s = juce::jmin (area.getWidth(), area.getHeight()) / 24.0f;
    g.setColour (c);
    g.strokePath (p, juce::PathStrokeType (stroke * s, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), tf);
}

void draw (juce::Graphics& g, Ui u, juce::Rectangle<float> area, juce::Colour c)
{
    if (u == Ui::none) return;
    const auto id = shared (u);
    if (u == Ui::starFilled || (id && voixlab_art::useFill (*id))) fill (g, get (u), area, c);
    if (! (id && voixlab_art::useFill (*id)))                      draw (g, get (u), area, c, voixlab_art::strokeWidth);
}
void fill (juce::Graphics& g, const juce::Path& p, juce::Rectangle<float> area, juce::Colour c)
{
    g.setColour (c);
    g.fillPath (p, fit (area));
}

void drawEffectTile (juce::Graphics& g, const juce::String& id, juce::Rectangle<float> r, juce::Colour c, float glow, bool dim)
{
    const float radius = r.getWidth() * 0.28f;
    if (glow > 0.001f)
    {
        for (int i = 3; i >= 1; --i)
        {
            g.setColour (c.withAlpha (0.10f * glow / (float) i));
            g.fillRoundedRectangle (r.expanded ((float) i * 2.5f), radius + (float) i * 2.5f);
        }
    }
    const auto top = dim ? c.withSaturation (c.getSaturation() * 0.35f).darker (0.4f) : c;
    const auto bottom = dim ? top.darker (0.3f) : c.interpolatedWith (juce::Colour (0xff1c2029), 0.58f);
    g.setGradientFill (juce::ColourGradient (top, r.getX(), r.getY(), bottom, r.getRight(), r.getBottom(), false));
    g.fillRoundedRectangle (r, radius);
    g.setColour (juce::Colours::white.withAlpha (dim ? 0.08f : 0.16f));
    g.drawRoundedRectangle (r.reduced (0.5f), radius - 0.5f, 1.0f);
    draw (g, forEffect (id), r.reduced (r.getWidth() * 0.18f), juce::Colours::white.withAlpha (dim ? 0.6f : 0.97f), 1.8f);
}

void drawImageTile (juce::Graphics& g, const juce::Image& img, juce::Rectangle<float> r, juce::Colour c, float glow, bool dim)
{
    const float radius = r.getWidth() * 0.28f;
    if (glow > 0.001f)
        for (int i = 3; i >= 1; --i)
        {
            g.setColour (c.withAlpha (0.10f * glow / (float) i));
            g.fillRoundedRectangle (r.expanded ((float) i * 2.5f), radius + (float) i * 2.5f);
        }
    {
        juce::Graphics::ScopedSaveState ss (g);
        juce::Path clip;
        clip.addRoundedRectangle (r, radius);
        g.reduceClipRegion (clip);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.setOpacity (dim ? 0.55f : 1.0f);
        g.drawImage (img, r, juce::RectanglePlacement::fillDestination);
    }
    g.setColour (c.withAlpha (0.9f));
    g.drawRoundedRectangle (r.reduced (0.75f), radius, 1.5f);
}
} // namespace icons
