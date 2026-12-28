#pragma once

#include "JuceIncludes.h"
#include <map>

/**
    Réglages sauvegardés automatiquement dans %APPDATA%\VoixLab\VoixLab.settings
    (périphériques, curseurs de chaque effet, raccourcis, sons…).
*/
class Settings
{
public:
    Settings()
    {
        juce::PropertiesFile::Options o;
        o.applicationName     = "VoixLab";
        o.filenameSuffix      = ".settings";
        o.folderName          = "VoixLab";
        o.osxLibrarySubFolder = "Application Support";
        o.millisecondsBeforeSaving = 1500;
        if (folderForTests() != juce::File()) props = std::make_unique<juce::PropertiesFile> (folderForTests().getChildFile ("VoixLab.settings"), o);
        else                                  props = std::make_unique<juce::PropertiesFile> (o);
    }

    /** Tests : range les réglages ailleurs que chez l'utilisateur. */
    static juce::File& folderForTests() { static juce::File f; return f; }

    ~Settings() { props->saveIfNeeded(); }

    juce::String getString (const juce::String& k, const juce::String& def = {}) const { return props->getValue (k, def); }
    float  getFloat (const juce::String& k, float def) const   { return props->containsKey (k) ? (float) props->getDoubleValue (k) : def; }
    int    getInt   (const juce::String& k, int def) const     { return props->getIntValue (k, def); }
    bool   getBool  (const juce::String& k, bool def) const    { return props->getBoolValue (k, def); }
    bool   has (const juce::String& k) const                   { return props->containsKey (k); }

    void set (const juce::String& k, const juce::var& v)       { props->setValue (k, v); }
    void remove (const juce::String& k)                        { props->removeValue (k); }

    using Map = std::map<juce::String, juce::String>;
    /** Tous les réglages, tels qu'ils sont enregistrés. */
    Map getAll() const
    {
        Map m;
        const auto& all = props->getAllProperties();
        for (int i = 0; i < all.size(); ++i) m[all.getAllKeys()[i]] = all.getAllValues()[i];
        return m;
    }

    juce::StringArray keysStartingWith (const juce::String& prefix) const
    {
        juce::StringArray out;
        for (auto& k : props->getAllProperties().getAllKeys())
            if (k.startsWith (prefix))
                out.add (k);
        return out;
    }

    /** Plusieurs réglages dans un seul texte (profils), et l'inverse : un réglage absent du texte reprend sa valeur d'origine. */
    template <typename Keys> juce::String pack (const Keys& keys) const
    {
        juce::Array<juce::var> a;
        for (const char* k : keys) if (has (k)) a.add (juce::var (juce::Array<juce::var> { juce::String (k), getString (k) }));
        return juce::JSON::toString (juce::var (a), true);
    }
    template <typename Keys> void unpack (const juce::String& text, const Keys& keys)
    {
        const auto v = juce::JSON::parse (text);
        auto* a = v.getArray();
        if (a == nullptr) return;
        std::map<juce::String, juce::String> m;
        for (auto& e : *a) m[e[0].toString()] = e[1].toString();
        for (const char* k : keys) if (const auto it = m.find (k); it != m.end()) set (k, it->second); else remove (k);
    }

    bool saveNow() { return props->saveIfNeeded(); }
    juce::File getFile() const { return props->getFile(); }
    /** Dossier où VoixLab range ses réglages (et les images des sons, les sauvegardes…). */
    juce::File getFolder() const { return props->getFile().getParentDirectory(); }

private:
    std::unique_ptr<juce::PropertiesFile> props;
};
