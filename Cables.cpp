#include "Cables.h"
#include "Settings.h"

namespace cables
{
namespace
{
juce::String tr (const char* s) { return juce::String::fromUTF8 (s); }
constexpr const char* kKey = "audio.cables";
juce::StringArray& mine() { static juce::StringArray a; return a; }

bool hasOneOf (const juce::String& name, std::initializer_list<const char*> words)
{
    for (auto* w : words) if (name.containsIgnoreCase (w)) return true;
    return false;
}

/** Pilote : ce qui est entre parenthèses, sans le numéro de prise (« 2- ») ni celui que JUCE ajoute aux doublons (« (2) »). */
juce::String driverOf (juce::String name)
{
    if (const int last = name.lastIndexOf (" ("); last > 0 && name.substring (last + 2).dropLastCharacters (1).containsOnly ("0123456789")) name = name.substring (0, last);
    const int open = name.indexOfChar ('(');
    if (open < 0 || ! name.endsWithChar (')')) return {};
    const auto d = name.substring (open + 1, name.length() - 1).trim();
    const auto number = d.upToFirstOccurrenceOf ("- ", false, false);
    return number.length() < d.length() && number.containsOnly ("0123456789") ? d.fromFirstOccurrenceOf ("- ", false, false) : d;
}

/** Trop vague pour s'y retrouver dans la liste de Discord. */
bool isVague (const juce::String& shortened)
{
    for (auto* w : { "microphone", "micro", "line", "ligne", "line in", "entrée ligne", "speakers", "haut-parleurs", "haut-parleur", "headset", "headphones", "casque", "écouteurs", "input", "output", "entrée", "sortie" })
        if (shortened.equalsIgnoreCase (tr (w))) return true;
    return false;
}
}

//==============================================================================
void load (const Settings& s)
{
    mine() = juce::StringArray::fromTokens (s.getString (kKey), "|", {});
    mine().removeEmptyStrings();
}

void trust (Settings& s, const juce::String& output)
{
    if (output.isEmpty() || isCable (output)) return;
    mine().add (output);
    s.set (kKey, mine().joinIntoString ("|"));
}

void distrust (Settings& s, const juce::String& output)
{
    if (! mine().contains (output)) return;
    mine().removeString (output);
    s.set (kKey, mine().joinIntoString ("|"));
}

bool isMixer (const juce::String& n) { return hasOneOf (n, { "Voicemeeter", "VAIO" }); }
bool isKnown (const juce::String& n) { return n.startsWithIgnoreCase ("CABLE") || isMixer (n) || hasOneOf (n, { "VB-Audio", "Virtual Audio Cable", "Virtual Cable", "Hi-Fi Cable", "Voicemod Virtual", "Steam Streaming Microphone" }); }
bool isCable (const juce::String& n) { return isKnown (n) || mine().contains (n); }

juce::String best (const juce::StringArray& outputs, bool mixersToo)
{
    constexpr int never = 9;
    auto rank = [mixersToo] (const juce::String& n)
    {
        if (mine().contains (n)) return 0;
        if (! isKnown (n) || hasOneOf (n, { "Voicemod", "Steam" })) return never;
        if (isMixer (n)) return ! mixersToo ? never : hasOneOf (n, { "AUX", "VAIO3" }) ? 6 : 5;
        return n.startsWithIgnoreCase ("CABLE Input") ? 1 : n.containsIgnoreCase ("16ch") ? 3 : n.containsIgnoreCase ("VB-Audio") ? 2 : 4;
    };
    juce::String found;
    int lowest = never;
    for (auto& n : outputs) if (const int k = rank (n); k < lowest) { lowest = k; found = n; }
    return found;
}

juce::String micFor (const juce::String& output, const juce::StringArray& inputs)
{
    if (output.isEmpty()) return {};
    auto named = [&inputs] (const juce::String& full)
    {
        const auto s = shortName (full);
        int same = 0;
        for (auto& i : inputs) if (shortName (i).equalsIgnoreCase (s)) ++same;
        return isVague (s) || same > 1 ? full : s;
    };
    // Voicemeeter : toutes ses entrées peuvent partir dans B1, son premier micro virtuel (« VoiceMeeter Output » avant 2024)
    if (isMixer (output))
    {
        for (auto& i : inputs) if (isMixer (i) && (shortName (i).endsWithIgnoreCase ("B1") || shortName (i).equalsIgnoreCase ("VoiceMeeter Output"))) return named (i);
        return "Voicemeeter Out B1";
    }
    const auto swapped = output.replace ("Input", "Output");
    if (inputs.contains (swapped)) return named (swapped);                            // même nom des deux côtés pour Virtual Audio Cable
    juce::StringArray family;                                                         // sinon, le seul micro du même pilote
    if (const auto d = driverOf (output); d.isNotEmpty()) for (auto& i : inputs) if (driverOf (i).equalsIgnoreCase (d)) family.add (i);
    if (family.size() == 1) return named (family[0]);
    if (output.startsWithIgnoreCase ("CABLE")) return swapped != output ? shortName (swapped) : juce::String ("CABLE Output");      // pas encore dans la liste
    return {};
}

bool isOtherEnd (const juce::String& mic, const juce::String& output, const juce::StringArray& inputs)
{
    const auto other = isCable (output) ? micFor (output, inputs) : juce::String();
    return other.isNotEmpty() && (mic == other || shortName (mic) == other);
}

juce::String micText (const juce::String& output, const juce::StringArray& inputs)
{
    const auto m = output.isEmpty() ? juce::String ("CABLE Output") : micFor (output, inputs);
    return m.isNotEmpty() ? tr ("le micro ") + m : tr ("le micro qui va avec ton câble");
}

juce::String extraStep (const juce::String& output)
{
    return isMixer (output) ? tr ("Garde Voicemeeter ouvert, et allume B1 sous l'entrée qui reçoit VoixLab.") : juce::String();
}

juce::String shortName (const juce::String& n)
{
    const auto s = n.upToFirstOccurrenceOf (" (", false, false).trim();
    return s.isNotEmpty() ? s : n;
}

juce::String friendly (const juce::String& n) { return isVague (shortName (n)) ? n : shortName (n); }
}
