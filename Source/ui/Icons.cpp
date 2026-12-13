#include "Icons.h"
#include <map>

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

P buildUi (Ui u)
{
    P p;
    switch (u)
    {
        case Ui::search:     circle (p, 10.5f, 10.5f, 6.5f); line (p, 15.5f, 15.5f, 21, 21); break;
        case Ui::star:
        case Ui::starFilled:
        {
            for (int i = 0; i < 10; ++i)
            {
                const float a = -juce::MathConstants<float>::halfPi + (float) i * juce::MathConstants<float>::pi / 5.0f;
                const float r = i % 2 == 0 ? 9.5f : 4.2f;
                const float x = 12 + r * std::cos (a), y = 12.8f + r * std::sin (a);
                if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
            }
            p.closeSubPath();
            break;
        }
        case Ui::dice:
            rrect (p, 3.5f, 3.5f, 17, 17, 4);
            circle (p, 8.5f, 8.5f, 1.3f); circle (p, 15.5f, 15.5f, 1.3f); circle (p, 12, 12, 1.3f);
            circle (p, 15.5f, 8.5f, 1.3f); circle (p, 8.5f, 15.5f, 1.3f);
            break;
        case Ui::play:       p.startNewSubPath (8, 5); p.lineTo (19, 12); p.lineTo (8, 19); p.closeSubPath(); break;
        case Ui::stop:       rrect (p, 6.5f, 6.5f, 11, 11, 2); break;
        case Ui::mic:        micShape (p); break;
        case Ui::headphones:
            p.startNewSubPath (4, 15); p.lineTo (4, 12); p.cubicTo (4, 2, 20, 2, 20, 12); p.lineTo (20, 15);
            rrect (p, 3, 13.5f, 4.5f, 7.5f, 2); rrect (p, 16.5f, 13.5f, 4.5f, 7.5f, 2);
            break;
        case Ui::gear:
        {
            circle (p, 12, 12, 3);
            for (int i = 0; i < 8; ++i)
            {
                const float a = (float) i * juce::MathConstants<float>::pi / 4.0f;
                line (p, 12 + 6.5f * std::cos (a), 12 + 6.5f * std::sin (a), 12 + 9.5f * std::cos (a), 12 + 9.5f * std::sin (a));
            }
            circle (p, 12, 12, 6.5f);
            break;
        }
        case Ui::keyboard:
            rrect (p, 2.5f, 6, 19, 12, 2.5f);
            for (int i = 0; i < 5; ++i) circle (p, 6 + (float) i * 3, 10, 0.5f);
            for (int i = 0; i < 4; ++i) circle (p, 7.5f + (float) i * 3, 12.8f, 0.5f);
            line (p, 8, 15.3f, 16, 15.3f);
            break;
        case Ui::grid:
            rrect (p, 3.5f, 3.5f, 7, 7, 2); rrect (p, 13.5f, 3.5f, 7, 7, 2);
            rrect (p, 3.5f, 13.5f, 7, 7, 2); rrect (p, 13.5f, 13.5f, 7, 7, 2);
            break;
        case Ui::wand:
            line (p, 4, 20, 15, 9);
            sparkle (p, 17.5f, 6.5f, 3.5f); sparkle (p, 8, 5, 1.8f); sparkle (p, 19.5f, 15, 1.6f);
            break;
        case Ui::reset:
            arc (p, 12, 12, 7.5f, -150 * deg, 120 * deg);
            p.startNewSubPath (3, 6.5f); p.lineTo (5.6f, 8.3f); p.lineTo (8, 5.5f);
            break;
        case Ui::folder:
            p.startNewSubPath (3, 7); p.quadraticTo (3, 5, 5, 5); p.lineTo (9.5f, 5); p.lineTo (11.5f, 7.5f);
            p.lineTo (19, 7.5f); p.quadraticTo (21, 7.5f, 21, 9.5f); p.lineTo (21, 17); p.quadraticTo (21, 19, 19, 19);
            p.lineTo (5, 19); p.quadraticTo (3, 19, 3, 17); p.closeSubPath();
            break;
        case Ui::refresh:
            arc (p, 12, 12, 7.5f, 30 * deg, 300 * deg);
            p.startNewSubPath (19.5f, 3.5f); p.lineTo (19.6f, 8.2f); p.lineTo (15, 8.4f);
            break;
        case Ui::loop:
            p.startNewSubPath (5, 13); p.lineTo (5, 10); p.quadraticTo (5, 7, 8, 7); p.lineTo (18, 7);
            p.startNewSubPath (15.5f, 4.5f); p.lineTo (18.5f, 7); p.lineTo (15.5f, 9.5f);
            p.startNewSubPath (19, 11); p.lineTo (19, 14); p.quadraticTo (19, 17, 16, 17); p.lineTo (6, 17);
            p.startNewSubPath (8.5f, 14.5f); p.lineTo (5.5f, 17); p.lineTo (8.5f, 19.5f);
            break;
        case Ui::check:      p.startNewSubPath (5, 12.5f); p.lineTo (10, 17.5f); p.lineTo (19.5f, 7); break;
        case Ui::close:      line (p, 6, 6, 18, 18); line (p, 18, 6, 6, 18); break;
        case Ui::speaker:
            p.startNewSubPath (4, 9.5f); p.lineTo (8, 9.5f); p.lineTo (13, 5); p.lineTo (13, 19); p.lineTo (8, 14.5f);
            p.lineTo (4, 14.5f); p.closeSubPath();
            arc (p, 13, 12, 4, 45 * deg, 135 * deg); arc (p, 13, 12, 7.5f, 45 * deg, 135 * deg);
            break;
        case Ui::record:     circle (p, 12, 12, 6); break;
        case Ui::sparkle:    sparkle (p, 12, 12, 8); sparkle (p, 19, 5, 2.5f); break;
        case Ui::chevronDown: p.startNewSubPath (7, 10); p.lineTo (12, 15); p.lineTo (17, 10); break;
        case Ui::save:       // marque-page avec un « + » : « garder cette voix »
            p.startNewSubPath (6.5f, 4); p.lineTo (17.5f, 4); p.lineTo (17.5f, 20.5f); p.lineTo (12, 16.5f);
            p.lineTo (6.5f, 20.5f); p.closeSubPath();
            line (p, 12, 7.5f, 12, 12.5f); line (p, 9.5f, 10, 14.5f, 10);
            break;
        case Ui::plus:       line (p, 12, 5, 12, 19); line (p, 5, 12, 19, 12); break;
        case Ui::chevronUp:  p.startNewSubPath (7, 14); p.lineTo (12, 9); p.lineTo (17, 14); break;
        case Ui::power:
            line (p, 12, 4, 12, 12);
            p.addCentredArc (12, 13, 7, 7, 0, juce::MathConstants<float>::pi * 0.22f, juce::MathConstants<float>::pi * 1.78f, true);
            break;
        case Ui::more:       circle (p, 6, 12, 1.2f); circle (p, 12, 12, 1.2f); circle (p, 18, 12, 1.2f); break;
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
        case Ui::upload:
            line (p, 12, 15, 12, 4); p.startNewSubPath (7.5f, 8.5f); p.lineTo (12, 4); p.lineTo (16.5f, 8.5f);
            p.startNewSubPath (4.5f, 14); p.lineTo (4.5f, 19.5f); p.lineTo (19.5f, 19.5f); p.lineTo (19.5f, 14);
            break;
        case Ui::download:
            line (p, 12, 4, 12, 15); p.startNewSubPath (7.5f, 10.5f); p.lineTo (12, 15); p.lineTo (16.5f, 10.5f);
            p.startNewSubPath (4.5f, 14); p.lineTo (4.5f, 19.5f); p.lineTo (19.5f, 19.5f); p.lineTo (19.5f, 14);
            break;
    }
    return p;
}
} // namespace

const juce::Path& forEffect (const juce::String& id)
{
    static std::map<juce::String, juce::Path> cache;
    auto it = cache.find (id);
    if (it == cache.end()) it = cache.emplace (id, build (id)).first;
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
    const auto top = dim ? c.withSaturation (c.getSaturation() * 0.35f).darker (0.4f) : c.brighter (0.25f);
    const auto bottom = dim ? top.darker (0.3f) : c.darker (0.35f);
    g.setGradientFill (juce::ColourGradient (top, r.getX(), r.getY(), bottom, r.getRight(), r.getBottom(), false));
    g.fillRoundedRectangle (r, radius);
    // reflet en haut (relief)
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.22f), r.getX(), r.getY(),
                                             juce::Colours::white.withAlpha (0.0f), r.getX(), r.getCentreY(), false));
    g.fillRoundedRectangle (r.reduced (1.0f), radius - 1.0f);
    draw (g, forEffect (id), r.reduced (r.getWidth() * 0.2f), juce::Colours::white.withAlpha (dim ? 0.6f : 0.95f), 1.9f);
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
