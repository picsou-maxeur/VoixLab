#pragma once

// Petits utilitaires partagés par les fichiers d'effets.

#include "Effects.h"

namespace fxhelp
{
inline juce::String utf8 (const char* s) { return juce::String::fromUTF8 (s); }
inline juce::String percent (float v)    { return juce::String (juce::roundToInt (v * 100.0f)) + " %"; }

inline ParamSpec param (const char* id, const char* name, const char* lo, const char* hi, float def,
                        std::function<juce::String (float)> fmt = percent)
{
    ParamSpec p;
    p.id = id; p.name = utf8 (name); p.lowLabel = utf8 (lo); p.highLabel = utf8 (hi);
    p.defaultValue = def; p.format = std::move (fmt);
    return p;
}

/** Curseur à crans : choices = libellés de chaque position. */
inline ParamSpec choice (const char* id, const char* name, std::vector<const char*> choices, int defaultIndex)
{
    ParamSpec p;
    p.id = id; p.name = utf8 (name);
    p.steps = (int) choices.size();
    p.lowLabel  = utf8 (choices.front());
    p.highLabel = utf8 (choices.back());
    p.defaultValue = (float) defaultIndex / (float) (p.steps - 1);
    std::vector<juce::String> labels;
    for (auto* c : choices) labels.push_back (utf8 (c));
    const int steps = p.steps;
    p.format = [labels, steps] (float v) { return labels[(size_t) juce::jlimit (0, steps - 1, juce::roundToInt (v * (float) (steps - 1)))]; };
    return p;
}
} // namespace fxhelp
